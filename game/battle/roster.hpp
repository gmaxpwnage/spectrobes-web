#pragma once

#include "controllers.hpp"
#include "scene.hpp"

namespace spectrobes::battle {

// 020BD678. A returning Ultimate can resume the encounter in either
// phase. Opposing team flags persist even though the units are new.
inline void resumeHealthPhase(Unit& unit, Techniques& technique, uint16_t combo, uint16_t& flags) {
    switch (combo >> 8) {
        case 1:
            if (flags & 16) technique.healthPhase = 2;
            else flags |= 32;
            break;
        case 2:
            if (!(flags & 16)) break;
            if (!(flags & 2) || (flags & 32)) {
                technique.healthPhase = 1;
                unit.flags |= 64;
            } else {
                technique.healthPhase = 2;
            }
            break;
    }
}

// 0209C818. Each living combatant has two initializers. The first
// places the unit and sets its fallback. The second specializes the
// physics, counters and team state for the selected creature.
template<class Host>
bool initializeRosterSlot(Scene& scene, Unit& unit, UnitScript<Host>& script, unsigned encounter) {
    if (!scene.combat.teams[unit.side].hp[unit.slot]) {
        if (unit.kind == 1) return false;
        script.phase = script.previousPhase = 4;
        unit.radius = 0;
        unit.action = 2;
        unit.effects = unit.pending = 0;
        script.primary = 0x0209BC00;
        script.secondary = unit.kind == 2 ? 0x0209EBF4 : 0x0209EBA8;
        return true;
    }

    switch (script.read(script.definition + 8)) {
        case 0x020A81A8: unit.fallback = 8; break;
        case 0x020A81DC: unit.fallback = 9; break;
        case 0x020A81B4: {
            UnitController controller{unit, script.host.targeting()};
            unit.center = controller.formationPoint(scene.units[unit.side * 3]);
            unit.request(0x10A);
            unit.fallback = 9;
            break;
        }
        default: return false;
    }

    auto& own = scene.records.sides[unit.side];
    auto& flags = scene.records.sides[1-unit.side].battleFlags;
    auto& technique = script.techniques;
    switch (controllerTag(script.image, script.read(script.definition + 12))) {
        case 0: break;
        case 0x020A5E88:
            own.formationThrust = 768 + own.speedStage * 64;
            unit.flags |= 1;
            break;
        case 0x020A5A30: case 0x020A57BC: case 0x020A466C: case 0x020A435C:
            unit.flags |= 1;
            break;
        case 0x020A3D80: unit.flags |= 2; break;
        case 0x020B6CFC: case 0x020B73FC: unit.offset.y = 8 * 4096; break;
        case 0x020B70A8:
            technique.phase = 2;
            technique.stage = 180;
            break;
        case 0x020BB24C:
            technique.ticks = unit.slot == 1 ? 0 : 10;
            unit.offset.y = 12 * 4096;
            break;
        case 0x020BE0E8:
            if (!(flags & 2)) unit.flags |= 64;
            flags |= 16;
            break;
        case 0x020BDDBC:
            if (!(flags & 2)) unit.flags |= 64;
            unit.offset.y = 16 * 4096;
            break;
        case 0x020BD678:
            resumeHealthPhase(unit, technique, scene.previousCombo, flags);
            break;
        default: return false;
    }

    if (unit.kind == 3 && encounter < 33) script.host.spawn(Launch{0x020F1918});
    return script.valid();
}

} // namespace spectrobes::battle
