#pragma once

#include "../core/angles.hpp"
#include "../graphics/camera_builder.hpp"
#include "transition.hpp"
#include <algorithm>

namespace spectrobes::map {

// 0209A900. The view tracks a focus point independently of the eye.
// A scripted pan can hold its final target even after its timer expires.
struct CameraRig {
    bool pan = false, alternate = false;
    Vector3 destination{};
    uint16_t remaining = 0, pitchDegrees = 0;
    int distance = 0;
    uint32_t approachTicks = 0;

    void update(Field& field, const AngleTables& angles) {
        auto& focus = field.focus;
        if (pan) {
            if (remaining) {
                focus.x += (destination.x - focus.x) / remaining;
                focus.y += (destination.y - focus.y) / remaining;
                focus.z += (destination.z - depthOffset(4) - focus.z) / remaining;
                --remaining;
            }
        } else {
            const auto target = alternate ? field.shopFocus : field.position;
            const int divisor = alternate ? 8 : 16;
            // The follow path uses an arithmetic shift. A timed pan above
            // uses signed division, which rounds negative values toward zero.
            auto follow = [divisor](int current, int goal) {
                const int delta = goal - current;
                return current + delta / divisor - (delta % divisor < 0);
            };
            focus.x = follow(focus.x, target.x);
            focus.y = follow(focus.y, target.y);
            focus.z = follow(focus.z, target.z - depthOffset(alternate ? 8 : 4));
        }

        if (field.request == Exit::battle) {
            // 0209DF10 halves the low 16 bits, with a minimum of one.
            const int divisor = std::max(1, int(uint16_t(approachTicks)) / 2);
            distance += (4 - distance) / divisor;
            --approachTicks;
        }
        const auto* pair = angles.sinCos + 2 * (uint16_t(pitchDegrees * 182) >> 4);
        field.eye = {focus.x, focus.y + (distance + 4) * pair[0],
                     focus.z + (distance + 4) * pair[1]};
    }

    // 02096CA4. The overlay shifts the view vertically without moving the eye.
    bool build(const Field& field, bool overlay, Vector3 up, int farZ, Camera& camera) const {
        CameraBuilder builder;
        builder.frustum(overlay ? 1638 : 0, overlay ? 409 : -1228, -819, 819, 3276, farZ);
        builder.lookAt(field.eye, up, field.focus);
        return builder.build({0, 0, 255, 191}, camera);
    }

private:
    int depthOffset(int extra) const { return ((distance + extra) / 4) * 4096; }
};

} // namespace spectrobes::map
