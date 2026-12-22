#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

#include "../game/alignment_puzzle.hpp"
#include "../game/fossil_slides.hpp"

namespace story_test {

using spectrobes::AlignmentPuzzle;
using spectrobes::FossilSlides;
using spectrobes::RadianTable;
using spectrobes::Quaternion;

struct StoryHost {
    std::vector<int> events;
    bool isPlaying = false, hasLeft = false;
    void sound(int id) { events.push_back(id); }
    void stopSound(int id) { events.push_back(-id); }
    bool playing(int) { return isPlaying; }
    void setFlag(int id) { events.push_back(id); }
    void leave() { hasLeft = true; }
};

inline void testFossilSlides() {
    StoryHost host;
    FossilSlides slides;
    int taps = 0, frames = 0;
    while (!slides.finished()) {
        const bool tap = slides.current() == FossilSlides::State::reading;
        if (tap) assert(slides.arrow() && slides.text() == 0x511 + taps++);
        slides.update(tap, host);
        assert(slides.picture() < 1 || slides.layersShown());
        ++frames;
    }
    assert(taps == 4 && host.events.size() == 4 && host.hasLeft && slides.picture() == 5 && slides.whiteness() == 16);
    // Loading, fading, the waits, the taps and the way out.
    assert(frames == 3 + 16 + (92+72+104+128+128+22) + 4 + 21);
}

inline void testRotation() {
    using spectrobes::cosineOfRadians;
    using spectrobes::sineOfRadians;
    assert(sineOfRadians(0) == 0 && cosineOfRadians(0) == 4096 && sineOfRadians(6434) == 4096 && sineOfRadians(-6434) == -4096 && cosineOfRadians(12868) == -4096);
    auto turned = Quaternion::around({0, 4096, 0}, 90 * 4096);
    turned.turn(Quaternion::around({0, 4096, 0}, 90 * 4096));
    turned.normalize();
    const auto axes = turned.matrix();
    assert(axes[0].x < -4090 && axes[1].y == 4096 && axes[2].z < -4090);
}

inline void testPuzzle() {
    using State = AlignmentPuzzle::State;
    int16_t table[129]{};
    StoryHost host;
    AlignmentPuzzle::Input input{{0, 0}, {0, 0}, false, false, false, false, false, false};
    AlignmentPuzzle puzzle(30, 20, RadianTable{table});
    auto until = [&](State state) {
        for (int i = 0; i < 400 && puzzle.current() != state; ++i) puzzle.update(input, host);
        assert(puzzle.current() == state);
    };
    until(State::turning);
    assert(puzzle.whiteness() == 0);
    // Roll the ball to the side. Six pixels are twelve degrees, four for the machine.
    auto drag = [&](int steps) {
        input.now = {128, 96}, input.pressed = true;
        puzzle.update(input, host);
        assert(puzzle.grip() == AlignmentPuzzle::Grip::ball);
        input.pressed = false;
        for (int i = 0; i < steps; ++i) {
            input.before = input.now, input.now.x += 6;
            puzzle.update(input, host);
        }
        input.released = true;
        puzzle.update(input, host);
        input.released = false;
    };
    drag(15), drag(15);
    assert(puzzle.current() == State::turning && puzzle.machineClip() > 50000 && puzzle.machineClip() < 110000);
    drag(15);
    until(State::open);
    assert(std::count(host.events.begin(), host.events.end(), AlignmentPuzzle::openSound) == 1);
    until(State::resting);
    assert(puzzle.look() == AlignmentPuzzle::Look::solved);
    until(State::ending);
    assert(puzzle.camera().eye.x == -946 && puzzle.camera().target.y == -36);
    until(State::left);
    assert(host.hasLeft && !puzzle.gaveUp() && host.events.back() == AlignmentPuzzle::solvedFlag);

    AlignmentPuzzle other(30, 20, RadianTable{table});
    input.back = true, input.now = {};
    for (int i = 0; i < 200; ++i) other.update(input, host);
    assert(other.current() == State::left && other.gaveUp());
}

inline void testStory() {
    testFossilSlides();
    testRotation();
    testPuzzle();
}

} // namespace story_test

