#pragma once

#include "../graphics/orbit.hpp"

namespace spectrobes::battle {

struct Leader {
    Vector3 position{};
    int32_t facing = 0;
    bool alive = true;
};

struct CameraRig {
    Orbit orbit{7168, 0, 0, 60 * 4096};
    Vector3 eye{}, focus{}, up{0, 4096, 0};

    // 020984B4. Opposite teams start a half turn apart.
    explicit CameraRig(unsigned local) { orbit.yaw = local ? 0 : -32768; }

    // 0209825C. A defeated leader keeps its final orientation.
    void approachResults(unsigned local, Leader& leader) {
        auto sixteenth = [](int value) { return value / 16 - (value % 16 < 0); };
        if (leader.alive) leader.facing = local ? 0 : 32768 * 4096;
        orbit.pitch += sixteenth(-orbit.pitch);
        orbit.yaw += sixteenth((local ? 0 : -32768) - orbit.yaw);
        orbit.radius += sixteenth(24 * 4096 - orbit.radius);
    }

    // 02098314 follows the leader across the arena, but not its height.
    void update(const Leader& leader, const AngleTables& angles) {
        focus = {leader.position.x, 8 * 4096, leader.position.z};
        orbit.place(focus, angles, eye, up);
    }
};

} // namespace spectrobes::battle
