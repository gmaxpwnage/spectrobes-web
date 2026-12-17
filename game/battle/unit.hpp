#pragma once

#include "collision.hpp"
#include <array>

namespace spectrobes::battle {

struct Arena {
    int width = 0, depth = 0, radius = 0, stiffness = 0;
    Vector3 origin{};
    const int32_t* shadowScales = nullptr;
};

struct Rotation {
    int acceleration = 0, damping = 0, velocity = 0, limit = 0, angle = 0;

    void tick() {
        velocity = std::clamp(velocity + acceleration, -limit, limit);
        angle = int32_t(uint32_t(angle) + uint32_t(velocity));
        velocity = fixedProduct(velocity, damping);
        // The angular cutoff tests a signed halfword after adding 128.
        if (!acceleration && int16_t(velocity + 128) <= 256) velocity = 0;
    }
};

// Decoded actions. The script source resolves cartridge function pointers
// to operations and provides their operands. No guest addresses are called.
struct Instruction {
    enum class Op { wait, fallback, remember, jump, setParameter, external };
    Op op = Op::wait;
    uint16_t argument = 0;
    uint32_t value = 0;
};

struct Unit : Body {
    Point velocity{};
    int direction = 0, thrust = 0, friction = 0, limit = 0, speed = 0;
    int lift = 0, gravity = 0, bounce = 0, vertical = 0, altitude = 0;
    std::array<Rotation, 3> rotation{};
    Vector3 offset{}, position{}, shadow{};
    int scale = 0, shadowScale = 0;
    uint16_t state = 0, effects = 0, pending = 0, action = 0, fallback = 0;
    uint16_t wait = 0, parameter = 0;
    uint32_t frameValue = 0;
    std::array<int16_t, 4> timers{};
    bool retire = false;

    bool active() const { return present && !hidden; }

    // 0209F410. The high byte determines priority. Equal priority replaces.
    bool request(uint16_t next) {
        if ((next >> 8) < (pending >> 8)) return false;
        pending = next;
        return true;
    }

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
        const auto next = uint8_t(pending);
        if (!(effects & 1) && pending && ((effects & 2) || next != action)) {
            state |= 256;
            action = next;
            host.restart(action);
            wait = 1;
        }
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

    // 0209ABA4. The reported speed precedes limiting. Position uses the
    // limited velocity, and friction applies only after displacement.
    void move(const MovementTables& tables) {
        if (flags & 1) {
            vertical += lift + gravity;
            altitude += vertical;
            if (altitude > 0) state |= 1;
            else {
                altitude = 0;
                vertical = state & 1 ? fixedProduct(-vertical, bounce) : 0;
                state &= ~1;
            }
        }
        if (speed < limit) {
            const int angle = direction >> 18;
            velocity.x += fixedProduct(tables.sin(angle), thrust);
            velocity.y += fixedProduct(tables.sin(angle + 256), thrust);
        }
        const int squared = fixedProduct(velocity.x, velocity.x) + fixedProduct(velocity.y, velocity.y);
        speed = distance(squared);
        if (squared > fixedProduct(limit, limit) && speed) {
            const int ratio = int(((int64_t(limit) << 32) / speed + (1 << 19)) >> 20);
            velocity.x = fixedProduct(velocity.x, ratio);
            velocity.y = fixedProduct(velocity.y, ratio);
        }
        center.x += velocity.x;
        center.y += velocity.y;
        if (!(state & 1) && !altitude) {
            auto damp = [&](int v) {
                v = fixedProduct(v, friction);
                return !thrust && std::abs(v) <= 128 ? 0 : v;
            };
            velocity = {damp(velocity.x), damp(velocity.y)};
        }
        for (auto& axis : rotation) axis.tick();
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
        position = {center.x + offset.x + arena.origin.x * 4096 - bias,
                    altitude + offset.y + arena.origin.y * 4096,
                    center.y + offset.z + arena.origin.z * 4096 - bias};
        shadow = {position.x, 4096, position.z};
        if (arena.shadowScales) shadowScale = arena.shadowScales[(radius >> 12) & 31];
        pending = 0;
        state &= ~256;
        push = {};
        thrust = lift = 0;
        for (auto& axis : rotation) axis.acceleration = 0;
    }

    // 0209B180
    void finish() {
        if (!present) return;
        hidden = false;
        if (retire) present = retire = false;
    }
};

} // namespace spectrobes::battle