#ifdef REFERENCE_TEST

struct SlidesScene {
    story_test::StoryHost host;
    spectrobes::FossilSlides slides;
};
struct PuzzleScene {
    story_test::StoryHost host;
    spectrobes::AlignmentPuzzle puzzle;
};

extern "C" {

__declspec(dllexport) SlidesScene* slidesCreate() { return new SlidesScene; }
__declspec(dllexport) void slidesDestroy(SlidesScene* self) { delete self; }
__declspec(dllexport) int slidesUpdate(SlidesScene* self, int tapped, int* state) {
    self->host.events.clear();
    self->slides.update(tapped != 0, self->host);
    const auto& slides = self->slides;
    const int values[]{slides.picture(), slides.text(), slides.layersShown(), slides.arrow(), slides.whiteness(), slides.finished()};
    std::copy(std::begin(values), std::end(values), state);
    return int(self->host.events.size());
}

__declspec(dllexport) void fixedWaves(int radians, int64_t* out) {
    const auto size = uint32_t(std::abs(radians));
    out[0] = spectrobes::trigonometry::wave(size, 0) * (radians < 0 ? -1 : 1), out[1] = spectrobes::trigonometry::wave(size, 2);
    out[2] = spectrobes::sineOfRadians(radians), out[3] = spectrobes::cosineOfRadians(radians);
}
__declspec(dllexport) int radianDirection(const int16_t* arctangent, int y, int x) { return spectrobes::RadianTable{arctangent}.direction(y, x); }
__declspec(dllexport) void rotationAround(const int* axis, int degrees, int* out) {
    const auto turn = spectrobes::Quaternion::around({axis[0], axis[1], axis[2]}, degrees);
    out[0] = turn.x, out[1] = turn.y, out[2] = turn.z, out[3] = turn.w;
}

__declspec(dllexport) PuzzleScene* puzzleCreate(int machineFrames, int ballFrames, const int16_t* arctangent) {
    return new PuzzleScene{{}, {machineFrames, ballFrames, {arctangent}}};
}
__declspec(dllexport) void puzzleDestroy(PuzzleScene* self) { delete self; }

// `in`: pen now and before, pressed, released, both invalid, back, select, whether the rolling sound plays.
__declspec(dllexport) int puzzleUpdate(PuzzleScene* self, const int* in, int* events, int* state) {
    self->host.events.clear();
    self->host.isPlaying = in[10] != 0;
    self->puzzle.update({{in[0], in[1]}, {in[2], in[3]}, in[4] != 0, in[5] != 0, in[6] != 0, in[7] != 0, in[8] != 0, in[9] != 0}, self->host);
    std::copy(self->host.events.begin(), self->host.events.end(), events);
    const auto& puzzle = self->puzzle;
    const auto& view = puzzle.camera();
    const int values[]{int(puzzle.current()), int(puzzle.grip()), int(puzzle.look()), puzzle.whiteness(), puzzle.palette(),
                       puzzle.scroll(), puzzle.buttonLit(), puzzle.gaveUp(), puzzle.machineClip(), puzzle.ballClip(),
                       view.eye.x, view.eye.y, view.eye.z, view.target.x, view.target.y, view.target.z};
    state = std::copy(std::begin(values), std::end(values), state);
    for (const auto* turn : {&puzzle.ball(), &puzzle.ring(), &puzzle.machine()})
        for (int part : {turn->x, turn->y, turn->z, turn->w}) *state++ = part;
    for (const auto* turn : {&puzzle.ball(), &puzzle.machine()})
        for (const auto& row : turn->matrix()) *state++ = row.x, *state++ = row.y, *state++ = row.z;
    return int(self->host.events.size());
}

}

#endif
