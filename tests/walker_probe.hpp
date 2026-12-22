#pragma once

#include <cassert>
#include <cmath>
#include <vector>

#include "../game/incubator/walker.hpp"

namespace walker_test {

using namespace spectrobes;
using namespace spectrobes::incubator;

// Two Spectrobes wander on their own halves. Then each eats one of two minerals.
inline void testWalker() {
    std::vector<int16_t> arctangent(129), sinCos(8192);
    const double turn = std::acos(-1.0) * 2;
    for (int i = 0; i < 129; ++i) arctangent[i] = int16_t(std::lround(std::atan(i / 128.0) / turn * 65536));
    for (int i = 0; i < 4096; ++i) {
        sinCos[2 * i] = int16_t(std::lround(std::sin(i * turn / 4096) * 4096));
        sinCos[2 * i + 1] = int16_t(std::lround(std::cos(i * turn / 4096) * 4096));
    }
    const AngleTables tables{arctangent.data(), sinCos.data()};
    Random random{1234, 5678};
    std::array<Walker, 2> walkers{Walker::enter(0, 2, {}, 3 << 12), Walker::enter(1, 1, {}, 3 << 12)};
    std::array<Plate, 5> plates{};
    auto run = [&](int frames) {
        for (int i = 0; i < frames; ++i)
            for (auto& walker : walkers) {
                if (i % 40 == 0) walker.animationEnded();
                walker.update(&walkers[1 - walker.side], plates, false, false, random, tables);
            }
    };
    run(3000);
    assert(walkers[0].position.x < 0 && walkers[1].position.x > 0);
    plates[1] = {true, {}, {-(20 << 12), 0, 10 << 12}, 1 << 12};
    plates[4] = {true, {}, {20 << 12, 0, 10 << 12}, 1 << 12};
    run(900);
    assert(plates[1].eater && plates[4].eater);
    walkers[0].express(3, Walker::food);
    run(1);
    assert(walkers[0].motion() == Walker::Motion::eat && walkers[0].feeling == 3);
}

#ifdef REFERENCE_TEST
struct State {
    std::array<Walker, 2> walkers;
    std::array<Plate, 5> plates{};
    Random random;
    std::vector<int16_t> tables;
};
// For each walker: mood, x, z, radius.
extern "C" State* walkersCreate(const int* p, int seed, int mix, const int16_t* arctangent, const int16_t* sinCos) {
    auto* s = new State{{Walker::enter(0, uint8_t(p[0]), {p[1], 0, p[2]}, p[3]),
                         Walker::enter(1, uint8_t(p[4]), {p[5], 0, p[6]}, p[7])},
                        {}, {uint16_t(seed), uint16_t(mix)}, {}};
    s->tables.assign(arctangent, arctangent + 129);
    s->tables.insert(s->tables.end(), sinCos, sinCos + 8192);
    return s;
}
extern "C" void walkersDestroy(State* s) { delete s; }
extern "C" void walkersPlate(State* s, int i, int present, int x, int z, int radius) {
    s->plates[unsigned(i)] = {bool(present), {}, {x, present ? 0 : -1, z}, radius};
}
extern "C" void walkersExpress(State* s, int i, int feeling, int priority) {
    s->walkers[unsigned(i)].express(uint8_t(feeling), Walker::Priority(priority));
}
extern "C" void walkersEnd(State* s, int i) { s->walkers[unsigned(i)].animationEnded(); }
extern "C" void walkersUpdate(State* s, int i, int alone, int canEvolve, int allowed) {
    const AngleTables tables{s->tables.data(), s->tables.data() + 129};
    s->walkers[unsigned(i)].update(alone ? nullptr : &s->walkers[unsigned(1 - i)], s->plates, canEvolve, allowed,
                                   s->random, tables);
}
// Position, goal, heading, feeling and motion of both, the eaters and the random state.
extern "C" void walkersRead(const State* s, int* out) {
    for (const auto& w : s->walkers)
        for (int value : {int(w.position.x), int(w.position.y), int(w.position.z), int(w.goal.x), int(w.goal.y),
                          int(w.goal.z), int(w.heading), int(w.feeling), int(w.motion())})
            *out++ = value;
    for (const auto& plate : s->plates) *out++ = plate.eater ? *plate.eater : -1;
    *out++ = s->random.seed;
    *out = s->random.mix;
}
#endif

} // namespace walker_test
