#pragma once

#include "unit_script.hpp"

namespace spectrobes::battle {

// The unit's second contact callback runs after its normal damage or
// guard reaction. Some techniques need to unwind even on a blocked hit.
template<class Host>
bool interruptTechnique(uint32_t tag, Unit& unit, Techniques& move, uint16_t& heldSelect,
                        uint16_t previousCombo, uint16_t opponentFlags, Host& host) {
    auto stopSound = [&](unsigned id) { host.audioControl(0, id); };
    auto land = [&] {
        unit.flags &= ~1;
        unit.state &= ~1;
        unit.vertical = unit.altitude = 0;
    };
    auto spawn = [&](uint32_t definition) { host.spawn(Launch{definition}); };

    switch (tag) {
        case 0: break;
        case 0x020A5E60: heldSelect = 0; break;
        case 0x020A5A20: unit.offset.y = unit.vertical = 0; break;
        case 0x020A57A4: unit.vertical = 0; stopSound(81); break;
        case 0x020A3F28:
            unit.offset.y = 0;
            if (auto* effect = host.attachment()) {
                effect->retire = true;
                host.detach();
            }
            break;
        case 0x020A4958: stopSound(97); break;
        case 0x020A51B8: case 0x020BF938: case 0x020BEC58:
        case 0x020BFBB4: case 0x020BE720: unit.offset.y = 0; break;
        case 0x020A4634:
            land();
            unit.offset.y = 0;
            stopSound(94);
            break;
        case 0x020A4330:
            unit.state &= ~1;
            unit.offset.y = unit.rotation[1].angle = unit.vertical = 0;
            stopSound(97);
            break;
        case 0x020AA630: land(); unit.offset.y = 0; break;
        case 0x020B87F0: case 0x020B8C00: land(); break;
        case 0x020A4EB8: case 0x020A9C90: case 0x020B73E8: case 0x020BBE38:
        case 0x020BBCD0: case 0x020BCA00: case 0x020BF7E4: stopSound(81); break;
        case 0x020AA968: stopSound(78); break;
        case 0x020AB080: case 0x020BE984: stopSound(88); break;
        case 0x020BBB48: stopSound(98); break;
        case 0x020BD170: unit.offset.y = 0; stopSound(78); break;
        case 0x020BF2A0: unit.offset.y = 0; stopSound(98); break;
        case 0x020BCE0C: {
            auto& roll = unit.rotation[2];
            roll.angle = roll.acceleration = roll.velocity = unit.offset.y = 0;
            stopSound(81);
            break;
        }
        case 0x020BB240: unit.friction = 3904; break;
        case 0x020BDD54:
            if (!(opponentFlags & 2)) spawn(0x020F2460);
            break;
        case 0x020BE010:
        case 0x020BD55C: {
            const bool phased = tag == 0x020BD55C;
            if ((previousCombo >> 8) == 1 && (opponentFlags & 2) && !move.returnEffectShown &&
                (!phased || move.healthPhase == 2)) {
                spawn(phased ? 0x020F2AE8 : 0x020F1A48);
                move.returnEffectShown = true;
            }
            if (phased) {
                if (move.healthPhase == 1) spawn(0x020F2920);
                land();
                unit.velocity = {};
            } else if (unit.flags & 64) {
                spawn(0x020F1880);
            }
            break;
        }
        default: return false;
    }
    return true;
}

} // namespace spectrobes::battle
