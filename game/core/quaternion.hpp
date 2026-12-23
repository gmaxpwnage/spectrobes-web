#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>

#include "geometry.hpp"

namespace spectrobes {

// The library of the DS computes a sine from a polynomial for an eighth of a
// turn. Its values have 32 fractional bits.
namespace trigonometry {

constexpr uint64_t one = 1ull << 32;

inline uint64_t product(uint64_t a, uint64_t b) { return a * b >> 32; }

// 02039B3C. `part` is the part of an eighth of a turn. The original has a
// special case for a whole eighth, which no angle reaches.
inline uint64_t sinePolynomial(uint64_t part) {
    const auto square = product(part, part);
    auto sum = one - product(square, 0x2317888);
    sum = one - product(sum, product(square, 0x3C2857C));
    sum = one - product(sum, product(square, 0x7E54B84));
    sum = 0xC90FDAA2 - product(sum, product(square, 0x14ABBCE6));
    return product(sum, part);
}

// 02039A6C
inline uint64_t cosinePolynomial(uint64_t part) {
    const auto square = product(part, part);
    auto sum = one - product(square, 0x2D1E41D);
    sum = one - product(sum, product(square, 0x54387AD));
    sum = one - product(sum, product(square, 0xD28D331));
    return one - product(sum, product(square, 0x4EF4F327));
}

// The sine of an angle that begins the given number of eighths later.
inline int64_t wave(uint32_t radians, int laterEighths) {
    const auto eighths = uint64_t(radians) * 0x145F306DD;  // Times 4 / pi, with 44 fractional bits.
    const int eighth = int(eighths >> 44) + laterEighths;
    const auto rest = eighths >> 12 & (one - 1);
    const auto part = eighth & 1 ? one - rest : rest;
    const auto value = int64_t((eighth + 1) & 2 ? cosinePolynomial(part) : sinePolynomial(part));
    return eighth & 4 ? -value : value;
}

} // namespace trigonometry

// 020399C8 and 02039928. Angle and result have twelve fractional bits. The
// result is rounded down.
inline int sineOfRadians(int radians) {
    const auto value = trigonometry::wave(uint32_t(std::abs(radians)), 0);
    return int((radians < 0 ? -value : value) >> 20);
}
inline int cosineOfRadians(int radians) { return int(trigonometry::wave(uint32_t(std::abs(radians)), 2) >> 20); }

// 02039C28. The caller supplies 129 arctangents in radians (0207347C).
struct RadianTable {
    const int16_t* arctangent;

    int direction(int y, int x) const {
        constexpr int quarter = 0x1922, half = 0x3244;
        if (!y) return x < 0 ? half : 0;
        const int ax = std::abs(x), ay = std::abs(y);
        int angle;
        if (ax == ay) angle = x < 0 ? 0x25B3 : 0xC91;
        else if (ax > ay) angle = x < 0 ? half - step(ay, ax) : step(ay, ax);
        else angle = x < 0 ? quarter + step(ax, ay) : quarter - step(ax, ay);
        return y < 0 ? -angle : angle;
    }

private:
    int step(int minor, int major) const {
        const auto ratio = ((int64_t(minor) << 32) / major + (1 << 19)) >> 20;
        return arctangent[ratio >> 5];
    }
};

// A rotation as a quaternion in 20.12.
struct Quaternion {
    int32_t x = 0, y = 0, z = 0, w = 4096;

    // 02023D10 turns around an axis of length one. The angle is in degrees.
    static Quaternion around(Vector3 axis, int degrees) {
        constexpr double halfTurn = 3.141592653 * 4096;
        const int half = int(double(degrees) * halfTurn / (180 * 4096)) / 2;
        const int sine = sineOfRadians(half);
        return {fixedProduct(axis.x, sine), fixedProduct(axis.y, sine), fixedProduct(axis.z, sine),
                cosineOfRadians(half)};
    }

    // 02023A84 adds another turn, given in the turned axes.
    void turn(const Quaternion& b) {
        const auto a = *this;
        const auto p = fixedProduct;
        w = p(a.w, b.w) - (p(a.x, b.x) + p(a.y, b.y) + p(a.z, b.z));
        x = p(a.y, b.z) - p(a.z, b.y) + p(a.w, b.x) + p(b.w, a.x);
        y = p(a.z, b.x) - p(a.x, b.z) + p(a.w, b.y) + p(b.w, a.y);
        z = p(a.x, b.y) - p(a.y, b.x) + p(a.w, b.z) + p(b.w, a.z);
    }

    // 0202429C
    void normalize() {
        const int squared = fixedProduct(w, w) + fixedProduct(x, x) + fixedProduct(y, y) + fixedProduct(z, z);
        const int length = fixedRoot(squared);
        if (!length) return;
        for (auto* part : {&w, &x, &y, &z}) *part = fixedRatio(*part, length);
    }

    // 02023E04
    std::array<Vector3, 3> matrix() const {
        const auto p = fixedProduct;
        const int xx = p(x, x), yy = p(y, y), zz = p(z, z), ww = p(w, w);
        return {{{ww + xx - yy - zz, 2 * (p(x, y) - p(w, z)), 2 * (p(x, z) + p(w, y))},
                 {2 * (p(x, y) + p(w, z)), ww - xx + yy - zz, 2 * (p(y, z) - p(w, x))},
                 {2 * (p(x, z) - p(w, y)), 2 * (p(y, z) + p(w, x)), ww - xx - yy + zz}}};
    }

    // 02039338 and 020393E0 round to the nearest value.
    static int fixedRoot(int value) {
        if (value <= 0) return 0;
        const auto radicand = uint64_t(value) << 32;
        auto root = uint64_t(std::sqrt(double(radicand)));
        while (root * root > radicand) --root;
        return int((root + 512) >> 10);
    }
    static int fixedRatio(int a, int b) { return int(((int64_t(a) * (1ll << 32)) / b + (1 << 19)) >> 20); }
};

} // namespace spectrobes
