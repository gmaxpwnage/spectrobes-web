#pragma once

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>
#include "../game/map/shade.hpp"

namespace map_shade_test {
using namespace spectrobes::map;

inline void testMapShade() {
    std::vector<int16_t> sinCos(8192);
    sinCos[1] = 4096;
    const spectrobes::AngleTables angles{nullptr, sinCos.data()};
    Shade p;
    std::vector<std::pair<uint32_t, uint32_t>> writes;
    const auto write = [&](uint32_t address, uint32_t value) { writes.emplace_back(address, value); };
    drawShade(p, {}, angles, write);
    assert(writes.empty());
    setShade(p, 1, 2);
    p.from = {100, 0, 0}, p.toward = {100, 0, 40960};
    drawShade(p, {}, angles, write);
    assert(writes.front() == std::make_pair(0x040004A4u, 0x400000C0u) && p.alpha == 1);
    // Two units along +z from the first point.
    assert(writes[15] == std::make_pair(0x04000470u, 100u) && writes[17] == std::make_pair(0x04000470u, 8192u));
    assert(writes.back() == std::make_pair(0x04000448u, 1u) && writes.size() == 42);
}
} // namespace map_shade_test

#ifdef REFERENCE_TEST
// The shade as 10 values: shown, the two points, angle, alpha and target.
extern "C" int mapShadeRun(int* v, const int* camera, const int16_t* sinCos, uint32_t* writes, int capacity) {
    using namespace spectrobes::map;
    Shade p;
    p.shown = v[0], p.from = {v[1], v[2], v[3]}, p.toward = {v[4], v[5], v[6]};
    p.angle = uint16_t(v[7]), p.alpha = uint16_t(v[8]), p.target = uint16_t(v[9]);
    std::array<int32_t, 12> matrix{};
    for (unsigned i = 0; i < 12; ++i) matrix[i] = camera[i];
    int count = 0;
    drawShade(p, matrix, {nullptr, sinCos}, [&](uint32_t address, uint32_t value) {
        if (count < capacity) writes[2 * count] = address, writes[2 * count + 1] = value;
        ++count;
    });
    const int out[10] = {p.shown, p.from.x, p.from.y, p.from.z, p.toward.x, p.toward.y, p.toward.z, p.angle, p.alpha,
                         p.target};
    for (unsigned i = 0; i < 10; ++i) v[i] = out[i];
    return count;
}
#endif
