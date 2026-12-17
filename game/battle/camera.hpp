#pragma once

#include "../angles.hpp"
#include "../geometry.hpp"

namespace spectrobes::battle {

struct Leader {
    Vector3 position{};
    int32_t facing = 0;
    bool alive = true;
};

struct CameraRig {
    int16_t pitch = 7168, yaw = 0, roll = 0;
    int32_t radius = 60 * 4096;
    Vector3 eye{}, focus{}, up{0, 4096, 0};

    // 020984B4. Opposite teams start a half turn apart.
    explicit CameraRig(unsigned local) : yaw(local ? 0 : -32768) {}

    // 0209825C. A defeated leader keeps its final orientation.
    void approachResults(unsigned local, Leader& leader) {
        if (leader.alive) leader.facing = local ? 0 : 32768 * 4096;
        pitch += shift(-pitch, 4);
        yaw += shift((local ? 0 : -32768) - yaw, 4);
        radius += shift(24 * 4096 - radius, 4);
    }

    // 02098314. The orbit uses two truncated products. Roll uses rounded
    // products instead, with the final Z sign applied after rounding.
    void update(const Leader& leader, const AngleTables& angles) {
        auto pair = [&](uint16_t angle) { return angles.sinCos + 2 * (angle >> 4); };
        const auto* x = pair(pitch);
        const auto* y = pair(yaw);
        const auto* z = pair(roll);
        focus = {leader.position.x, 8 * 4096, leader.position.z};
        const int horizontal = shift(radius * x[1], 12);
        eye = {focus.x + shift(horizontal * y[0], 12),
               focus.y + shift(radius * x[0], 12),
               focus.z + shift(horizontal * y[1], 12)};
        up = {shift(z[0] * y[1] + 2048, 12), z[1], -shift(z[0] * y[0] + 2048, 12)};
    }

private:
    static int shift(int value, unsigned bits) {
        const int divisor = 1 << bits;
        return value / divisor - (value % divisor < 0);
    }
};

} // namespace spectrobes::battle
