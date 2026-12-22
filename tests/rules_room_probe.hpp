#pragma once

#include <cassert>
#include <vector>

#include "../game/rules_room.hpp"
#include "link_record_bytes.hpp"

namespace rules_room_test {

using spectrobes::LinkRecord;
using spectrobes::RulesRoom;

// Sounds, requests from 100 on, a guest's kind of play from 200, and the
// player limit less 1 from 300.
struct Host {
    std::vector<int> events;
    void sound(int number) { events.push_back(number); }
    void request(RulesRoom::Request request) { events.push_back(100 + int(request)); }
    void playerLimit(int limit) { events.push_back(300 + limit - 1); }
    void joining(uint16_t kind) { events.push_back(200 + kind); }
};

inline void testRulesRoom() {
    using Step = RulesRoom::Step;
    LinkRecord record;
    record.choice = 0, record.playerLimit = 2, record.members = 3;
    record.start = {1, 0, 0, 9, 9, 9};
    record.players[1].address[0] = 'G';
    assert(spectrobes::afterGame(record, true).program == 0x020E5CC8 && record.backFromGame == 1);
    RulesRoom room(record, true);
    room.setBrightness(1, 0);
    Host host;
    std::array<RulesRoom::Shared, 16> shared{};
    RulesRoom::Input idle{};
    room.update(idle, 1, 1, shared, host);
    assert(record.start[3] == 0 && room.linkTimer() == RulesRoom::linkWait);
    room.update(idle, 1, 1, shared, host), room.update(idle, 1, 1, shared, host);
    assert(room.step() == Step::linking);
    room.update(idle, 1, 1, shared, host), room.update(idle, 7, 1, shared, host);
    assert(record.kind == 3 && host.events == (std::vector<int>{101, 102, 301, 100, 103}));
    spectrobes::LinkPlayer guest;
    guest.address[0] = 'G';
    assert(room.rejoin(guest, 3) && !room.rejoin(guest, 4));
    room.update(idle, 5, 1, shared, host);
    assert(room.step() == Step::linking);
    room.update(idle, 5, 3, shared, host);
    assert(room.step() == Step::choosing);
    // The host lowers the rounds: below 1 they wrap to 5, once the guest is idle.
    RulesRoom::Input tap{};
    tap.pressed = true, tap.x = 140, tap.y = 70;
    room.update(tap, 5, 3, shared, host);
    assert(room.published().state == RulesRoom::fewerRounds && room.published().linked == 3);
    shared[0] = room.published();
    host.events.clear();
    room.update(idle, 5, 3, shared, host);
    assert(record.start[0] == 1 && host.events.empty());
    shared[1].state = RulesRoom::idle;
    room.update(idle, 5, 3, shared, host);
    assert(record.start[0] == 5 && host.events == (std::vector<int>{1}));
    // Start: the step waits 40 frames, then the next round's program follows.
    tap.x = 100, tap.y = 10;
    room.update(tap, 5, 3, shared, host);
    shared[0] = room.published();
    room.update(idle, 5, 3, shared, host);
    assert(room.result() == RulesRoom::start && room.step() == Step::closing);
    for (int i = 0; i < 42; ++i) room.update(idle, 5, 3, shared, host);
    assert(room.step() == Step::finished && room.exit() == RulesRoom::Exit::nextRound && room.nextProgram() == 0x020E4F00);
}

} // namespace rules_room_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct RulesRoomCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::RulesRoom room;
    RulesRoomCase(const uint8_t* save, uint32_t saveAt, bool hosting)
        : LinkSaveBytes(save, saveAt), record(read(save)), room(record, hosting) {}
};

extern "C" {

__declspec(dllexport) RulesRoomCase* rulesCreate(const uint8_t* save, uint32_t saveAt, int hosting, int top, int bottom) {
    auto* visit = new RulesRoomCase(save, saveAt, hosting != 0);
    visit->room.setBrightness(top, bottom);
    return visit;
}
__declspec(dllexport) void rulesDestroy(RulesRoomCase* visit) { delete visit; }
__declspec(dllexport) int rulesRejoin(RulesRoomCase* visit, const uint8_t* player, int kind) {
    return visit->room.rejoin(LinkSaveBytes::player(player, 0), uint16_t(kind));
}
__declspec(dllexport) void rulesDrop(RulesRoomCase* visit) { visit->room.drop(); }
// `in`: pressed, x, y, B, the wireless state and its bitmap; `shared`: 16 pairs.
__declspec(dllexport) int rulesUpdate(RulesRoomCase* visit, const int* in, const uint16_t* sharedIn, int* events, int* out, uint8_t* save) {
    rules_room_test::Host host;
    std::array<spectrobes::RulesRoom::Shared, 16> shared;
    for (unsigned i = 0; i < 16; ++i) shared[i] = {sharedIn[2 * i], sharedIn[2 * i + 1]};
    visit->room.update({in[0] != 0, in[1], in[2], in[3] != 0}, in[4], uint16_t(in[5]), shared, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& room = visit->room;
    const int values[]{int(room.step()), room.result(), int(room.exit()), int(room.nextProgram()), room.leaveTimer(),
                       room.linkTimer(), room.row(), room.published().state, room.published().linked,
                       room.screenBrightness(0), room.screenBrightness(1)};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    return int(host.events.size());
}
// 020C5200 and 020C5154.
__declspec(dllexport) void rulesAfterGame(uint8_t* save, uint32_t saveAt, int hosting, int* out) {
    LinkSaveBytes bytes(save, saveAt);
    auto record = LinkSaveBytes::read(save);
    const auto next = spectrobes::afterGame(record, hosting != 0);
    out[0] = int(next.program), out[1] = int(next.scene), out[2] = int(next.sceneProgram);
    bytes.write(record);
    std::copy(bytes.bytes.begin(), bytes.bytes.end(), save);
}

}

#endif
