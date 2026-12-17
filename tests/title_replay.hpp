#pragma once

#include "../game/title/lifecycle.hpp"
#include "../game/title/presentation.hpp"
#include <cassert>
#include <cmath>
#include <vector>

namespace replay_test {
using namespace spectrobes::title;

struct Display {
    spectrobes::Camera view{};
    int copies = 0, writes = 0, layers = 0;
    std::vector<int> messages;

    const auto& camera() const { return view; }
    void beginModels(bool) {}
    void endModels() {}
    void draw(ModelView::Layer, int, const Pose&, int) { ++layers; }
    void capture(CaptureCommand op, unsigned value, const TileGrid&) {
        if (op == CaptureCommand::copyTexture) {
            assert(value == 32768);
            ++copies;
        }
    }
    void service(Action op, int a, int) {
        if (op == Action::beginWrite) ++writes;
        if (op == Action::drawText) messages.push_back(a);
    }
};

inline void replayTitle(bool saved) {
    Lifecycle session;
    DisplayState display;
    Display host;
    Presentation presentation;
    std::array<int16_t, 8192> angles{};
    for (int i = 0; i < 4096; ++i) {
        const double radians = i * std::acos(-1.0) / 2048;
        angles[2*i] = int16_t(std::round(4096 * std::sin(radians)));
        angles[2*i+1] = int16_t(std::round(4096 * std::cos(radians)));
    }
    auto events = [](Event, int = 0, unsigned = 0) -> uint64_t { return 0; };
    session.begin(Scene::title, 0, display, events);
    session.state.hasSave = saved;
    auto& menu = session.state.controller.menu;
    auto& prompt = menu.prompt;
    Route route;
    auto tick = [&](Input input = {}) {
        route = session.update(events, [&](SceneState& state) {
            presentation.tick(state, 1, input, {nullptr, angles.data()}, host);
        });
    };
    auto until = [&](auto condition) {
        for (int frame = 0; !condition() && frame < 500; ++frame) tick();
        assert(condition());
    };
    until([&] { return prompt.stage == Prompt::Stage::wait; });
    tick({{125, 110}, 0, 0, true, false, true});
    until([&] { return prompt.stage == Prompt::Stage::input; });
    assert(host.copies == 1 && presentation.capture.grid.expanded);
    if (saved) {
        // With a save present the carousel opens on slot two.
        tick({{}, 0x20});
        until([&] { return !session.state.controller.input.pending &&
                          !session.state.controller.input.frames && prompt.counter == 0; });
    }
    tick({{}, 0, 1});
    if (saved) {
        until([&] { return menu.dialog == Dialog::read; });
        tick({{}, 0, 1});
        tick({{}, 0, 1});
        assert(menu.dialog == Dialog::select);
        tick({{}, 0, 0x20});
        tick({{}, 0, 1});
        assert((host.messages == std::vector<int>{1, 2, 3, 12, 13}));
    }
    until([&] { return session.finished; });
    assert(host.layers && host.copies == 2 && host.writes == int(saved));
    assert(route.target == Destination::movie);
    session.close(display, events);
}
} // namespace replay_test
