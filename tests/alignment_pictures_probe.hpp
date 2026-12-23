// The pictures of the puzzle with the ball and the ring, and of the slides about fossils (overlay 0).
#pragma once

#include <algorithm>
#include <cassert>

#include "../game/story/alignment_pictures.hpp"
#include "../game/story/fossil_slides.hpp"

namespace alignment_pictures_test {
using spectrobes::AlignmentPictures;

inline void testAlignmentPictures() {
    using P = AlignmentPictures;
    assert(P::sprites(P::Look::closed).size() == 19 && P::sprites(P::Look::open).size() == 20 && !P::opening[0].visible());
    assert(P::captured()[5][0] == 0xC40 && P::captured()[5][2] == 0xF108);
    int a = 0, b = 0, drawn = 0;
    P::Turns<int> turns;
    turns.add(&a, true), turns.add(&b, false);
    turns.frame(3, [&](int& model, bool now) { if (now) assert(&model == &a), ++drawn; });
    turns.remove(&a);
    turns.frame(3, [&](int&, bool now) { drawn += now; });
    assert(drawn == 1);
    P::Wave wave;
    std::array<uint8_t, P::Wave::steps> curve{};
    curve.fill(1);
    for (int i = 0; i < 4; ++i) wave.update(curve);
    assert(wave.last == 1 && wave.shift[191] == 1 && wave.shift[190] == 0);
}
} // namespace alignment_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
int puzzleSprites(int look, int* out) {
    using P = spectrobes::AlignmentPictures;
    const auto all = P::sprites(P::Look(look));
    for (const auto& s : all) *out++ = s.other, *out++ = int(s.look), *out++ = s.x, *out++ = s.y;
    return int(all.size());
}
void puzzleModels(int* out) {
    using P = spectrobes::AlignmentPictures;
    const auto put = [&](const P::Model& m) {
        *out++ = m.model, *out++ = m.texture;
        for (int clip : m.clips) *out++ = clip;
    };
    for (const auto* set : {&P::machine, &P::base, &P::opening}) for (const auto& m : *set) put(m);
    put(P::ring), put(P::ball);
    for (const auto& f : P::files) *out++ = f.number, *out++ = f.slot, *out++ = f.texts;
}
void puzzleCaptured(uint16_t* out) {
    for (const auto& s : spectrobes::AlignmentPictures::captured()) for (uint16_t v : s) *out++ = v;
}
void puzzleOrbit(const int* in, const int16_t* sinCos, int* out) {
    const spectrobes::AlignmentPictures::Orbit orbit{{in[0], in[1], in[2]}, in[3], uint16_t(in[4]), uint16_t(in[5]), uint16_t(in[6])};
    const auto v = orbit.view(sinCos);
    for (int x : {v.eye.x, v.eye.y, v.eye.z, v.up.x, v.up.y, v.up.z}) *out++ = x;
}
void puzzleWave(uint8_t* lines, uint8_t* state, const uint8_t* curve) {
    spectrobes::AlignmentPictures::Wave w;
    std::copy_n(lines, 192, w.shift.begin());
    w.last = state[0], w.step = state[1], w.waited = state[2];
    std::array<uint8_t, 54> steps;
    std::copy_n(curve, 54, steps.begin());
    w.update(steps);
    std::copy(w.shift.begin(), w.shift.end(), lines);
    state[0] = w.last, state[1] = w.step, state[2] = w.waited;
}
// Each step adds (kind 1, 2 for the odd frames) or removes (0) one of 32 models or, as 3, draws a frame of that number.
void puzzleTurns(int steps, const int* in, int* out) {
    spectrobes::AlignmentPictures::Turns<int> turns;
    static int models[32];
    for (int i = 0; i < steps; ++i, in += 2) {
        if (in[0] == 0) turns.remove(&models[in[1]]);
        if (in[0] == 1 || in[0] == 2) turns.add(&models[in[1]], in[0] == 2);
        if (in[0] == 3) turns.frame(unsigned(in[1]), [&](int& m, bool now) { out[&m - models] = now; });
    }
}
int slideLook(int slide) { return int(spectrobes::FossilSlides::looks[unsigned(slide)]); }
int slideTextX(int width) { return spectrobes::FossilSlides::textX(width); }
}
#endif
