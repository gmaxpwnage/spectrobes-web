// What the cleaning screen draws in space besides the fossil (ASUE, overlay 5, 0209ABDC to 0209C048): the soil, the
// layers of rock, crumbs, and the effects of the tools. All of it is flat and textured.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "slabs.hpp"

namespace spectrobes::excavation {

struct CleaningEffects {
    // The textures in the order in which they are loaded
    enum Texture : uint8_t { rock, otherRock, soil = 8, rings, haze, sparks, blast, ray, breath, otherBreath, charge, frame, count };
    struct Corner {
        int16_t u, v, x, y, z = 0;  // sixteenths of a texel, and 1.0 is 4096
    };
    struct Shape {
        Texture texture;
        uint32_t attributes;  // of the polygon, as the DS has them: bits 16-20 are the opacity, 24-29 the number
        Vector3 at{0, 0, 65536};
        Vector3 scale{65536, 65536, 65536};
        Angles turn{};
        std::vector<Corner> corners;  // three or four
    };
    using Shapes = std::vector<Shape>;

    // 0209BC3C. The soil on all of the screen; `depth` is its place, and it is dimmer while the player blows.
    static Shape ground(int depth, int opacity) {
        return {soil, 0x210000C1 | uint32_t(opacity) << 16, {0, 0, depth}, {65536, 65536, 65536}, {}, screenOf(3583, 0, 3071)};
    }
    // 0209ABDC. A haze over everything while tool 4 works
    static Shape mist() { return {haze, 0x201000C1, {0, 0, 65536}, {65536, 65536, 65536}, {}, screenOf(3568, 0, 3056)}; }

    // 0209BA30. The breath of the player grows in 16 frames, scrolls up by a texel in 8 and changes its picture every 2.
    static Shape breathing(int size, uint32_t frame) {
        const int scroll = int(frame >> 3 & 31);
        return {frame & 2 ? otherBreath : breath, 0x201000C1, {0, 0, 65536}, {65536, size * 4096, 65536}, {}, screenOf(3568, -16 * scroll, 16 * (191 - scroll))};
    }

    // 0209AD7C. Twenty sparks of tool 4 in four colors, 20 frames each. They grow and fade.
    struct Spark {
        uint16_t age;  // 0 for none
        int32_t x, y;
    };
    // One that is over still sends its place: a shape without corners. The same in pieces().
    static Shapes sparkle(std::array<Spark, 20>& all) {
        constexpr std::array<int, 4> steps{4, 8, 16, 20};  // 020AFB80
        Shapes shapes;
        for (int i = 0; i < 20; ++i) {
            Spark& s = all[unsigned(i)];
            if (!s.age) continue;
            const int step = stage(steps, s.age);
            if (step == 4) {
                s.age = 0;
                shapes.push_back({sparks, 0, {s.x, s.y, 65536}, {}, {}, {}});
                continue;
            }
            const int size = s.age * 4096 / 10 * 16;
            ++s.age;
            shapes.push_back({sparks, 0x210000C1 | uint32_t(28 - s.age) << 16, {s.x, s.y, 65536}, {size, size, 4096}, {}, square(i & 3, step, 32, -410, 384)});
        }
        return shapes;
    }

    static constexpr int workX = -6553;
    // 0209A748. Tool 5 while it turns, in two pictures over each other: `ticks` counts to 31, and the size grows on.
    static Shapes charging(uint32_t ticks, uint32_t angle) {
        const int step = int(ticks >> 3), size = int(angle) / 10 * 16 >> 5;
        const auto picture = square(step % 2, step / 2, 64, -8192, 7936);
        return {{charge, 0x211C00C1, {workX, 0, 98304}, {size, size, 4096}, {}, picture},
                {charge, 0x211C00C1, {workX, 0, 94208}, {size, size, 4096}, {0, 0, uint16_t(ticks << 10)}, picture}};
    }
    // 0209A380. The ten pieces of tool 5 after the blast, as they are before the rules move them
    template <class Pieces>
    static Shapes pieces(const Pieces& all) {
        constexpr std::array<int, 4> steps{4, 8, 16, 20};  // 020AFB80
        Shapes shapes;
        for (int i = 0; i < int(all.size()); ++i) {
            const auto& f = all[unsigned(i)];
            const int age = f.frame >> 2, step = stage(steps, age);
            if (!f.frame) continue;
            if (step == 4) {
                shapes.push_back({sparks, 0, {f.x, f.y, 98304}, {}, {}, {}});
                continue;
            }
            const int size = f.frame * 4096 / 10 * 16;
            shapes.push_back({sparks, 0x210000C1 | uint32_t(28 - age / 2) << 16, {f.x, f.y, 98304}, {size, size, 4096}, {}, square(i & 3, step, 32, -410, 384)});
        }
        return shapes;
    }
    // 0209A1D8. A frame over everything
    static Shape border() { return {frame, 0x3F1800C1, {0, 0, -65536}, {65536, 65536, 65536}, {}, screenOf(3568, 0, 3056)}; }

