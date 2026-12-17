#pragma once

#include "../game/title/capture.hpp"
#include "../game/title/scene.hpp"
#include <cassert>

namespace grid_test {
using namespace spectrobes::title;

inline void testCapture() {
    SceneState state;
    state.begin(Scene::title, 0);
    state.tasks.pop();
    state.push(Task::title);
    auto& menu = state.controller.menu;
    menu.display = 1;
    menu.prompt.spriteStage = SpriteStage::steady;
    menu.prompt.stage = Prompt::Stage::reveal;
    Capture capture;
    Input input;
    int copies = 0;
    auto render = [&](CaptureCommand op, unsigned value) {
        if (op == CaptureCommand::copyTexture) {
            assert(value == 32768);
            ++copies;
        }
    };
    auto service = [&](Action action, int a = 0, int b = 0) {
        capture.handle(state.controller, input, action, a, b, render);
    };
    auto tick = [&] { state.tick(0, input, [](int, spectrobes::Point) { return false; }, service); };
    for (int i = 0; i < 3; ++i) tick();
    assert(capture.ready && capture.captured);
    for (int i = 0; i < 300 && menu.prompt.stage != Prompt::Stage::wait; ++i) tick();
    assert(menu.prompt.stage == Prompt::Stage::wait);
    input.touched = true;
    tick();
    input.touched = false;
    assert(copies == 1 && capture.active);
    for (int i = 0; i < 400 && menu.prompt.stage == Prompt::Stage::wait; ++i) tick();
    assert(menu.prompt.stage == Prompt::Stage::grow && capture.grid.expanded);
    menu.prompt.stage = Prompt::Stage::startExit;
    menu.prompt.counter = 2;
    for (int i = 0; i < 100 && !state.exitRequested; ++i) tick();
    assert(state.exitRequested && state.exitSelection == 2 && copies == 2);
    assert(state.tasks.current().handler == Task::fadeOut);
}
} // namespace grid_test

#ifdef REFERENCE_TEST
namespace grid_test {
using spectrobes::title::TileGrid;
inline TileGrid grid;
inline Capture capture;
inline Controller controller;

extern "C" void captureStep(int command, int a, int b, int x, int y, int* out) {
    constexpr Action actions[] = {Action::updateEffect, Action::setMode, Action::blockEffectInput,
        Action::setEffect, Action::startEffect, Action::finishEffect, Action::clearDisplay, Action::pressSlot};
    if (command == -1) {
        capture = {};
        controller = {};
        return;
    }
    Input input;
    input.pen = {x, y};
    input.down = x >= 0;
    int events = 0;
    auto render = [&](CaptureCommand op, unsigned arg) {
        events = events * 10 + int(op) + 1;
        if (op == CaptureCommand::capture) assert(arg == 0x80330808u);
        if (op == CaptureCommand::copyTexture) assert(arg == 32768);
    };
    capture.handle(controller, input, actions[command], a, b, render);
    const auto& g = capture.grid;
    const int state[] = {capture.active, capture.ready, capture.queued, g.done, g.expanded,
        capture.forced, capture.preserveDisplay, capture.continuous, capture.blocked,
        capture.needsSwap, capture.captured, g.selected, g.waiting, g.pending,
        controller.effect.complete, events};
    for (int value : state) *out++ = value;
}

extern "C" void startGrid(int mode, int index) {
    grid = {};
    grid.mode = TileGrid::Mode(mode);
    grid.start(index % grid.columns, index / grid.columns);
}

extern "C" void stepGrid(int hit, int* out) {
    grid.tick(hit);
    for (int value : {grid.radius, grid.furthest, int(grid.done), int(grid.expanded),
                      int(grid.pending), int(grid.waiting), grid.selected}) *out++ = value;
    for (auto& t : grid.tiles) {
        for (int value : {int(t.pitch), int(t.yaw), int(t.step), t.turns, t.distance})
            *out++ = value;
        for (auto& vector : {t.scale, t.position, t.velocity, t.target})
            for (int value : vector) *out++ = value;
        *out++ = t.spinning;
        *out++ = t.settled;
        *out++ = t.started;
    }
}

} // namespace grid_test
#endif
