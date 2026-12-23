// What the cleaning screen draws in space besides the fossil (overlay 5).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/excavation/cleaning_effects.hpp"

namespace cleaning_effects_test {
using spectrobes::excavation::CleaningEffects;

inline void testCleaningEffects() {
    using E = CleaningEffects;
    std::array<E::Spark, 20> sparks{};
    sparks[1] = {19, 5, 6};
    sparks[2] = {20, 5, 6};
    const auto shapes = E::sparkle(sparks);
    assert(shapes.size() == 2 && shapes[1].corners.empty() && sparks[1].age == 20 && sparks[2].age == 0 && shapes[0].corners[0].u == 512);
    uint16_t age = 1;
    assert(E::explosion(age).texture == E::blast && age == 9);
    assert(E::beam(40, {}, 0).scale.x == 65536 && E::breathing(16, 8).corners[0].v == -16);
    assert(E::layers({}).empty() && E::crumbs({}).empty());
}
} // namespace cleaning_effects_test

#ifdef REFERENCE_TEST
extern "C" {
int cleaningShapes(int kind, void* state, int a, int b, int c, int d, int* out) {
    using namespace spectrobes::excavation;
    using E = CleaningEffects;
    E::Shapes shapes;
    if (kind == 0) shapes = {E::ground(a, b)};
    if (kind == 1) shapes = {E::mist()};
    if (kind == 2) shapes = {E::breathing(a, uint32_t(b))};
    if (kind == 3) {
        std::array<E::Spark, 20> sparks;
        auto* v = static_cast<int*>(state);
        for (auto& s : sparks) s = {uint16_t(v[0]), v[1], v[2]}, v += 3;
        for (auto& s : E::sparkle(sparks))
            if (!s.corners.empty()) shapes.push_back(s);
        for (auto& s : sparks) v -= 3, v[0] = 0, (void)s;
        for (auto& s : sparks) v[0] = s.age, v += 3;
    }
    if (kind == 4) shapes = E::waves({a, b, c, d});
    if (kind == 5) {
        uint16_t age = uint16_t(a);
        shapes = {E::explosion(age)};
        *static_cast<int*>(state) = age;
    }
    if (kind == 6) shapes = {E::beam(uint16_t(a), {b, c}, uint16_t(d))};
    if (kind == 7) {
        Debris pool;
        static_assert(sizeof(pool) == 256 * 40);
        std::memcpy(&pool, state, sizeof(pool));
        shapes = E::crumbs(pool);
    }
    if (kind == 8) {  // 8 layers: remaining, depth; 40 triangles of 3 corners, middle, 3 places in the texture, position, turn, state
        static RockSlabs rocks;
        const int* v = static_cast<int*>(state);
        for (auto& slab : rocks.slabs) {
            slab.remaining = uint16_t(v[0]), slab.depth = v[1], v += 2;
            for (auto& s : slab.shards) {
                for (auto& p : s.corners) p = {v[0], v[1], v[2]}, v += 3;
                s.center = {v[0], v[1], v[2]}, v += 3;
                for (auto& p : s.texture) p = {v[0], v[1]}, v += 2;
                s.position = {v[0], v[1], v[2]}, v += 3;
                s.rotation = {uint16_t(v[0]), uint16_t(v[1]), uint16_t(v[2])}, v += 3;
                s.state = Shard::State(*v++);
            }
        }
        shapes = E::layers(rocks);
    }
    for (const auto& s : shapes) {
        for (int v : {int(s.texture), int(s.attributes), s.at.x, s.at.y, s.at.z, s.scale.x, s.scale.y, s.scale.z, int(s.turn.x) >> 4, int(s.turn.y) >> 4,
                      int(s.turn.z) >> 4, int(s.corners.size())}) *out++ = v;
        for (const auto& p : s.corners) for (int v : {int(p.u), int(p.v), int(p.x), int(p.y), int(p.z)}) *out++ = v;
    }
    return int(shapes.size());
}
}
#endif
