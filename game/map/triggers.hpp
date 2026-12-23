#pragma once

#include "../core/geometry.hpp"
#include "../core/resources.hpp"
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

// 02096560. Whether the way `s` from p crosses the way `e` from a. Endpoints count, parallel ways do not.
// Each product is rounded by itself, and an exact half goes up, so the order of the two ways matters.
constexpr bool linesCross(Vector3 p, Vector3 s, Vector3 a, Vector3 e) {
    const auto cross = [](Vector3 u, Vector3 v) { return fixedProduct(u.x, v.z) - fixedProduct(u.z, v.x); };
    const Vector3 offset{p.x - a.x, 0, p.z - a.z};
    const int determinant = cross(s, e);
    const auto within = [determinant](int value) {
        return value >= std::min(0, determinant) && value <= std::max(0, determinant);
    };
    return determinant && within(-cross(offset, e)) && within(-cross(offset, s));
}

struct Trigger {
    Vector3 impulse{};
    int event = -1;
    uint32_t flags = 0;
    Vector3 start{}, end{};
    int enableFlag = -1, disableFlag = -1;
    bool enabled = true;

    // 020ACF08 asks whether the line crosses the way from `point`.
    bool crosses(Vector3 point, Vector3 step) const {
        return linesCross(start, {end.x - start.x, 0, end.z - start.z}, point, step);
    }
};

struct Triggers {
    std::vector<Trigger> entries;

    // 020AD128. The trigger block follows the optional encounter and
    // actor blocks in the decompressed room directory.
    template<class Host>
    static std::optional<Triggers> load(Bytes directory, Host& host) {
        const auto header = fieldEntry(directory, 1);
        if (header.size != 56) return {};
        Triggers result;
        const unsigned sections = header.half(42);
        if (!(sections & 32)) return result;
        const unsigned index = 2 + !!(sections & 16) + !!(sections & 2) + (sections & 1);
        const auto block = fieldEntry(directory, index);
        const auto count = block.word(0);
        if (count > 16 || !block.contains(0, 4+52*count)) return {};
        for (unsigned i = 0; i < count; ++i) {
            const auto record = block.slice(4+52*i, 52);
            auto vector = [&](unsigned p) {
                return Vector3{int32_t(record.word(p)), int32_t(record.word(p+4)),
                               int32_t(record.word(p+8))};
            };
            Trigger t;
            t.start = vector(0);
            t.end = vector(12);
            t.impulse = vector(24);
            t.event = int32_t(record.word(36));
            t.flags = record.word(40);
            t.enableFlag = int32_t(record.word(44));
            t.disableFlag = int32_t(record.word(48));
            t.enabled = t.enableFlag == -1;
            result.entries.push_back(t);
        }
        result.refresh(host);
        return result;
    }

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
