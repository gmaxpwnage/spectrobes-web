#pragma once

#include "../core/random.hpp"
#include "../core/angles.hpp"
#include "../core/geometry.hpp"
#include "field.hpp"
#include <array>

namespace spectrobes::excavation {

using spectrobes::Vector3;

struct Angles {
    uint16_t x, y, z;
};

enum class Phase : uint32_t { free, settled, airborne };

struct Particle {
    Vector3 position;
    Vector3 velocity;
    Angles spin;
    Angles rotation;
    Phase phase;
};

using Debris = std::array<Particle, 256>;

// 0209CFBC. Spin and orientation belong to the slot for its whole life.
inline void initialize(Debris& pool, Random& random) {
    for (auto& p : pool) {
        p.phase = Phase::free;
        p.spin = {random.below(4095), random.below(4095), random.below(4095)};
        p.rotation = {random.below(65535), random.below(65535), random.below(65535)};
    }
}

// 0209CF38. Settled particles still occupy their slots.
inline void launch(Debris& pool, Vector3 position, Vector3 velocity) {
    for (auto& p : pool) {
        if (p.phase != Phase::free) continue;
        p.position = position;
        p.velocity = velocity;
        p.phase = Phase::airborne;
        return;
    }
}

// 02099BB0. The camera supplies the world position for the hit. The
// launch direction is radial relative to the brush center.
inline void scatter(Debris& pool, AngleTables angles, Vector3 position,
                    unsigned depth, int dx, int dy) {
    const auto index = angles.direction(dy, dx) >> 4;
    const int sine = angles.sinCos[2 * index];
    const int cosine = angles.sinCos[2 * index + 1];
    position.z = (depth + 1) * 256;
    launch(pool, position, {cosine / 5, sine / 5, 512});
}

// 0209CC74. Breath on the microphone lifts all debris off the field.
inline void gust(Debris& pool) {
    for (auto& p : pool) {
        if (p.phase == Phase::free) continue;
        p.velocity.y += 307;
        p.velocity.z += 204;
        p.phase = Phase::airborne;
    }
}

// 0209CD24. World coordinates use fixed point. Project maps a position
// inside the play area to a valid field cell, using the current camera.
template<class Project>
void advance(Debris& pool, const uint8_t* mask, const uint8_t* soil, Project project) {
    auto surfaceHeight = [&](Vector3 position) {
        const auto cell = project(position);
        // A camera outside the game's usual framing can miss the field.
        // Treat that as a blocking surface instead of reading past a row.
        if (unsigned(cell.x) >= width || unsigned(cell.y) >= height) return 256;
        const unsigned floor = maskAt(mask, cell.x, cell.y);
        const unsigned depth = soil[cell.y * width + cell.x];
        return int(depth > floor ? depth : floor);
    };

    for (auto& p : pool) {
        if (p.phase != Phase::airborne) continue;
        auto& pos = p.position;
        auto& speed = p.velocity;
        const Vector3 next{pos.x + speed.x, pos.y + speed.y, pos.z + speed.z};
        if (next.x < -52428 || next.x > 52019 || next.y < -40140 || next.y > 39731) {
            p.phase = Phase::free;
            continue;
        }

        const int heightAtNextStep = next.z / 256;
        if (surfaceHeight(next) >= heightAtNextStep) {
            // Blocked sideways. Try falling in the original column.
            speed.x = speed.y = 0;
            if (surfaceHeight(pos) >= heightAtNextStep) {
                speed.z = 0;
                p.phase = Phase::settled;
                continue;
            }
        } else {
            pos.x = next.x;
            pos.y = next.y;
        }
        pos.z = next.z;
        p.rotation.x += p.spin.x;
        p.rotation.y += p.spin.y;
        p.rotation.z += p.spin.y; // The third addition also reads the Y increment.
        speed.z = int32_t(double(speed.z) - 102.4);
    }
}

} // namespace spectrobes::excavation
