#pragma once

#include "unit.hpp"

namespace spectrobes::battle {

// The 788-byte actor pool contains attacks and recovery effects.
// An attached actor can copy selected parts of its owner's pose each tick.
struct Actor : MovingObject {
    enum class Effect : uint16_t { none, damage, heal, other };
    enum class Filter { external, any, enemy, ally, owner, firstTimer, secondTimer };
    enum class Response {
        external, none, consume, secondTimer, directional, radial, faceActor, faceOwner
    };
    bool customPredicate = true, customFollowup = true;
    Filter filter = Filter::external;
    Response response = Response::external;
    int baseForce = 0, force = 0;
    uint32_t effectValue = 0;
    uint16_t modelFlags = 0;
    uint16_t delay = 0;
    bool reactOnContact = false;
    uint16_t affinity = 0, impact = 0;
    Effect effect = Effect::none;
    int multiplier = 4096;
    int16_t power = 0, lifetime = 0;
    uint16_t recovery = 0;
    int owner = -1, parent = -1, lastTarget = -1;
    Vector3 scale{};

    // 020A03B0. The last tick still participates in contact resolution.
    void countdown() {
        if (lifetime && !--lifetime) retire = true;
    }

    // 0209FE5C. Landing requests action 6 with priority 2. Bounds are
    // integer arena coordinates with a 128-unit margin on all four sides.
    void move(const Arena& arena, const MovementTables& tables) {
        if (flags & 1) {
            if (integrateHeight()) request(0x206);
        } else state &= ~1;
        integratePlane(tables, true);
        const int x = (center.x >> 12) - 256;
        const int z = (center.y >> 12) - 256;
        if (x < -128 || z < -128 || x >= arena.width + 128 || z >= arena.depth + 128)
            retire = true;
        for (auto& axis : rotation) axis.tick(Rotation::Cutoff::unsignedHalfword);
    }

    // 0209FCB0, 020A0FE4. Attachment runs after action selection but
    // before the wait check, including frames with no new command.
    template<class Host>
    void runScript(const std::vector<Unit>& units, Host& host) {
        selectAction(host);
        if (owner >= 0 && unsigned(owner) < units.size()) {
            const auto& unit = units[owner];
            if (flags & 256) {
                center = unit.center;
                altitude = unit.altitude;
            }
            if (flags & 512) {
                center.x += unit.offset.x;
                center.y += unit.offset.z;
                altitude += unit.offset.y;
            }
            if (flags & 1024) {
                for (unsigned i = 0; i < rotation.size(); ++i)
                    rotation[i].angle = unit.rotation[i].angle;
            }
        }
        if (--wait) return;
        for (;;) {
            const auto command = host.next();
            if (command.op == Instruction::Op::wait) {
                wait = command.argument;
                frameValue = command.value;
                return;
            }
            if (!host.execute(*this, command)) return;
        }
    }

    // 0209FBA4
    void publish(const Arena& arena) { publishPosition(arena); }

    // 020A0440. An actor can be both hidden and marked for removal.
    template<class Host>
    void finish(Host& host) {
        if (!present) return;
        hidden = false;
        if (!retire) return;
        host.releaseActor(*this);
        present = retire = false;
    }
};

} // namespace spectrobes::battle
