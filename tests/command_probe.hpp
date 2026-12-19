#pragma once

#include "../game/battle/commands.hpp"

#ifdef REFERENCE_TEST
namespace command_test {
using namespace spectrobes::battle;

struct Events {
    const int* input;
    int* next;

    unsigned commandDefinition(unsigned index) { return index ? input[18+index] : 0x020EB55C; }
    void playSound(int, int id) { *next++ = id; }
    void notice(int x, int y) { *next++ = (x << 16) | y; }
    void launch(unsigned index, const Launch& effect) {
        *next++ = effect.definition;
        *next++ = index;
        *next++ = effect.distance;
        *next++ = effect.angles.x;
        *next++ = effect.angles.y;
        *next++ = effect.angles.z;
    }
};

extern "C" void commandTest(const uint8_t* image, unsigned size, const int* in, int* out) {
    Scene scene;
    auto& battle = scene.combat;
    auto& a = scene.actions[0];
    auto& team = battle.teams[0];
    auto& record = scene.records.sides[0];
    auto& leader = scene.units[0];
    battle.mode = Mode(in[0]);
    battle.local = in[1];
    battle.flags = 3;
    battle.combo = in[2];
    a.mode = in[3];
    a.lock = in[4];
    a.soundDelay = in[5];
    a.bothPressed = in[6];
    a.charge = in[7];
    a.reserve = in[8];
    record.reserveStage = in[9];
    record.battleFlags = in[10];
    team.variant = in[11];
    for (int j = 0; j < 4; ++j) a.equipment.enabled[j] = in[12] & (1 << j);
    a.equipment.firstPower = 81;
    a.equipment.secondPower = -113;
    a.equipment.hasUltimate = in[12] & 16;
    a.equipment.ultimate = 7;
    a.equipment.allowLinkedUltimate = in[13];
    a.equipment.allowLinkedItem = in[14];
    leader.action = in[15];
    leader.pending = in[16];
    leader.timers[2] = a.firstDelay[0] = in[17];
    leader.timers[3] = a.secondDelay[0] = in[18];
    for (int i = 1; i <= 2; ++i) {
        auto& unit = scene.units[i];
        unit.present = a.partners[i-1].present = in[18+i] != 0;
        team.hp[i] = in[20+i];
        unit.action = in[22+i];
        unit.fallback = 8;
        unit.commandStyle = in[24+i];
        a.partners[i-1].traits = 1;
    }
    Events host{in, out+20};
    CommandMenu<Events> menu(host, {image, size, 0x020957E0}, scene, 0, in[27], in[28], in[29]);
    a.tick(battle, 0, in[27], in[29], false, menu);
    const int state[] = {int(a.available), a.mode, a.lock, a.soundDelay, a.bothPressed,
        a.charge, a.reserve, record.battleFlags, team.variant, a.equipment.enabled[3],
        leader.attack, leader.pending, scene.units[1].queued, scene.units[2].queued,
        scene.units[1].fallback, scene.units[2].fallback, int(battle.flags), battle.combo,
        a.page, a.selectedPartner};
    std::copy(std::begin(state), std::end(state), out);
}
extern "C" void partnerMenu(const uint8_t* image, unsigned size, const int* in, int* out) {
    Scene scene;
    auto& a = scene.actions[0];
    a.page = in[0];
    a.subpage = in[1];
    a.selectedPartner = in[2];
    a.charge = Actions::full;
    a.reserve = in[3];
    for (unsigned i = 0; i < 6; ++i) {
        scene.units[i].present = in[4] & (1 << i);
        scene.combat.teams[i/3].hp[i%3] = (in[5] >> i) & 1;
    }
    scene.units[0].action = in[6];
    auto& partner = scene.units[a.selectedPartner];
    partner.commandIcons = {31, 32, 33};
    int inputs[21]{};
    inputs[19] = inputs[20] = in[7];
    Events host{inputs, out+12};
    CommandMenu<Events> menu(host, {image, size, 0x020957E0}, scene, 0, 0, in[8], in[9]);
    a.tick(scene.combat, 0, 0, in[9], false, menu);
    const int state[] = {int(a.available), a.page, a.subpage, a.selectedPartner, a.charge,
        a.reserve, scene.units[0].pending, partner.queued, partner.commandIcons[0],
        partner.commandIcons[1], partner.commandIcons[2], partner.fallback};
    std::copy(std::begin(state), std::end(state), out);
}

} // namespace command_test
#endif
