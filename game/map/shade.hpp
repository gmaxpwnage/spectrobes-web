// The field's shade (overlay 1, 0209A70C): a dark grey square, 128 units
// wide, drawn straight into the geometry engine two units in front of the
// camera, turned by the map's angle, its alpha easing one step a frame
// toward the target that field command 19 (`changeShade`) and the other
// callers of 0209A6E4 set.
#pragma once

#include <array>
#include <cstdint>
#include <functional>

#include "../core/angles.hpp"
#include "../core/geometry.hpp"

namespace spectrobes::map {

// The fields of the map (the object at 020D8DF4) that the shade uses.
struct Shade {
    int32_t shown = 0;       // +0x4838, drawn while 1
    Vector3 from{};          // +204, the camera's eye
    Vector3 toward{};        // +216, the point it looks at
    uint16_t angle = 0;      // +0x63A, in degrees
    uint16_t alpha = 0;      // +0x4894
    uint16_t target = 0;     // +0x4892
};

// 0209A6E4: shows or hides the shade and sets the alpha it eases toward.
inline void setShade(Shade& p, int32_t shown, uint16_t target) {
    p.shown = shown;
    p.target = target;
}

// 0209A70C. `camera` is the 4x3 matrix at 0208CFBC; `write` gets each
// register of the geometry engine and its value.
inline void drawShade(Shade& p, const std::array<int32_t, 12>& camera, const AngleTables& angles,
                        const std::function<void(uint32_t, uint32_t)>& write) {
    if (p.shown != 1) return;
    // 020398C0 and 02039638: the way, made a unit long.
    const Vector3 way = normalizedVector({int32_t(uint32_t(p.toward.x) - uint32_t(p.from.x)),
                                          int32_t(uint32_t(p.toward.y) - uint32_t(p.from.y)),
                                          int32_t(uint32_t(p.toward.z) - uint32_t(p.from.z))});
    write(0x040004A4, 0x400000C0u | uint32_t(p.alpha) << 16);
    write(0x04000444, 0);
    write(0x04000400, 0x17);
    for (int32_t value : camera) write(0x04000400, uint32_t(value));
    // 02039484: twice the way, truncated, from the first point.
    const auto along = [](int32_t base, int32_t unit) {
        return uint32_t(base) + uint32_t(uint64_t(int64_t(8192) * unit) >> 12);
    };
    write(0x04000470, along(p.from.x, way.x));
    write(0x04000470, along(p.from.y, way.y));
    write(0x04000470, along(p.from.z, way.z));
    // 0203C280 with the sine of -angle and 65536 less the cosine of angle
    // (182 units a degree). At angle 0 the sine's entry is 4096, one past
    // the table, where the next table (0207347C) starts with 0. The game
    // keeps the angle within a turn.
    const uint32_t turn = uint32_t(p.angle) * 182;
    const int32_t entry = int32_t(65536 - turn) >> 4;
    const int32_t sine = entry == 4096 ? 0 : angles.sinCos[2 * entry];
    const int32_t cosine = 65536 - angles.sinCos[2 * (int32_t(turn) >> 4) + 1];
    for (int32_t value : {cosine, 0, -sine, 0, 4096, 0, sine, 0, cosine}) write(0x04000468, uint32_t(value));
    for (int i = 0; i < 3; ++i) write(0x0400046C, 262144);
    write(0x04000500, 1);
    write(0x04000480, 0x842);
    for (uint32_t value : {61440u, 61440u, 61440u, 4096u, 4096u, 4096u, 4096u, 61440u}) write(0x0400048C, value);
    write(0x04000504, 0);
    write(0x04000448, 1);
    if (p.alpha < p.target) ++p.alpha;
    if (p.alpha > p.target) --p.alpha;
}

} // namespace spectrobes::map
