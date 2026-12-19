#pragma once

#include "unit_script.hpp"

namespace spectrobes::battle {

// 020A70FC. The two teams see opposite directions on the same pad.
// Both shoulders suppress steering, even if movement was requested.
inline void steer(Unit& unit, uint16_t keys, int thrust) {
    if ((keys & 0x300) == 0x300) return;
    int angle;
    switch (keys & 0xF0) {
        case 0x40: angle = 0x0000; break;
        case 0x80: angle = 0x8000; break;
        case 0x20: angle = 0x4000; break;
        case 0x10: angle = 0xC000; break;
        case 0x60: angle = 0x2000; break;
        case 0x50: angle = 0xE000; break;
        case 0xA0: angle = 0x6000; break;
        case 0x90: angle = 0xA000; break;
        default: return;
    }
    if (unit.side) angle ^= 0x8000;
    unit.thrust = thrust;
    unit.direction = unit.rotation[0].angle = angle << 12;
}

// 020A6FE4 and 020A706C. Only living partners already in formation
// actions 10 and 11 accept the leader's motion and follow-up request.
inline void controlLeader(std::vector<Unit>& units, const Combat& combat, unsigned side,
                          bool moving, uint16_t keys, int thrust) {
    if (!(combat.flags & 1) || (keys & 8)) return;
    const bool direction = keys & 0xF0;
    if (!moving && !direction) return;
    auto& leader = units[side*3];
    if (direction) {
        if (!moving) leader.request(0x109);
        steer(leader, keys, thrust);
    } else leader.request(0x108);
    for (unsigned slot = 1; slot < 3; ++slot) {
        auto& partner = units[side*3+slot];
        if (!partner.present || !combat.teams[side].hp[slot]) continue;
        if (partner.action != 10 && partner.action != 11) continue;
        partner.request(direction ? 0x10B : 0x10A);
        partner.thrust = leader.thrust;
        partner.direction = leader.direction;
        partner.rotation[0].angle = leader.rotation[0].angle;
    }
}

// A number of species use a one-instruction return, or a two-instruction
// tail call to the same formation controller. Resolve only those shapes.
// The destination is still dispatched through the native switch below.
inline uint32_t controllerTag(ScriptImage image, uint32_t tag) {
    uint32_t first, second, destination;
    if (!image.word(tag, first)) return tag;
    if (first == 0xE12FFF1E) return 0;
    if (first == 0xE59FC000 && image.word(tag+4, second) && second == 0xE12FFF1C &&
        image.word(tag+8, destination)) return destination;
    return tag;
}

struct UnitController {
    Unit& unit;
    Targeting targeting;

    // 020A8248. Slot 1 stands left of the leader and slot 2 right,
    // with the formation reversed for the team facing the other way.
    Point formationPoint(const Unit& leader) const {
        constexpr int angles[2][2] = {{0x3000, 0xD000}, {0xB000, 0x5000}};
        const int angle = angles[unit.side][unit.slot == 2] >> 6;
        return {leader.center.x + targeting.tables.sin(angle) * 32,
                leader.center.y + targeting.tables.sin(angle + 256) * 32};
    }

    // 020A7688, 020A7778, 020A7804. Waiting partners have a wide
    // tolerance. Active followers either align with the leader or close
    // the gap at 9/8 of the team's acceleration.
    void follow(uint32_t tag, int thrust) {
        const auto& leader = targeting.units[unit.side*3];
        const auto goal = formationPoint(leader);
        const int dx = goal.x - unit.center.x, dz = goal.y - unit.center.y;
        const int squared = fixedProduct(dx, dx) + fixedProduct(dz, dz);
        if (tag == 0x020A7778) {
            if (squared >= 16*16*4096) unit.request(0x109);
            return;
        }
        const bool align = tag == 0x020A7804;
        if (squared < 2*2*4096) {
            unit.center = goal;
            if (align) {
                unit.center.x += 2048;
                unit.center.y += 2048;
                unit.thrust = leader.thrust;
                unit.direction = leader.direction;
                unit.velocity = {};
                unit.rotation[0].angle = leader.rotation[0].angle;
                unit.request(leader.action == 9 ? 0x10B : 0x10A);
            }
        } else {
            const int bearing = targeting.tables.direction(dx, dz) << 6;
            unit.direction = int16_t(bearing) * 4096;
            if (align) unit.rotation[0].angle = unit.direction;
            unit.thrust = thrust + (thrust >> 3);
        }
        if (!align && leader.action != 9) unit.request(0x10A);
    }

    void pursue(int thrust) {
        if (!--unit.parameter) unit.request(thrust ? 0x108 : 0x109);
        unit.aim = unit.candidate;
        targeting.nearest(unit, 32768);
        unit.candidate = unit.aim;
        unit.direction = unit.rotation[0].angle = unit.aim.bearing;
        if (thrust) unit.thrust = thrust;
    }

