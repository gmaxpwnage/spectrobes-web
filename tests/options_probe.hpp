#pragma once

#include "../game/title/scene.hpp"
#include <cassert>

namespace options_test {
using namespace spectrobes::title;

inline void testOptions() {
    SceneState state;
    state.begin(Scene::title, 5);
    auto& menu = state.controller.menu;
    auto& options = state.options;
    int saves = 0;
    auto service = [&](Action action, int = 0, int = 0) {
        if (action == Action::saveGain) ++saves;
    };
    auto tick = [&](Input input = {}, int status = 0) {
        state.tick(status, input, [](int, spectrobes::Point) { return false; }, service);
    };
    tick();
    menu.page = menu.requestedPage = 2;
    menu.itemCount = 1;
    menu.prompt.spriteStage = SpriteStage::restore;
    tick();
    assert(menu.options == Options::edit);
    tick({{128,168},0,0,true,false,true});
    assert(options.calibration.phase == Calibration::listen);
    options.calibration.samples.fill(6143);
    for (int i = 0; i < 8; ++i) tick();
    assert(options.calibration.meter.level == 191);
    tick({{},0,16});
    assert(options.slider.gain == 1);
    tick({{},0,1});
    for (int i = 0; i < 46; ++i) tick();
    assert(saves == 1 && state.tasks.current().handler == Task::waitGain);
    assert(options.calibration.phase == Calibration::idle);
    assert(menu.prompt.stage == Menu::Stage::shrink);
    tick({}, 1);
    assert(menu.page == 2 && menu.prompt.stage == Menu::Stage::changePage);
    tick();
    assert(saves == 1 && menu.page == 1 && menu.prompt.stage == Menu::Stage::grow);
}

#ifdef REFERENCE_TEST
extern "C" void optionsTest(int gain, const int* controls, int frames, int* output) {
    Options options;
    Menu menu;
    menu.page = 2;
    menu.itemCount = 1;
    menu.prompt.stage = Menu::Stage::input;
    options.slider.gain = gain;
    auto& mic = options.calibration;
    for (int i = 0; i < frames; ++i) {
        if (i == 1) menu.options = Options::open;
        Input input{{controls[0],controls[1]},0,uint16_t(controls[2]),
                    bool(controls[3]),bool(controls[4]),bool(controls[5])};
        mic.samples.fill(int16_t(controls[6]));
        controls += 7;
        int event = 0;
        auto service = [&](Action action, int = 0, int = 0) {
            switch (action) {
                case Action::setGain: event = 1; break;
                case Action::startMic: event = 2; break;
                case Action::stopMic: event = 3; break;
                case Action::saveGain: event = 4; break;
                case Action::restoreMenu: event = 5; break;
                default: break;
            }
        };
        options.tick(menu, input, service);
        for (int value : {int(menu.options),int(mic.phase),int(options.slider.gain),
                          int(options.savedGain),int(mic.meter.level),int(mic.meter.next),
                          int(options.closing),int(options.flashes),int(options.ticks),
                          int(menu.request),int(menu.prompt.stage),event}) *output++ = value;
    }
}

struct MeterProbe {
    int peaks[8], next, level, x[8], width[8];
};

extern "C" void calibrationTest(MeterProbe* p, const int16_t* samples) {
    Calibration c;
    c.phase = Calibration::listen;
    for (int i = 0; i < 8; ++i) c.meter.peaks[i] = p->peaks[i];
    c.meter.next = p->next;
    std::copy_n(samples, c.samples.size(), c.samples.begin());
    auto service = [](Action, int = 0, int = 0) {};
    c.tick(0, service);
    for (int i = 0; i < 8; ++i) {
        p->peaks[i] = c.meter.peaks[i];
        p->x[i] = c.masks[i].x;
        p->width[i] = c.masks[i].width;
    }
    p->next = c.meter.next;
    p->level = c.meter.level;
}

struct SliderProbe {
    int x, y, left, right, gain, previous, dragging, animating, limit;
    int penX, penY, pressed, touched, released, down, closing;
    int pulses[16][5], events[8];
};

extern "C" void sliderTest(SliderProbe* p) {
    Options options;
    Menu menu;
    menu.options = Options::edit;
    options.calibration.phase = Calibration::idle;
    auto& s = options.slider;
    s.x = p->x;
    s.y = p->y;
    s.leftY = p->left;
    s.rightY = p->right;
    s.gain = p->gain;
    s.previousX = p->previous;
    s.dragging = p->dragging;
    s.animating = p->animating;
    s.limit = p->limit;
    for (int i = 0; i < 16; ++i) {
        auto v = p->pulses[i];
        s.pulses[i] = {uint16_t(v[0]), int8_t(v[1]), int8_t(v[2]), v[3], v[4]};
    }
    auto out = p->events;
    auto service = [&](Action op, int a = 0, int b = 0) {
        if (op == Action::sound) *out++ = b;
        if (op == Action::setGain) *out++ = 10 + a;
    };
    options.tick(menu, {{p->penX,p->penY},0,uint16_t(p->pressed),bool(p->touched),
                        bool(p->released),bool(p->down)}, service);
    p->x = s.x;
    p->y = s.y;
    p->left = s.leftY;
    p->right = s.rightY;
    p->gain = s.gain;
    p->previous = s.previousX;
    p->dragging = s.dragging;
    p->animating = s.animating;
    p->limit = s.limit;
    p->closing = options.closing;
    for (int i = 0; i < 16; ++i) {
        auto& pulse = s.pulses[i];
        auto v = p->pulses[i];
        v[0] = pulse.depth;
        v[1] = pulse.direction;
        v[2] = pulse.remaining;
        v[3] = pulse.leftFrame;
        v[4] = pulse.rightFrame;
    }
}
#endif
} // namespace options_test
