#pragma once

#include <cassert>
#include <vector>

#include "../game/duel_setup.hpp"
#include "link_record_bytes.hpp"

namespace duel_setup_test {

using spectrobes::DuelSetup;
using spectrobes::LinkBattleSave;
using spectrobes::LinkRecord;

// Sounds, requests from 100 on, a guest's kind from 200, the player limit less 1
// from 300, and a team built from 400.
struct Host {
    std::vector<int> events;
    std::array<uint8_t, 888> other{};
    void sound(int number) { events.push_back(number); }
    void request(DuelSetup::Request request) { events.push_back(100 + int(request)); }
    void playerLimit(int limit) { events.push_back(300 + limit - 1); }
    void joining(uint16_t kind) { events.push_back(200 + kind); }
    void buildTeam(int side) { events.push_back(400 + side); }
    std::array<uint8_t, 888> received(int) const { return other; }
};

inline void testDuelSetup() {
    using Step = DuelSetup::Step;
    LinkRecord record;
    LinkBattleSave save;
    save.teams[1][0x314] = 9, save.maxHp = 70;
    DuelSetup duel(record, save, false);
    Host host;
    host.other[0] = 'H';
    DuelSetup::Input idle{}, fight{};
    fight.pressed = true, fight.x = 150, fight.y = 50;
    duel.update(idle, 1, false, 0, 0, false, host), duel.update(idle, 1, false, 0, 0, false, host);
    duel.update(fight, 1, false, 0, 0, false, host);
    assert(duel.result() == DuelSetup::battle && duel.step() == Step::confirming && duel.leaveTimer() == 40);
    // Waiting for the host, then changing to the team: back to the menu.
    duel.update(idle, 1, false, 0, 0, false, host);
    assert(duel.shown() == DuelSetup::battleShown);
    DuelSetup::Input other = fight;
    other.y = 100;
    duel.update(other, 1, false, 0, 22, false, host);
    assert(duel.step() == Step::choosing && duel.shown() == DuelSetup::changedMind && duel.result() == DuelSetup::undecided);
    duel.update(fight, 1, false, 21, 21, false, host);
    duel.update(idle, 1, false, 22, 22, false, host);
    assert(duel.step() == Step::preparing && duel.linkTimer() == DuelSetup::linkWait);
    host.events.clear();
    duel.update(idle, 1, false, 22, 22, false, host);
    assert(save.battleMode == 2 && save.teams[1][0x314] == 0 && save.hp == 70 && duel.battleLink().side == 1);
    duel.update(idle, 1, false, 22, 22, false, host);
    duel.update(idle, 1, false, 22, 22, false, host);
    assert(duel.step() == Step::linking && record.wirelessOn == 2 && host.events.back() == 104);
    duel.update(idle, 5, false, 22, 22, false, host);
    assert(duel.shown() == DuelSetup::linkedShown);
    duel.update(idle, 5, false, 23, 23, false, host), duel.update(idle, 5, false, 23, 23, false, host);
    assert(duel.step() == Step::sending);
    duel.update(idle, 5, false, 23, 23, true, host);
    duel.update(idle, 5, false, 24, 24, true, host);
    assert(save.teams[0][0] == 'H' && record.wirelessOn == 1 && duel.step() == Step::closing);
}

} // namespace duel_setup_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct DuelSetupCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::LinkBattleSave battle;
    spectrobes::DuelSetup duel;
    DuelSetupCase(const uint8_t* save, uint32_t saveAt, bool hosting)
        : LinkSaveBytes(save, saveAt), record(read(save)), duel(record, battle, hosting) {}
};

namespace duel_setup_test {
struct ReferenceHost : Host {
    const uint8_t* buffers = nullptr;
    std::array<uint8_t, 888> received(int side) const {
        std::array<uint8_t, 888> team;
        std::copy_n(buffers + 888 * side, 888, team.begin());
        return team;
    }
};
}

extern "C" {

// `battle`: the save from 0x990 (both teams) and the four halves at 0x10A8, 0x10AA, 0x15FC, 0x15FE.
__declspec(dllexport) DuelSetupCase* duelCreate(const uint8_t* save, uint32_t saveAt, const uint8_t* teams, const uint16_t* halves,
                                                int hosting, int top, int bottom) {
    auto* visit = new DuelSetupCase(save, saveAt, hosting != 0);
    for (unsigned i = 0; i < 2; ++i) std::copy_n(teams + 888 * i, 888, visit->battle.teams[i].begin());
    visit->battle.battleArgument = halves[0], visit->battle.battleMode = halves[1];
    visit->battle.hp = halves[2], visit->battle.maxHp = halves[3];
    visit->duel.setBrightness(top, bottom);
    return visit;
}
__declspec(dllexport) void duelDestroy(DuelSetupCase* visit) { delete visit; }
// `in`: pressed, x, y, B, the wireless state, alone, what the host and the guest show, and the transfer's flag.
__declspec(dllexport) int duelUpdate(DuelSetupCase* visit, const int* in, const uint8_t* buffers, int* events, int* out, uint8_t* save,
                                     uint8_t* teams, uint16_t* halves) {
    duel_setup_test::ReferenceHost host;
    host.buffers = buffers;
    visit->duel.update({in[0] != 0, in[1], in[2], in[3] != 0}, in[4], in[5] != 0, uint16_t(in[6]), uint16_t(in[7]), in[8] != 0, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& duel = visit->duel;
    const auto& fields = duel.battleLink();
    const int values[]{int(duel.step()), duel.result(), int(duel.exit()), duel.leaveTimer(), duel.linkTimer(), duel.mindChanged(),
                       duel.shown(), fields.side, fields.first, fields.second, fields.third,
                       duel.screenBrightness(0), duel.screenBrightness(1)};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    for (unsigned i = 0; i < 2; ++i) std::copy(visit->battle.teams[i].begin(), visit->battle.teams[i].end(), teams + 888 * i);
    halves[0] = visit->battle.battleArgument, halves[1] = visit->battle.battleMode;
    halves[2] = visit->battle.hp, halves[3] = visit->battle.maxHp;
    return int(host.events.size());
}

}

#endif
