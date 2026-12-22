#pragma once

#include <cstdint>
#include <cmath>

namespace spectrobes {

// Rounded 20.12 multiplication used by both field and battle movement.
constexpr int fixedProduct(int a, int b) {
    const auto value = int64_t(a) * b + 2048;
    return int(value / 4096 - (value % 4096 < 0));
}

struct Point { int x, y; };
struct Vector3 { int32_t x, y, z; };

inline int roundedComponent(int64_t value) {
    value += 2048;
    return int(value / 4096 - (value % 4096 < 0));
}

inline int64_t vectorDot(Vector3 a, Vector3 b) {
    return int64_t(a.x)*b.x + int64_t(a.y)*b.y + int64_t(a.z)*b.z;
}
inline Vector3 vectorCross(Vector3 a, Vector3 b) {
    return {roundedComponent(int64_t(a.y)*b.z - int64_t(a.z)*b.y),
            roundedComponent(int64_t(a.z)*b.x - int64_t(a.x)*b.z),
            roundedComponent(int64_t(a.x)*b.y - int64_t(a.y)*b.x)};
}

// 02039638 computes the square root and division independently.
inline Vector3 normalizedVector(Vector3 v) {
    const auto squared = vectorDot(v, v);
    if (!squared) return {};
    const auto radicand = uint64_t(squared) * 4;
    auto root = uint64_t(std::sqrt(double(radicand)));
    // A double can round up just below a perfect square. The DS floors.
    if (root > UINT32_MAX || root * root > radicand) --root;
    const auto factor = root * ((1LL << 56) / squared);
    auto component = [factor](int x) {
        const int high = int32_t((uint64_t(x) * factor) >> 32);
        return int((int64_t(high) + 4096) >> 13);
    };
    return {component(v.x), component(v.y), component(v.z)};
}

// 020393FC. The distance between two points. Hardware square root is
// floored before the last shift.
inline int vectorDistance(Vector3 a, Vector3 b) {
    Vector3 d{int32_t(uint32_t(a.x) - uint32_t(b.x)), int32_t(uint32_t(a.y) - uint32_t(b.y)),
              int32_t(uint32_t(a.z) - uint32_t(b.z))};
    const uint64_t square = uint64_t(vectorDot(d, d)) * 4;
    auto root = uint64_t(std::sqrt(double(square)));
    if (root > UINT32_MAX || root * root > square) --root;
    return int((root + 1) / 2);
}

} // namespace spectrobes
