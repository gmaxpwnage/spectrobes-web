#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/guest_room.hpp"
#include "link_record_bytes.hpp"

namespace guest_room_test {

using spectrobes::GuestRoom;
using spectrobes::LinkPlayer;
using spectrobes::LinkRecord;

struct Host {
    std::vector<int> events; // Sounds, requests from 100 on, then the choice from 200 and the limit less 1 from 300.
    uint16_t own = 0;
    void sound(int number) { events.push_back(number); }
    void request(GuestRoom::Request request) { events.push_back(100 + int(request)); }
    void joining(unsigned choice, int limit) { events.push_back(200 + int(choice)), events.push_back(300 + limit - 1); }
    uint16_t ownNumber() const { return own; }
};

inline LinkPlayer named(uint8_t letter) {
    LinkPlayer player;
    player.name[0] = letter;
    player.address[5] = letter;
    return player;
}

inline void testGuestRoom() {
    using Step = GuestRoom::Step;
    LinkRecord record;
    record.choice = 2, record.playerLimit = 16, record.members = 0xFFFF;
    GuestRoom room(record, named('H'));
    Host host;
    host.own = 3;
    GuestRoom::Input idle{};
    room.update(idle, 1, host);
    assert(record.members == 1 && record.players[0].name[0] == 'H' && room.linkTimer() == GuestRoom::linkWait);
    room.update(idle, 1, host);
    assert(host.events == (std::vector<int>{100, 202, 315, 101}) && room.linkTimer() == GuestRoom::linkWait - 1);
    room.update(idle, 4, host);
    assert(room.step() == Step::waiting);
    // Two guests join, one leaves again.
    room.receive({0x0006, 1, named('A')}), room.receive({0x0004, 2, named('B')}), room.receive({0x0010, 4, named('C')});
    room.receive({0x0004, GuestRoom::playerLeft, {}});
    assert(record.members == 0x0013);
    // The down arrow scrolls the list of 16.
    GuestRoom::Input tap{};
    tap.pressed = tap.held = true, tap.x = 250, tap.y = 185;
    room.update(tap, 4, host);
    assert(room.drag() == GuestRoom::Drag::down && room.scroll() == 32);
    // The host starts: the screens fade, the link drops and the game begins.
    room.receive({0, GuestRoom::starting, {}});
    room.update(idle, 4, host);
    assert(room.result() == GuestRoom::start && room.step() == Step::closing && room.leaveTimer() == GuestRoom::leaveWait);
    room.update(idle, 4, host);
    assert(room.step() == Step::closing);
    room.receive({0, GuestRoom::ready, {}});
    room.update(idle, 4, host);
    room.setBrightness(29, 30);
    for (int i = 0; i < 4; ++i) room.update(idle, 4, host);
    assert(room.step() == Step::leaving && room.screenBrightness(0) == 31);
    for (int i = 0; i < 60 && room.step() != Step::finished; ++i) room.update(idle, i < 3 ? 4 : 1, host);
    assert(room.exit() == GuestRoom::Exit::game && record.startMembers == 0x0013 && record.ownNumber == 3);
    assert(record.entrants[4].player.name[0] == 'C' && record.entrants[4].seed == 12 && record.entrants[4].slot == 4 && record.entrants[2].seed == 0);
    assert(record.guestOrder[0] == 1 && record.guestOrder[1] == 4 && record.guestOrder[2] == -1);
    assert(record.start[0] == 3 && record.start[1] == 2);
}

} // namespace guest_room_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct GuestRoomCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::GuestRoom room;
    GuestRoomCase(const uint8_t* save, uint32_t saveAt, const spectrobes::LinkPlayer& host)
        : LinkSaveBytes(save, saveAt), record(read(save)), room(record, host) {}
    void write() { LinkSaveBytes::write(record); }
};

extern "C" {

__declspec(dllexport) GuestRoomCase* guestCreate(const uint8_t* save, uint32_t saveAt, const uint8_t* beacon, int top, int bottom) {
    // The station's name is at +84 of its beacon, its address at +4.
    spectrobes::LinkPlayer station;
    std::copy_n(beacon + 84, 22, station.name.begin());
    std::copy_n(beacon + 4, 6, station.address.begin());
    auto* visit = new GuestRoomCase(save, saveAt, station);
    visit->room.setBrightness(top, bottom);
    return visit;
}
__declspec(dllexport) void guestDestroy(GuestRoomCase* visit) { delete visit; }
// 020CB050 on its own: the save's members and limit, then a player of 28 bytes.
__declspec(dllexport) int linkAddPlayer(int members, int limit, const uint8_t* bytes, uint8_t* name) {
    spectrobes::LinkRecord record;
    record.members = uint16_t(members), record.playerLimit = limit;
    record.addPlayer(GuestRoomCase::player(bytes, 0));
    for (unsigned slot = 0; slot < 16; ++slot) name[slot] = record.players[slot].name[0];
    return record.members;
}
__declspec(dllexport) void guestReceive(GuestRoomCase* visit, const uint8_t* message) {
    spectrobes::GuestRoom::Message got;
    got.members = GuestRoomCase::at<uint16_t>(message, 0);
    got.slot = GuestRoomCase::at<int16_t>(message, 2);
    got.player = GuestRoomCase::player(message, 4);
    visit->room.receive(got);
}
// `in`: pressed, held, x, y, B, the wireless state and this station's number.
__declspec(dllexport) int guestUpdate(GuestRoomCase* visit, const int* in, int* events, int* out, uint8_t* save) {
    guest_room_test::Host host;
    host.own = uint16_t(in[6]);
    visit->room.update({in[0] != 0, in[1] != 0, in[2], in[3], in[4] != 0}, in[5], host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& room = visit->room;
    const int values[]{int(room.step()), room.result(), int(room.exit()), room.leaveTimer(), room.linkTimer(), room.notice(),
                       int(room.drag()), room.scroll(), room.bar(), room.screenBrightness(0), room.screenBrightness(1)};
    std::copy(std::begin(values), std::end(values), out);
    visit->write();
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    return int(host.events.size());
}

}

#endif
