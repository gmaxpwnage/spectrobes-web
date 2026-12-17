#pragma once

#include "camera.hpp"
#include <algorithm>
#include <array>
#include <cmath>

namespace spectrobes {

// ARM9 camera math uses 12 fractional bits for coordinates and 32 for
// intermediate reciprocals. Keep the game's rounding points explicit.
class CameraBuilder {
    static constexpr int one = 4096;
    using Row = std::array<int32_t, 4>;
    using Matrix = std::array<Row, 4>;
    Matrix view{}, projection{}, inverseView{}, inverseProjection{};
    bool viewDirty = true, projectionDirty = true;
    Camera camera{};

    static int truncateFixed(int64_t value) {
        return int(value / one - (value % one < 0));
    }
    static int roundFixed(int64_t value) { return truncateFixed(value + one / 2); }
    static int64_t ratio(int a, int b) { return (int64_t(a) * (1LL << 32)) / b; }
    static int multiply(int value, int64_t factor) {
        return int32_t((uint64_t(value) * uint64_t(factor) + 0x80000000u) >> 32);
    }
    static int64_t dot(Vector3 a, Vector3 b) {
        return int64_t(a.x)*b.x + int64_t(a.y)*b.y + int64_t(a.z)*b.z;
    }
    static Vector3 cross(Vector3 a, Vector3 b) {
        return {roundFixed(int64_t(a.y)*b.z - int64_t(a.z)*b.y),
                roundFixed(int64_t(a.z)*b.x - int64_t(a.x)*b.z),
                roundFixed(int64_t(a.x)*b.y - int64_t(a.y)*b.x)};
    }

    // 02039638 computes the square root and division independently.
    static Vector3 normalize(Vector3 v) {
        const auto squared = dot(v, v);
        if (!squared) return {};
        const auto radicand = uint64_t(squared) * 4;
        auto root = uint64_t(std::sqrt(double(radicand)));
        // A double can round up just below a perfect square. The DS floors.
        if (root > UINT32_MAX || root * root > radicand) --root;
        const auto factor = root * ((1LL << 56) / squared);
        auto component = [factor](int x) {
            const int high = int32_t((uint64_t(x) * factor) >> 32);
            return int((int64_t(high) + one) >> 13);
        };
        return {component(v.x), component(v.y), component(v.z)};
    }

    // 0203886C. Expand along the first row. Only those three minors
    // round to nearest. The remaining minors discard their low bits.
    bool invertView() {
        auto minor = [&](int row, int col) {
            const auto& a = view[row == 0 ? 1 : 0];
            const auto& b = view[row == 2 ? 1 : 2];
            const int i = col == 0 ? 1 : 0, j = col == 2 ? 1 : 2;
            const auto value = int64_t(a[i])*b[j] - int64_t(a[j])*b[i];
            return row == 0 ? roundFixed(value) : truncateFixed(value);
        };
        const int det = roundFixed(int64_t(view[0][0])*minor(0,0)
                                 - int64_t(view[0][1])*minor(0,1)
                                 + int64_t(view[0][2])*minor(0,2));
        if (!det) return false;
        const int reciprocal = multiply(one, ratio(one, det));
        for (int col = 0; col < 3; ++col) {
            int64_t translation = 0;
            for (int row = 0; row < 3; ++row) {
                const int value = truncateFixed(int64_t(minor(col, row)) * reciprocal);
                inverseView[row][col] = (row + col) % 2 ? -value : value;
                translation += int64_t(view[3][row]) * inverseView[row][col];
            }
            inverseView[3][col] = -truncateFixed(translation);
        }
        inverseView[3][3] = one;
        return true;
    }

