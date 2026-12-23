#pragma once

#include "../core/geometry.hpp"

namespace spectrobes {

// Screen coordinates start at the top left. Viewport bounds are inclusive
// and measured from the lower left of the 256 x 192 display.
struct Viewport {
    int left, bottom, right, top;
};

struct ScreenPoint {
    Point pixel;
    bool inside;
};

struct PickRay {
    Vector3 nearPoint, farPoint;
    bool inside;
};

// Matrices are supplied in the game's row-vector order. The inverse is
// the cached inverse of the combined view and projection transform.
struct Camera {
    Viewport viewport;
    int32_t view[4][3];
    int32_t projection[4][4];
    int32_t inverse[4][4];

private:
    static constexpr int one = 4096;

    // Matrix products discard low bits, including for negative values.
    static int floorDivide(int64_t value, int divisor) {
        return int(value / divisor - (value % divisor < 0));
    }

    // The divider produces a signed 32.32 reciprocal. Multiplication
    // rounds the high word after adding half a unit to the low word.
    static int64_t reciprocal(int w) {
        return w ? (int64_t(one) << 32) / w : -1;
    }

    static int scale(int value, int64_t factor) {
        const uint64_t product = uint64_t(value) * uint64_t(factor);
        return int32_t((product + 0x80000000u) >> 32);
    }

    static int normalize(int pixel, int extent) {
        const int64_t ratio = (int64_t(pixel) * (int64_t(1) << 32)) / extent;
        return floorDivide(ratio + (1 << 19), 1 << 20);
    }

    static bool inRange(int u, int v) {
        return u >= 0 && u <= one && v >= 0 && v <= one;
    }

    template<unsigned Columns>
    static int transform(const int32_t (&m)[4][Columns], Vector3 p, unsigned col) {
        const int64_t sum = int64_t(p.x) * m[0][col] + int64_t(p.y) * m[1][col]
                          + int64_t(p.z) * m[2][col];
        return floorDivide(sum, one) + m[3][col];
    }

public:
    // 0202EC4C. Keep off-screen coordinates for callers that clip later.
    ScreenPoint project(Vector3 world) const {
        const Vector3 eye{transform(view, world, 0), transform(view, world, 1),
                          transform(view, world, 2)};
        const auto factor = reciprocal(transform(projection, eye, 3));
        auto normalized = [&](unsigned axis) {
            const int projected = scale(transform(projection, eye, axis), factor);
            return int32_t(uint32_t(projected) + one) / 2;
        };
        const int u = normalized(0), v = normalized(1);
        auto pixel = [](int coordinate, int extent) {
            const auto rounded = uint32_t(coordinate) * unsigned(extent) + one / 2;
            return floorDivide(int32_t(rounded), one);
        };
        const int x = viewport.left + pixel(u, viewport.right - viewport.left);
        const int y = viewport.bottom + pixel(v, viewport.top - viewport.bottom);
        return {{x, 191 - y}, inRange(u, v)};
    }

    // 0202E9B4. A valid viewport has nonzero width and height.
    PickRay unproject(Point pixel) const {
        const int u = normalize(pixel.x - viewport.left, viewport.right - viewport.left);
        const int v = normalize(191 - pixel.y - viewport.bottom, viewport.top - viewport.bottom);
        const Vector3 plane{2 * u - one, 2 * v - one, 0};
        const auto endpoint = [&](int side) {
            auto component = [&](unsigned col) {
                return transform(inverse, plane, col) + side * inverse[2][col];
            };
            const auto factor = reciprocal(component(3));
            return Vector3{scale(component(0), factor), scale(component(1), factor),
                           scale(component(2), factor)};
        };
        return {endpoint(-1), endpoint(1), inRange(u, v)};
    }
};

} // namespace spectrobes
