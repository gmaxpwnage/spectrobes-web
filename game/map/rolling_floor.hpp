#pragma once

#include <algorithm>
#include <array>
#include <vector>

#include "../core/geometry.hpp"
#include "../core/resources.hpp"

namespace spectrobes::map {

// Most rooms are cut into strips along the z axis, which hang on a chain of
// joints. The strips far ahead of the player tilt away, so that the world
// seems to roll over a horizon (ASUE, ARM9 overlay 1).
struct RollingFloor {
    static constexpr unsigned maximumStrips = 32;

    // A joint after the model has been posed: three rows and a translation.
    using Matrix = std::array<int32_t, 12>;

    int16_t length = 0;       // of a strip, in whole units
    uint16_t tilt = 0;        // between neighbors, 65536 for a full turn
    uint16_t firstJoint = 0;
    uint16_t strips = 0;
    std::array<uint16_t, maximumStrips> angles{}; // of each joint about the x axis

    static RollingFloor decode(Bytes header) {
        RollingFloor floor;
        floor.length = int16_t(header.half(20));
        floor.tilt = header.half(36);
        floor.firstJoint = header.half(48);
        floor.strips = uint16_t(std::min<unsigned>(header.half(50), maximumStrips));
        return floor;
    }

    // 0209B738. Rooms extend toward negative z.
    int32_t edge(int strip) const { return -int32_t(uint32_t(strip * length) << 12); }

    // 0209B6B4. The strip after the one at z, or -1 outside the room.
    int stripAfter(int32_t z) const {
        for (int i = 0; i + 1 < strips; ++i)
            if (z <= edge(i) && z > edge(i + 1)) return i + 1;
        return -1;
    }

    // 0209B5AC. The strip of the player and the next one lie flat. The one
    // after that rises while the player crosses a strip, and all others hang
    // down by the full tilt.
    void update(int32_t playerZ) {
        const int next = stripAfter(playerZ);
        if (next < 0 || !tilt) return;
        const int step = (length << 12) / tilt;
        const int rising = step ? std::min(0, (edge(next) - playerZ) / step) : 0;
        for (int i = 0; i < strips; ++i)
            angles[i] = i <= next ? 0 : uint16_t(i == next + 1 ? rising : -int(tilt));
    }

    // 020AB770. Where something that stands on the flat map has to be drawn.
    struct Offset {
        int32_t y = 0, z = 0;
        uint16_t angle = 0; // The sum of all tilts up to here.
    };
    // `joints` holds the matrices of the strips, beginning with the first joint.
    Offset offset(int32_t z, const std::vector<Matrix>& joints) const {
        int strip = 0;
        while (strip + 1 < strips && !(edge(strip) > z && edge(strip + 1) <= z)) ++strip;
        Offset result;
        if (!strip) return result;
        if (std::size_t(strip) + 1 < joints.size()) {
            const auto& joint = joints[strip + 1];
            const int inside = z - edge(strip);
            result.y = fixedProduct(joint[7], inside) + joint[10];
            result.z = fixedProduct(joint[8], inside) + joint[11] - z;
        }
        for (int i = 0; i <= strip && i < int(maximumStrips); ++i) result.angle = uint16_t(result.angle + angles[i]);
        return result;
    }
};

} // namespace spectrobes::map
