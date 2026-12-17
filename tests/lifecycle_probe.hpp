#pragma once

#include "../game/title/lifecycle.hpp"
#include <cassert>

namespace lifecycle_test {
using namespace spectrobes::title;

inline void testLifecycle() {
    Lifecycle session;
    DisplayState display;
    display.externalMemory = 0x8001;
    display.shadow[296] = 57;
    display.banks = {1, 7, 12};
    int closed = 0;
    auto host = [&](Event event, int = 0, unsigned = 0) -> uint64_t {
        if (event == Event::releaseContext) ++closed;
        return 0;
    };
    session.begin(Scene::title, 1, display, host);
    assert(display.externalMemory == 1);
    display.externalMemory = 5;
    display.shadow.fill(0);
    display.banks.fill(0);
    session.close(display, host);
    session.close(display, host);
    assert(closed == 1 && display.externalMemory == 0x8005);
    assert(display.shadow[296] == 57 && display.banks[2] == 12);
    assert(route(Scene::titleMenu, spectrobes::shutdownStep) == Handler::close);
}

#ifdef REFERENCE_TEST
extern "C" void teardownTest(uint32_t* words, int* trace) {
    DisplayState display;
    for (unsigned i = 0; i < display.shadow.size(); ++i) display.shadow[i] = words[i];
    for (unsigned i = 0; i < display.banks.size(); ++i) display.banks[i] = words[297+i];
    display.externalMemory = uint16_t(words[300]);
    Lifecycle session;
    auto host = [&](Event event, unsigned = 0) {
        if (event >= Event::stopDrawing) *trace++ = int(event);
    };
    session.begin(Scene::title, 0, display, host);
    words[300] = display.externalMemory;
    display.externalMemory = uint16_t(words[301]);
    display.shadow.fill(0);
    display.banks.fill(0);
    session.textLoaded = words[302] & 1;
    session.spritesLoaded = words[302] & 2;
    session.modelLoaded = words[302] & 4;
    session.close(display, host);
    for (unsigned i = 0; i < display.shadow.size(); ++i) words[i] = display.shadow[i];
    for (unsigned i = 0; i < display.banks.size(); ++i) words[297+i] = display.banks[i];
    words[301] = display.externalMemory;
}

struct Probe {
    int page, index, selected, changed, notice, ready, backup, finished, root, exit, next;
    int current, previous, last, target, argument, timeLow, timeHigh;
    int trace[32];
};

extern "C" void lifecycleTest(Probe* p) {
    Lifecycle session;
    session.allocated = true;
    session.state.begin(Scene::title, 0);
    auto& menu = session.state.controller.menu;
    menu.page = p->page;
    menu.prompt.counter = p->selected;
    menu.prompt.saveChanged = p->changed;
    session.noticeActive = p->notice;
    session.state.hasBackup = p->backup;
    session.finished = p->finished;
    session.state.exitRequested = p->exit;
    session.state.exitSelection = p->index;
    session.routes.nextAvailable = p->next;
    session.currentScene = p->current;
    session.previousScene = p->previous;
    session.routes.arguments[p->page][p->index] = 73;
    auto trace = p->trace;
    auto host = [&](Event event, int = 0, unsigned = 0) -> uint64_t {
        *trace++ = int(event);
        if (event == Event::checkNotice) return p->ready;
        if (event == Event::recordTime) return 0x123456781234abcdULL;
        return 0;
    };
    auto result = session.update(host, [&](SceneState& state) {
        if (p->root) state.tasks.reset();
    });
    p->changed = menu.prompt.saveChanged;
    p->notice = session.noticeActive;
    p->finished = session.finished;
    p->backup = session.state.hasBackup;
    p->current = session.currentScene;
    p->previous = session.previousScene;
    p->last = session.lastSelection;
    p->target = int(result.target);
    p->argument = result.argument;
    p->timeLow = int(session.timestamp);
    p->timeHigh = int(session.timestamp >> 32);
}
#endif
} // namespace lifecycle_test
