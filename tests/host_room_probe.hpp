#pragma once

#include <cassert>
#include <vector>

#include "../game/host_room.hpp"
#include "link_record_bytes.hpp"

namespace host_room_test {

using spectrobes::HostRoom;
using spectrobes::LinkPlayer;
using spectrobes::LinkRecord;

// Sounds, requests from 100 on, the player limit less 1 from 300, the
// description's count from 500, and the beacon from 600 (twice the count, plus
// one when there is room).
struct Host {
    std::vector<int> events;
    std::vector<HostRoom::Message> messages;
    bool takes = true;
    uint16_t own = 0;
    void sound(int number) { events.push_back(number); }
    void request(HostRoom::Request request) { events.push_back(100 + int(request)); }
    void playerLimit(int limit) { events.push_back(300 + limit - 1); }
    void describe(int count) { events.push_back(500 + count); }
    void announce(int count, bool open) { events.push_back(600 + 2 * count + open); }
    bool send(const HostRoom::Message& message) {
        messages.push_back(message);
        return takes;
    }
    uint16_t ownNumber() const { return own; }
};

inline HostRoom::Guest guest(uint8_t letter, uint16_t slot, uint16_t kind) {
    HostRoom::Guest joining;
    joining.player.name[0] = letter;
    joining.player.address[0] = letter;
    joining.slot = slot;
    joining.kind = kind;
    return joining;
}

inline void testHostRoom() {
    using Step = HostRoom::Step;
    LinkRecord record;
    record.choice = 0, record.playerLimit = 2;
    LinkPlayer own;
    own.name[0] = 'O';
    HostRoom room(record, own);
    Host host;
    HostRoom::Input idle{};
    room.update(idle, 1, true, host);
    room.update(idle, 1, true, host), room.update(idle, 7, true, host), room.update(idle, 4, true, host);
    assert(room.step() == Step::room && record.kind == 0 && room.announced() == 1);
    assert(host.events == (std::vector<int>{101, 501, 301, 100, 102}));
    // A guest for another kind of play is turned away; the next fills the game.
    host.events.clear();
    assert(!room.join(guest('X', 1, 1), host) && room.join(guest('G', 1, 0), host));
    assert(record.members == 3 && host.events == (std::vector<int>{103}) && !room.join(guest('Y', 2, 0), host));
    room.update(idle, 4, false, host);
    assert(room.shown() == 3 && record.beaconBusy && host.events.back() == 604);
    assert(host.messages.back().slot == 0 && room.sending() == 1 && room.nextSlot() == 1);
    room.sent(true), room.beaconChanged();
    // The start button: the guests hear it, then that the game starts.
    HostRoom::Input tap{};
    tap.pressed = tap.held = true, tap.x = 100, tap.y = 10;
    room.update(tap, 4, false, host);
    assert(room.drag() == HostRoom::startHeld && host.messages.back().slot == 1);
    room.sent(true);
    room.update(idle, 4, false, host);
    assert(host.messages.back().slot == HostRoom::starting);
    room.sent(true);
    room.update(idle, 4, false, host);
    assert(room.result() == HostRoom::start && room.step() == Step::closing);
    room.drop(1, host);
    assert(record.guestDropped == 1 && record.members == 3);
    record.guestDropped = 0;
    for (int i = 0; i < 6 && room.step() == Step::closing; ++i) {
        room.update(idle, 4, false, host);
        room.sent(true);
    }
    assert(room.step() == Step::fading && host.messages.back().slot == HostRoom::ready);
    room.setBrightness(31, 31);
    room.update(idle, 4, false, host);
    for (int i = 0; i < 60 && room.step() != Step::finished; ++i) room.update(idle, i < 3 ? 4 : 1, i < 2, host);
    assert(room.exit() == HostRoom::Exit::game && record.hosted == 1 && record.partnerAddress[0] == 'G');
    assert(record.pairNames[0][0] == 'O' && record.pairNames[1][0] == 'G' && record.start[0] == 1);
}

} // namespace host_room_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct HostRoomCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::HostRoom room;
    host_room_test::Host host;
    HostRoomCase(const uint8_t* save, uint32_t saveAt, const spectrobes::LinkPlayer& own)
        : LinkSaveBytes(save, saveAt), record(read(save)), room(record, own) {}
};

extern "C" {

__declspec(dllexport) HostRoomCase* hostRoomCreate(const uint8_t* save, uint32_t saveAt, const uint8_t* own, int top, int bottom) {
    auto* visit = new HostRoomCase(save, saveAt, LinkSaveBytes::player(own, 0));
    visit->room.setBrightness(top, bottom);
    return visit;
}
__declspec(dllexport) void hostRoomDestroy(HostRoomCase* visit) { delete visit; }
// The library's calls into the scene: 0 a guest asks to join (its 28 bytes,
// slot and kind), 1 a guest dropped (slot), 2 the beacon changed, 3 a message
// went out (or failed). Returns what the scene answers, and its events.
__declspec(dllexport) int hostRoomCall(HostRoomCase* visit, int call, const uint8_t* player, int slot, int kind, int* events, int* count) {
    visit->host.events.clear();
    int answer = 1;
    if (call == 0) {
        answer = visit->room.join({LinkSaveBytes::player(player, 0), uint16_t(slot), uint16_t(kind)}, visit->host);
    } else if (call == 1) {
        visit->room.drop(unsigned(slot), visit->host);
    } else if (call == 2) {
        visit->room.beaconChanged();
    } else {
        visit->room.sent(slot != 0);
    }
    std::copy(visit->host.events.begin(), visit->host.events.end(), events);
    *count = int(visit->host.events.size());
    return answer;
}
// `in`: pressed, held, x, y, B, the wireless state, alone, whether the library
// takes a message, and this station's number. `sent` gets the message: whether
// there was one, its mask and slot, then the player's 28 bytes.
__declspec(dllexport) int hostRoomUpdate(HostRoomCase* visit, const int* in, int* events, int* out, uint8_t* save, int* sent, uint8_t* player) {
    auto& host = visit->host;
    host.events.clear(), host.messages.clear();
    host.takes = in[7] != 0, host.own = uint16_t(in[8]);
    visit->room.update({in[0] != 0, in[1] != 0, in[2], in[3], in[4] != 0}, in[5], in[6] != 0, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& room = visit->room;
    const int values[]{int(room.step()), room.result(), int(room.exit()), room.leaveTimer(), room.linkTimer(), room.notice(),
                       int(room.drag()), room.scroll(), room.bar(), room.shown(), room.sending(), room.unsent(), room.nextSlot(),
                       room.lastSent(), room.answered(), room.announced(), room.screenBrightness(0), room.screenBrightness(1)};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    sent[0] = int(host.messages.size());
    if (!host.messages.empty()) {
        sent[1] = host.messages.back().mask, sent[2] = host.messages.back().slot;
        std::copy(host.messages.back().player.name.begin(), host.messages.back().player.name.end(), player);
        std::copy(host.messages.back().player.address.begin(), host.messages.back().player.address.end(), player + 22);
    }
    return int(host.events.size());
}

}

#endif