    // 0202B59C. Gauss-Jordan elimination with partial pivoting.
    bool invertProjection() {
        Matrix work = projection;
        inverseProjection = {};
        for (int i = 0; i < 4; ++i) inverseProjection[i][i] = one;
        for (int i = 0; i < 4; ++i) {
            int pivot = i;
            for (int r = i + 1; r < 4; ++r)
                if (std::abs(int64_t(work[r][i])) > std::abs(int64_t(work[pivot][i]))) pivot = r;
            if (!work[pivot][i]) return false;
            std::swap(work[pivot], work[i]);
            std::swap(inverseProjection[pivot], inverseProjection[i]);
            const auto reciprocal = ratio(one, work[i][i]);
            for (auto* matrix : {&work, &inverseProjection})
                for (auto& value : (*matrix)[i]) value = multiply(value, reciprocal);
            for (int r = 0; r < 4; ++r) {
                if (r == i) continue;
                const int factor = work[r][i];
                for (auto* matrix : {&work, &inverseProjection})
                    for (int c = 0; c < 4; ++c)
                        (*matrix)[r][c] -= truncateFixed(int64_t(factor) * (*matrix)[i][c]);
            }
        }
        return true;
    }

public:
    // 0203C2F8. Columns are right, up, and the direction back to the eye.
    void lookAt(Vector3 eye, Vector3 up, Vector3 target) {
        const auto back = normalize({eye.x-target.x, eye.y-target.y, eye.z-target.z});
        const auto right = normalize(cross(up, back));
        const Vector3 axes[] = {right, cross(back, right), back};
        for (int i = 0; i < 3; ++i) {
            const auto axis = axes[i];
            view[0][i] = axis.x;
            view[1][i] = axis.y;
            view[2][i] = axis.z;
            view[3][i] = -roundFixed(dot(eye, axis));
        }
        viewDirty = true;
    }

    // 0203C490. Extents and clipping planes must be distinct.
    void orthographic(int top, int bottom, int left, int right, int nearZ, int farZ,
                      int scale = one) {
        projection = {};
        projectionDirty = true;
        if (top == bottom || left == right || nearZ == farZ) return;
        const auto x = ratio(one, right - left) * scale / one;
        const auto y = ratio(one, top - bottom) * scale / one;
        const auto z = ratio(one, nearZ - farZ) * scale / one;
        projection[0][0] = multiply(2 * one, x);
        projection[1][1] = multiply(2 * one, y);
        projection[2][2] = multiply(2 * one, z);
        projection[3] = {multiply(-right-left, x), multiply(-top-bottom, y),
                         multiply(nearZ+farZ, z), scale};
    }

    // 0203C97C. An off-center perspective frustum, used by the map.
    void frustum(int top, int bottom, int left, int right, int nearZ, int farZ) {
        projection = {};
        projectionDirty = true;
        if (top == bottom || left == right || nearZ == farZ) return;
        const auto x = ratio(one, right - left);
        const auto y = ratio(one, top - bottom);
        const auto z = ratio(one, nearZ - farZ);
        projection[0][0] = multiply(2 * nearZ, x);
        projection[1][1] = multiply(2 * nearZ, y);
        projection[2] = {multiply(right + left, x), multiply(top + bottom, y),
                         multiply(nearZ + farZ, z), -one};
        projection[3][2] = multiply(roundFixed(2LL * nearZ * farZ), z);
    }

    // 0203C78C takes the sine and cosine of half the vertical field of view.
    void perspective(int sine, int cosine, int aspect, int nearZ, int farZ, int scale = one) {
        projection = {};
        projectionDirty = true;
        if (!sine || !aspect || nearZ == farZ) return;
        const int cotangent = int(int64_t(multiply(one, ratio(cosine, sine))) * scale / one);
        const auto z = ratio(one, nearZ - farZ) * scale / one;
        projection[0][0] = multiply(one, ratio(cotangent, aspect));
        projection[1][1] = cotangent;
        projection[2][2] = multiply(nearZ + farZ, z);
        projection[2][3] = -scale;
        projection[3][2] = multiply(roundFixed(2LL * nearZ * farZ), z);
    }

    // 0202B3F4. A singular transform cannot produce a valid picking ray.
    bool build(Viewport viewport, Camera& result) {
        if (viewport.left >= viewport.right || viewport.bottom >= viewport.top) return false;
        if (viewDirty && !invertView()) return false;
        if (projectionDirty && !invertProjection()) return false;
        if (viewDirty || projectionDirty) {
            for (int r = 0; r < 4; ++r) {
                for (int c = 0; c < 4; ++c) {
                    if (c < 3) camera.view[r][c] = view[r][c];
                    camera.projection[r][c] = projection[r][c];
                    int64_t sum = 0;
                    for (int k = 0; k < 4; ++k)
                        sum += int64_t(inverseProjection[r][k]) * inverseView[k][c];
                    camera.inverse[r][c] = truncateFixed(sum);
                }
            }
            viewDirty = projectionDirty = false;
        }
        camera.viewport = viewport;
        result = camera;
        return true;
    }
};

} // namespace spectrobes