    // 0209B0F8. The four rings of tool 7, by their size up to 191
    static Shapes waves(const std::array<int32_t, 4>& sizes) {
        constexpr std::array<int, 8> steps{48, 80, 104, 120, 136, 152, 160, 192};  // 020AFBE4
        Shapes shapes;
        for (int size : sizes) {
            if (!size) continue;
            const int step = stage(steps, size), scale = size * 4096 / 10 * 16 >> 5;
            shapes.push_back({rings, 0x211F00C1, {workX, 0, 65536}, {scale, scale, 4096}, {}, square(step % 4, step / 4, 64, -8192, 7936)});
        }
        return shapes;
    }
    // 0209B434. The blast of tool 8 has four pictures; `age` counts by 8 up to 255.
    static Shape explosion(uint16_t& age) {
        constexpr std::array<int, 4> steps{32, 64, 96, 256};  // 020AFB60
        const int step = stage(steps, age);
        age += 8;
        return {blast, 0x211F00C1, {workX, 0, 65536}, {32768, 32768, 4096}, {}, square(step % 2, step / 2, 64, -8192, 7936)};
    }
    // 0209B720. Tool 6 at the pen. It has its full size after 20 frames.
    static Shape beam(uint16_t age, Point at, uint16_t turn) {
        const int size = std::min(4096, int(age * 204.8)) * 16, step = age >> 1 & 3;
        return {ray, 0x211F00C1, {at.x, at.y, 65536}, {size, size, 4096}, {0, 0, turn}, square(step % 2, step / 2, 64, -820, 793)};
    }

    // 0209BE00. The crumbs are small triangles that all have the color of one place in the soil. Their height
    // is not drawn: all are at the same depth.
    static Shapes crumbs(const Debris& pool) {
        constexpr int16_t u = 0xEA0, v = 0xC80;
        Shapes shapes;
        for (unsigned i = 0; i < pool.size(); ++i) {
            const Particle& p = pool[i];
            if (p.phase == Phase::free) continue;
            shapes.push_back({soil, 0x001F00C1 | (i & 31) << 24, {p.position.x, p.position.y, 65536}, {65536, 65536, 65536}, p.rotation, {{u, v, -51, 51}, {u, v, -51, -51}, {u, v, 51, -51}}});
        }
        return shapes;
    }

    // 0209C048. The triangles of the layers of rock. Each turns around its middle, and the layers alternate between
    // two textures. A layer without triangles is left out.
    static Shapes layer(const RockSlabs& rocks, unsigned i) {
        Shapes shapes;
        const Slab& slab = rocks.slabs[i];
        if (!slab.remaining) return shapes;
        for (const Shard& shard : slab.shards) {
            if (shard.state == Shard::State::gone) continue;
            const Vector3 at{shard.position.x + shard.center.x * 16, shard.position.y + shard.center.y * 16, slab.depth + shard.position.z + shard.center.z * 16};
            Shape s{i & 1 ? otherRock : rock, 0x201F00C1, at, {65536, 65536, 65536}, shard.rotation, {}};
            for (unsigned c = 0; c < 3; ++c)
                s.corners.push_back({int16_t(shard.texture[c].x >> 8), int16_t(shard.texture[c].y >> 8), int16_t(shard.corners[c].x - shard.center.x), int16_t(shard.corners[c].y - shard.center.y), int16_t(shard.corners[c].z - shard.center.z)});
            shapes.push_back(s);
        }
        return shapes;
    }
    static Shapes layers(const RockSlabs& rocks) {
        Shapes shapes;
        for (unsigned i = 0; i < rocks.slabs.size(); ++i)
            for (auto& s : layer(rocks, i)) shapes.push_back(std::move(s));
        return shapes;
    }

private:
    template <std::size_t N>
    static int stage(const std::array<int, N>& steps, int age) {
        int i = 0;
        while (i < int(N) && steps[unsigned(i)] <= age) ++i;
        return i;
    }
    static std::vector<Corner> corners(int left, int right, int top, int bottom, int u0, int u1, int v0, int v1) {
        const auto corner = [](int u, int v, int x, int y) { return Corner{int16_t(u), int16_t(v), int16_t(x), int16_t(y)}; };
        return {corner(u0, v0, left, top), corner(u0, v1, left, bottom), corner(u1, v1, right, bottom), corner(u1, v0, right, top)};
    }
    static std::vector<Corner> screenOf(int right, int top, int bottom) { return corners(-3277, 2457, 2483, -2432, 0, right, top, bottom); }
    // A picture of `size` texels in a sheet, shown from `from` to `to`
    static std::vector<Corner> square(int column, int row, int size, int from, int to) {
        const int u = 16 * size * column, v = 16 * size * row, end = 16 * (size - 1);
        return corners(from, to, to, from, u, u + end, v, v + end);
    }
};

} // namespace spectrobes::excavation
