#pragma once

#include <cassert>
#include <array>
#include <vector>

#include "../game/incubator/evolution.hpp"

namespace evolution_test {

using namespace spectrobes::incubator;

// Every event as a kind and three values.
struct EvolutionHost {
    std::vector<std::array<int, 4>> events;
    void sound(int id) { events.push_back({0, id, 0, 0}); }
    void music(int id) { events.push_back({1, id, 0, 0}); }
    void spark(int index, Dot at) { events.push_back({2, index, at.x, at.y}); }
    void dab(Dot at) { events.push_back({3, at.x, at.y, 0}); }
    void change() { events.push_back({4, 0, 0, 0}); }
    void tell() { events.push_back({5, 0, 0, 0}); }
};

inline void testEvolution() {
    using Step = Evolution::Step;
    EvolutionHost host;
    Evolution scene(host);
    Evolution::Input idle, tap;
    tap.confirm = tap.any = true;
    auto wait = [&](int frames) { while (frames--) scene.update(idle, host); };
    Dot last;
    auto hold = [&](Dot at, bool down = true, bool wasDown = true) {
        Evolution::Input input;
        input.down = down, input.wasDown = wasDown, input.pen = at, input.before = last;
        last = at;
        scene.update(input, host);
    };

    wait(32);
    assert(scene.step() == Step::rubbing && !scene.cover() && scene.hintVisible());
    wait(719);
    assert(scene.hintVisible());
    wait(1);
    assert(!scene.hintVisible());

    // A touch alone makes it tremble.
    host.events.clear();
    hold({120, 100}, true, false);
    hold({120, 100}, false);
    assert(scene.tremble() == 1 && host.events == (std::vector<std::array<int, 4>>{{2, 1, 120, 100}}));
    wait(1);
    assert(scene.tremble() == -1);
    wait(8);
    assert(!scene.tremble() && scene.step() == Step::rubbing);

    // Rubbing to and fro, then everything goes its way.
    hold({100, 100}, true, false);
    for (int i = 0; i < 12; ++i) hold({i / 2 % 2 ? 100 : 130, 100});
    assert(scene.step() == Step::pausing && host.events.back()[1] == Evolution::rubbedSound);
    wait(1);
    assert(scene.step() == Step::whitening);
    wait(32);
    assert(scene.step() == Step::revealing && scene.cover() == 31);
    wait(32);
    assert(scene.step() == Step::turning && !scene.angle());
    wait(10);
    assert(scene.angle() == 1820);
    scene.update(tap, host);
    scene.update(tap, host);
    wait(32);
    assert(scene.step() == Step::closed && scene.cover() == 31);

    int pixels = 0;
    glow::dab({100, 100}, [&](Dot) { ++pixels; });
    assert(pixels == 52);
}

} // namespace evolution_test

struct EvolutionScene {
    evolution_test::EvolutionHost host;
    spectrobes::incubator::Evolution scene{host};
};

extern "C" {

__declspec(dllexport) EvolutionScene* evolutionCreate() { return new EvolutionScene; }
__declspec(dllexport) void evolutionDestroy(EvolutionScene* self) { delete self; }

// `input`: down, was down, x, y, x and y before, confirm, any. Returns the
// number of events with four values each.
__declspec(dllexport) int evolutionUpdate(EvolutionScene* self, const int* input, int* events, int* state) {
    self->host.events.clear();
    self->scene.update({input[0] != 0, input[1] != 0, {input[2], input[3]}, {input[4], input[5]}, input[6] != 0, input[7] != 0},
                       self->host);
    for (const auto& event : self->host.events) events = std::copy(event.begin(), event.end(), events);
    const auto& scene = self->scene;
    const int values[]{int(scene.step()), scene.cover(), scene.hintVisible(), scene.tremble(), scene.angle()};
    std::copy(std::begin(values), std::end(values), state);
    return int(self->host.events.size());
}

__declspec(dllexport) int glowDab(int x, int y, int* pixels) {
    int count = 0;
    spectrobes::incubator::glow::dab({x, y}, [&](spectrobes::incubator::Dot at) {
        pixels[2 * count] = at.x;
        pixels[2 * count++ + 1] = at.y;
    });
    return count;
}

}
