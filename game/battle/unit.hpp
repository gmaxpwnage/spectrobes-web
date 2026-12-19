#pragma once

#include "motion.hpp"

namespace spectrobes::battle {

// Decoded actions. The script source resolves cartridge function pointers
// to operations and provides their operands. No guest addresses are called.
struct Instruction {
    enum class Op { wait, fallback, remember, jump, setParameter, external };
    Op op = Op::wait;
    uint16_t argument = 0;
    uint32_t value = 0;
};

struct Unit : MovingObject {
    enum class Reaction { external, recordDefeat, guard };
    Reaction reaction = Reaction::external;
    uint32_t identifier = 0;
    bool guarding() const { return action == 7 || action == 8 || action == 10; }

    uint16_t species = 0;
    uint8_t index = 0, slot = 0;
    Vector3 home{};
    Aim candidate{};
    uint16_t kind = 0, affinity = 0, maxHp = 0, defense = 0;
    // Units outside the six party slots have independent health.
    int16_t extraHp = 0;
    int16_t attack = 0;
    int knockbackScale = 0;
    Vector3 shadow{};
    int scale = 0, shadowScale = 0;
    // A partner can keep a command queued until its script enables
    // 0209EAE8. The selected menu icons survive execution.
    uint16_t commandStyle = 0, queued = 0;
    std::array<uint16_t, 3> commandIcons{};
    uint16_t fallback = 0, parameter = 0;
    std::array<int16_t, 4> timers{};

    // 0209B054 runs two unit callbacks first. The last two timers
    // independently restart the fallback script when they expire.
    template<class Host>
    void countdown(Host& host) {
        for (unsigned i = 0; i < timers.size(); ++i) {
            if (timers[i] && !--timers[i] && i >= 2) {
                wait = 1;
                host.restart(fallback);
                state |= 256;
            }
        }
    }

    // 0209AA80. Effects bit 1 allows restarting the same action.
    template<class Host>
    void runScript(Host& host) {
        selectAction(host);
        if (--wait) return;

        // 0209D968..0209DA24. A timed frame ends the current burst.
        // Changing the script cursor continues execution immediately.
        using Op = Instruction::Op;
        for (;;) {
            const auto command = host.next();
            switch (command.op) {
                case Op::wait:
                    wait = command.argument;
                    frameValue = command.value;
                    return;
                case Op::remember: fallback = action; break;
                case Op::fallback:
                    host.restart(fallback);
                    state |= 256;
                    break;
                case Op::jump:
                    host.restart(uint8_t(command.argument));
                    state |= 256;
                    break;
                case Op::setParameter: parameter = command.argument; break;
                case Op::external:
                    if (!host.execute(*this, command)) return;
                    break;
            }
        }
    }

    // 0209ABA4
    void move(const MovementTables& tables) {
        if (flags & 1) integrateHeight();
        integratePlane(tables, speed < limit);
        for (auto& axis : rotation) axis.tick(Rotation::Cutoff::signedHalfword);
    }

    // 0209A794. Consume contact pushes before computing the arena's
    // restoring force. That force affects velocity for the next tick.
    void publish(const Arena& arena, const MovementTables& tables) {
        constexpr int bias = 256 * 4096;
        center.x += push.x;
        center.y += push.y;
        const int dx = bias + arena.width * 2048 - center.x;
        const int dz = bias + arena.depth * 2048 - center.y;
        const int squared = fixedProduct(dx, dx) + fixedProduct(dz, dz);
        const int boundary = arena.radius - radius;
        if (squared > fixedProduct(boundary, boundary)) {
            const int angle = tables.direction(dx, dz);
            const int force = fixedProduct(distance(squared) - boundary, arena.stiffness);
            velocity.x += fixedProduct(tables.sin(angle), force);
            velocity.y += fixedProduct(tables.sin(angle + 256), force);
        }
        publishPosition(arena);
        shadow = {position.x, 4096, position.z};
        if (arena.shadowScales) shadowScale = arena.shadowScales[(radius >> 12) & 31];
        push = {};
    }

    // 0209B180
    void finish() {
        if (!present) return;
        hidden = false;
        if (retire) present = retire = false;
    }
};

} // namespace spectrobes::battle
