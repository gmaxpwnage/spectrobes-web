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

    enum class Cutoff { signedHalfword, unsignedHalfword };

    void tick(Cutoff cutoff) {
        velocity = std::clamp(velocity + acceleration, -limit, limit);
        angle = int32_t(uint32_t(angle) + uint32_t(velocity));
        velocity = fixedProduct(velocity, damping);
        // The two routines use different halfword extensions here.
        const auto biased = uint16_t(velocity + 128);
        const int test = cutoff == Cutoff::signedHalfword ? int16_t(biased) : int(biased);
        if (!acceleration && test <= 256) velocity = 0;
    }
};

// A targeting command captures the location at selection time. Actors
// inherit that snapshot even if the selected unit moves or is removed.
struct Aim {
    int index = -1;
    int distance = 0, bearing = 0;
    Point center{};
    int altitude = 0;
};

struct MovingObject : Body {
    Aim aim{};
    unsigned side = 0;
    Point velocity{};
    int direction = 0, thrust = 0, friction = 0, limit = 0, speed = 0;
    int lift = 0, gravity = 0, bounce = 0, vertical = 0, altitude = 0;
    std::array<Rotation, 3> rotation{};
    Vector3 offset{}, position{};
    uint16_t state = 0, effects = 0, pending = 0, action = 0, wait = 0;
    uint32_t frameValue = 0;
    bool retire = false;

    bool active() const { return present && !hidden; }

    // 0209F410, 020A2018. The high byte determines priority. Equal priority replaces.
    bool request(uint16_t next) {
        if ((next >> 8) < (pending >> 8)) return false;
        pending = next;
        return true;
    }

    template<class Host>
    void selectAction(Host& host) {
        const auto next = uint8_t(pending);
        if (!(effects & 1) && pending && ((effects & 2) || next != action)) {
            state |= 256;
            action = next;
            host.restart(action);
            wait = 1;
        }
    }

protected:
    bool integrateHeight() {
        vertical += lift + gravity;
        altitude += vertical;
        if (altitude > 0) {
            state |= 1;
            return false;
        }
        const bool landed = state & 1;
        altitude = 0;
        vertical = landed ? fixedProduct(-vertical, bounce) : 0;
        state &= ~1;
        return landed;
    }

    // The speed field is measured before limiting. Friction changes
    // velocity only after the current displacement has been applied.
    void integratePlane(const MovementTables& tables, bool accelerate) {
        if (accelerate) {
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
    }

    void publishPosition(const Arena& arena) {
        constexpr int bias = 256 * 4096;
        position = {center.x + offset.x + arena.origin.x * 4096 - bias,
                    altitude + offset.y + arena.origin.y * 4096,
                    center.y + offset.z + arena.origin.z * 4096 - bias};
        pending = 0;
        state &= ~256;
        thrust = lift = 0;
        for (auto& axis : rotation) axis.acceleration = 0;
    }
};

} // namespace spectrobes::battle
