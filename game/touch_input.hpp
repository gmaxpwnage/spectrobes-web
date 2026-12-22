#pragma once

#include <algorithm>
#include <cstdint>

// The touch screen as every scene reads it, updated once a frame (resident code, 02010EA0 to 02011210).
namespace spectrobes::touch_input {

struct Point {
    int32_t x = 0, y = 0;
};

// What the touch screen's driver returns. A coordinate can be missing because it could not be measured well.
struct Sample {
    uint16_t x = 0, y = 0, touched = 0;
    uint16_t missing = 0; // bit 0: x, bit 1: y
};

// 02075100
class TouchInput {
public:
    static constexpr int nowhere = -128;

    int32_t available = 1; // The screen's calibration was read from the console.
    int32_t left = 0, top = 0, right = 255, bottom = 191;
    int32_t held = 0, heldBefore = 0;
    int32_t since = 0;      // frames since the pen went down or up
    int32_t tapFrames = 14; // 02010EA0 with 15
    int32_t tapTime = -1, taps = 0;
    int32_t x = nowhere, y = nowhere, xBefore = nowhere, yBefore = nowhere;

    // 02011080. A missing coordinate keeps its old value.
    void update(const Sample& sample) {
        if (!available) return;
        heldBefore = held, xBefore = x, yBefore = y;
        held = sample.touched == 1;
        if (held && sample.missing <= 3) {
            if (!(sample.missing & 1)) x = sample.x;
            if (!(sample.missing & 2)) y = sample.y;
        }
        // Before the first touch this already moves the point into the corner.
        x = std::min(std::max(x, left), right), y = std::min(std::max(y, top), bottom);
        if (held != heldBefore) {
            since = 0;
            if (held) {
                if (tapTime < 0) tapTime = tapFrames;
                ++taps;
            }
        }
        ++since;
        // The time runs from the first tap; later ones do not extend it.
        if (--tapTime < 0) tapTime = -1, taps = 0;
    }

    bool down() const { return available && held; }                    // 02011058
    bool pressed() const { return available && held && !heldBefore; }  // 0201101C
    bool released() const { return available && !held && heldBefore; } // 02010FE0

    // 02010F74. After the pen went up this is where it was last.
    Point position() const { return available && x >= 0 && y >= 0 ? Point{x, y} : Point{}; }

    // 02010EB4: how far the pen moved in this frame while it touched
    Point movement() const {
        if (!down() || pressed()) return {};
        return {xBefore >= 0 ? x - xBefore : 0, yBefore >= 0 ? y - yBefore : 0};
    }
};

} // namespace spectrobes::touch_input