    void track(uint32_t tag) {
        const bool homing = tag == 0x020A5CE8;
        if (homing) {
            unit.thrust = 2560;
            unit.rotation[0].velocity = 58720256;
        }
        const unsigned index = unsigned(unit.aim.index);
        if (index >= targeting.units.size()) return;
        const auto& target = targeting.units[index];
        const int angle = targeting.tables.direction(target.center.x - unit.center.x,
                                                     target.center.y - unit.center.y) << 6;
        if (homing) {
            const int current = unit.direction >> 12;
            const int positive = uint16_t(angle - current);
            const int negative = uint16_t(current - angle);
            unit.direction += (positive < negative ? positive : -negative) * 1024;
        } else {
            if (target.present && targeting.hp(index)) unit.direction = unit.rotation[0].angle = angle << 12;
            if (tag == 0x020A4A64 && targeting.inReach(unit, targeting.hp(unit.index), 4))
                unit.velocity = {};
        }
    }

    bool update(uint32_t tag, Techniques& techniques, int thrust) {
        switch (tag) {
            case 0: break;
            case 0x020A5390: case 0x020A5668: case 0x020A7688: follow(0x020A7688, thrust); break;
            case 0x020A53B8: case 0x020A5690: case 0x020A7778: follow(0x020A7778, thrust); break;
            case 0x020A53E0: case 0x020A56B8: case 0x020A7804: follow(0x020A7804, thrust); break;
            // Separate species scripts share the same turn countdown
            // and target selection. Only the pursuit thrust differs.
            case 0x020A3C58: case 0x020A3E7C: case 0x020A41BC: case 0x020A42B8:
            case 0x020A9A20: case 0x020A9B1C: case 0x020A9C18: case 0x020B7A58:
            case 0x020B7B70: case 0x020B7C6C: case 0x020B7D68: case 0x020B7E64:
            case 0x020B8150: case 0x020B824C: case 0x020B8348: case 0x020B864C:
            case 0x020B8778: case 0x020B8A3C: case 0x020B8B88: case 0x020B8E4C:
            case 0x020B8F68: case 0x020B927C: case 0x020B9394: case 0x020B9490:
            case 0x020B958C: case 0x020B9688: case 0x020B9784: case 0x020B9880:
            case 0x020B9998: case 0x020B9C84: case 0x020B9D80: case 0x020B9E7C:
            case 0x020B9F98: case 0x020BA094: case 0x020BA190: case 0x020BA28C:
            case 0x020BA3CC: case 0x020BA514: case 0x020BA654: case 0x020BA95C:
            case 0x020BAA58: case 0x020BAB54: case 0x020BAC50: case 0x020BAD4C:
            case 0x020BAE98: case 0x020BAF94: case 0x020BB090: case 0x020BB99C:
                pursue(0); break;
            case 0x020A3BDC: case 0x020BB920:
                pursue(128); break;
            case 0x020A3E00: case 0x020A99A4: case 0x020B8DD0: case 0x020B9708:
            case 0x020B9804: case 0x020B991C: case 0x020BA498: case 0x020BA8E0:
            case 0x020BAE1C: case 0x020BAF18:
                pursue(192); break;
            case 0x020A4140: case 0x020B89C0: case 0x020B960C: case 0x020B9C08:
            case 0x020B9D04: case 0x020B9F1C: case 0x020BA018: case 0x020BA210:
            case 0x020BAAD8: case 0x020BB014:
                pursue(256); break;
            case 0x020A423C: case 0x020A9AA0: case 0x020A9B9C: case 0x020B7AF4:
            case 0x020B7BF0: case 0x020B7CEC: case 0x020B7DE8: case 0x020B82CC:
            case 0x020B86FC: case 0x020B8B0C: case 0x020B8EEC: case 0x020B9200:
            case 0x020B9318: case 0x020B9414: case 0x020B9510: case 0x020B9E00:
            case 0x020BA114: case 0x020BA350: case 0x020BA5D8: case 0x020BABD4:
            case 0x020BACD0:
                pursue(320); break;
            case 0x020B79DC:
                pursue(384); break;
            case 0x020B80D4: case 0x020B81D0: case 0x020B85D0: case 0x020BA9DC:
                pursue(448); break;
            case 0x020A5CE8: case 0x020A4FC4: case 0x020A4CC4: case 0x020A4A64:
                track(tag);
                break;
            case 0x020A58FC: case 0x020A57E0: unit.rotation[0].velocity = 75497472; break;
            case 0x020A4568: unit.rotation[1].velocity = 75497472; break;
            case 0x020A5B00: case 0x020A4134: case 0x020A403C:
            case 0x020A5380: case 0x020A529C: unit.rotation[1].velocity = 58720256; break;
            case 0x020AA794:
                unit.rotation[1].velocity = 50331648;
                unit.offset.y = 65536;
                break;
            case 0x020A484C: unit.lift = 1152; break;
            case 0x020A9EF4: unit.vertical = 6144; break;
            case 0x020A9EB8:
                if (unit.state & 1) break;
                unit.request(0x219);
                [[fallthrough]];
            case 0x020A9DC8:
                unit.velocity = {};
                unit.speed = unit.vertical = 0;
                break;
            case 0x020A9CA8: {
                const unsigned ticks = techniques.arcTicks++;
                if (ticks > 8) unit.direction += unit.slot == 1 ? 8388608 : -8388608;
                unit.rotation[0].angle = unit.direction;
                const int angle = unit.direction >> 18;
                unit.velocity = {4 * targeting.tables.sin(angle), 4 * targeting.tables.sin(angle + 256)};
                if (ticks > 30) unit.request(0x21C);
                break;
            }
            default: return false;
        }
        return true;
    }
};

} // namespace spectrobes::battle
