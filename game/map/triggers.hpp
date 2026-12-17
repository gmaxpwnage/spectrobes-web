#pragma once

#include "../geometry.hpp"
#include <algorithm>
#include <vector>

namespace spectrobes::map {

constexpr int eighthTurn = 45 * 182;

// 0209FF08 normalizes unit diagonals to 2896 in 20.12.
constexpr Vector3 direction(uint16_t heading) {
    constexpr int component[] = {0, 2896, 4096, 2896, 0, -2896, -4096, -2896};
    const int i = heading / eighthTurn;
    if (heading % eighthTurn || i >= 8) return {};
    return {component[i], 0, component[(i + 2) % 8]};
}

struct Trigger {
    Vector3 impulse{};
    int event = -1;
    uint32_t flags = 0;
    Vector3 start{}, end{};
    int enableFlag = -1, disableFlag = -1;
    bool enabled = true;

    // 02096560. Include endpoints but reject parallel segments. Each
    // product rounds individually before subtraction.
    bool crosses(Vector3 point, Vector3 step) const {
        auto cross = [](Vector3 a, Vector3 b) {
            return fixedProduct(a.x, b.z) - fixedProduct(a.z, b.x);
        };
        const Vector3 edge{end.x - start.x, 0, end.z - start.z};
        const Vector3 offset{start.x - point.x, 0, start.z - point.z};
        const int determinant = cross(edge, step);
        if (!determinant) return false;
        auto within = [determinant](int value) {
            return value >= std::min(0, determinant) && value <= std::max(0, determinant);
        };
        return within(cross(step, offset)) && within(cross(edge, offset));
    }
};

struct Triggers {
    std::vector<Trigger> entries;

    // 020ACE3C. A disabling condition takes precedence over an enabling one.
    template<class Host>
    void refresh(Host& host) {
        for (auto& t : entries) {
            if (t.enableFlag != -1 && host.flag(uint16_t(t.enableFlag))) t.enabled = true;
            if (t.disableFlag != -1 && host.flag(uint16_t(t.disableFlag))) t.enabled = false;
            if ((t.flags & 8) && host.flag(uint16_t(t.event))) t.enabled = false;
        }
    }

    // 020ACF08 tests a one-unit segment directly ahead. Either axis
    // passing the bounds check is enough to try the intersection.
    Trigger* contact(Vector3 point, uint16_t heading) {
        auto inside = [](int p, int a, int b) {
            return std::min(a, b) <= p && p <= std::max(a, b);
        };
        const auto step = direction(heading);
        for (auto& t : entries) {
            if (!t.enabled) continue;
            if (!inside(point.x, t.start.x, t.end.x) && !inside(point.z, t.start.z, t.end.z)) continue;
            if (t.crosses(point, step)) return &t;
        }
        return nullptr;
    }
};

} // namespace spectrobes::map
