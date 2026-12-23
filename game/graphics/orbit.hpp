#pragma once

#include "../core/angles.hpp"
#include "../core/geometry.hpp"

namespace spectrobes {

// A camera position on a sphere around a focus. Angles use 65,536 steps per
// turn. 02018D98 serves most scenes and 02098314 repeats it for battles.
struct Orbit {
    int16_t pitch = 0, yaw = 0, roll = 0;
    int32_t radius = 4096;

    // The position uses two truncated products. Roll uses rounded products
    // instead, with the final Z sign applied after rounding.
    void place(Vector3 focus, const AngleTables& angles, Vector3& eye, Vector3& up) const {
        auto pair = [&](int16_t angle) { return angles.sinCos + 2 * (uint16_t(angle) >> 4); };
        auto shift = [](int32_t value) { return value / 4096 - (value % 4096 < 0); };
        const auto* x = pair(pitch);
        const auto* y = pair(yaw);
        const auto* z = pair(roll);
        const int horizontal = shift(radius * x[1]);
        eye = {focus.x + shift(horizontal * y[0]), focus.y + shift(radius * x[0]),
               focus.z + shift(horizontal * y[1])};
        up = {shift(z[0] * y[1] + 2048), z[1], -shift(z[0] * y[0] + 2048)};
    }
};

} // namespace spectrobes
