#pragma once

#include "../core/geometry.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace spectrobes::battle {

// Cartridge tables at 02075D80 and 02075F84. Battle movement uses 1024
// directions, independent of the camera's finer sine/cosine table.
struct MovementTables {
    const uint8_t* arctangent;
    const int32_t* sine;

    // 0201D3E4. Discard fractions before taking magnitudes. Even the
    // zero vector takes the diagonal branch, separating coincident units.
    int direction(int dx, int dz) const {
        auto magnitude = [](int value) {
            return std::abs(value / 4096 - (value % 4096 < 0));
        };
        const int x = magnitude(dx), z = magnitude(dz);
        int angle = 128;
        if (x != z) {
            const int ratio = std::min(x, z) * 512 / std::max(x, z);
            angle = arctangent[ratio];
            if (x > z) angle = 256 - angle;
        }
        if (dz & (1 << 27)) angle = 512 - angle;
        if (dx & (1 << 27)) angle = 1024 - angle;
        return angle & 1023;
    }

    int sin(int angle) const { return sine[angle & 1023] >> 16; }
};

struct Body {
    bool present = false, hidden = false;
    uint16_t flags = 0;
    int radius = 0;
    Point center{}, push{};

    bool solid() const { return present && !hidden && radius && (flags & 16); }
    bool fixed() const { return flags & 2; }
};

// 02039338, 0203926C. Floor the hardware root before rounding to 20.12.
inline int distance(int squared) {
    if (squared <= 0) return 0;
    const auto operand = uint64_t(squared) << 32;
    auto root = uint64_t(std::sqrt(double(operand)));
    if (root * root > operand) --root;
    return int((root + 512) >> 10);
}

// 0209EC40. Accumulate corrections against the original centers. Moving
// a center inside this loop changes the outcome for groups of three.
template<class T>
inline void separate(std::vector<T>& bodies, const MovementTables& tables) {
    auto push = [&](Body& body, int angle, int amount) {
        body.push.x += fixedProduct(tables.sin(angle), amount);
        body.push.y += fixedProduct(tables.sin(angle + 256), amount);
    };
    for (size_t i = 0; i < bodies.size(); ++i) {
        auto& a = bodies[i];
        if (!a.solid()) continue;
        for (size_t j = i + 1; j < bodies.size(); ++j) {
            auto& b = bodies[j];
            if (!b.solid() || (a.fixed() && b.fixed())) continue;
            const int dx = b.center.x - a.center.x, dz = b.center.y - a.center.y;
            const int radii = a.radius + b.radius;
            const int squared = fixedProduct(dx, dx) + fixedProduct(dz, dz);
            if (squared >= fixedProduct(radii, radii)) continue;

            const int angle = tables.direction(dx, dz);
            int amount = radii - distance(squared);
            if (!a.fixed() && !b.fixed()) amount = (amount + 8) / 2;
            if (!a.fixed()) push(a, angle + 512, amount);
            if (!b.fixed()) push(b, angle, amount);
        }
    }
}

} // namespace spectrobes::battle
