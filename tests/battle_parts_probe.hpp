// Small callbacks of a battle: the backdrop, the models for a weapon, the announcement of a course and a revival (overlay 4).
#pragma once

#include <cassert>

#include "../game/battle/controls.hpp"
#include "../game/battle/gear.hpp"
#include "../game/battle/stage.hpp"
#include "script_probe.hpp"

namespace battle_parts_test {
using namespace spectrobes::battle;

inline void testBattleParts() {
    Stage stage;
    assert(!stage.turn() && !stage.backdrop.yaw);
    stage.update = 0x020A8404;
    assert(stage.turn() && stage.backdrop.yaw == 128);
    Gear gear;
    gear.look = 7;
    assert(gear.tick(0) && gear.look == 7);
    gear.update = 0x020A7520;
    assert(gear.tick(2) && gear.look == 0 && gear.tick(3) && gear.look == 4);
}
} // namespace battle_parts_test

#ifdef REFERENCE_TEST
extern "C" int battleBackdrop(uint32_t tag, unsigned yaw) {
    spectrobes::battle::Stage stage;
    stage.update = tag, stage.backdrop.yaw = uint16_t(yaw);
    return stage.turn() ? stage.backdrop.yaw : -1;
}
extern "C" int battleWeaponLook(uint32_t tag, unsigned weapon) {
    spectrobes::battle::Gear gear;
    gear.update = tag;
    return gear.tick(uint16_t(weapon)) ? gear.look : -1;
}
extern "C" bool battleAnnounce(uint32_t tag, uint32_t* battle, uint16_t* ended) {
    return spectrobes::battle::ControlDisplay::announce(tag, *battle, *ended);
}
// p: side, the leader's place, state, maximum, then two random numbers. Out: place, radius, state, health, both phases.
extern "C" bool battleRevive(const uint8_t* image, unsigned length, uint32_t definition, uint32_t tag, int* p) {
    using namespace spectrobes::battle;
    script_test::Services host;
    host.units.resize(6);
    host.numbers = {uint32_t(p[5]), uint32_t(p[6])};
    host.units[p[0] * 3].center = {p[1], p[2]};
    UnitScript<script_test::Services> script{{image, length, 0x020957E0}, definition, host};
    script.phase = script.previousPhase = 4;
    Unit& unit = host.units[p[0] * 3 + 1];
    unit.side = p[0], unit.state = p[3], unit.maxHp = p[4];
    Instruction command;
    command.op = Instruction::Op::external, command.value = tag;
    if (!script.execute(unit, command)) return false;
    p[0] = unit.center.x, p[1] = unit.center.y, p[2] = unit.radius, p[3] = unit.state, p[4] = host.health;
    p[5] = script.phase, p[6] = script.previousPhase;
    return true;
}
#endif
