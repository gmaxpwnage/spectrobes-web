#pragma once

#include <cassert>
#include <vector>
#include "../game/graphics/font_viewer.hpp"
#include "../game/wireless/wireless_error.hpp"

namespace wireless_error_test {
using spectrobes::FontViewer;
using spectrobes::WirelessError;

inline void testWirelessError() {
    WirelessError scene(4);
    WirelessError::Save save;
    save.returnEntry = 77;
    save.fromLoad = 1;
    std::vector<int> events;
    uint32_t target = 0;
    auto host = [&](WirelessError::Event event, uint32_t arg) {
        events.push_back(int(event));
        if (event == WirelessError::Event::leave) target = arg;
    };
    for (int i = 0; i < 32; ++i) scene.update(0, 1, 1, save, host);
    assert(scene.task == WirelessError::Task::stopLink && scene.brightness[0] == 0);
    scene.update(1, 1, 1, save, host);
    scene.update(9, 1, 1, save, host);
    assert(events == std::vector<int>({0, 1}));
    save.linkOpen = save.linkBusy = 1;
    scene.update(0, 0, 1, save, host);
    assert(scene.task == WirelessError::Task::wait && save.flags == 2 && !save.linkBusy);
    scene.update(0, 1, 3, save, host);
    assert(scene.task == WirelessError::Task::fadeOut && events.size() == 4);
    for (int i = 0; i < 32; ++i) scene.update(0, 0, 1, save, host);
    assert(target == WirelessError::loadScene && save.entry == 77);

    // The second error cannot be dismissed.
    WirelessError stuck(1);
    stuck.task = WirelessError::Task::wait;
    for (int i = 0; i < 10; ++i) stuck.update(0, 1, 1, save, host);
    assert(stuck.task == WirelessError::Task::wait);
    assert(WirelessError::message(5) == 0x493 && WirelessError::title(2) == 0x722);
}

inline void testFontViewer() {
    FontViewer viewer;
    std::vector<int> pages;
    int left = 0;
    auto host = [&](FontViewer::Event event, int arg) {
        if (event == FontViewer::Event::draw) pages.push_back(arg);
        else ++left;
    };
    for (int i = 0; i < 32; ++i) viewer.update(1, host);
    assert(viewer.task == FontViewer::Task::browse && pages.empty());
    for (int i = 0; i < 36; ++i) viewer.update(1, host);
    assert(pages.size() == 36 && pages[34] == 35 && pages[35] == 0);
    viewer.update(3, host);
    assert(viewer.page == 1 && viewer.task == FontViewer::Task::fadeOut);
    for (int i = 0; i < 32; ++i) viewer.update(0, host);
    assert(left == 1);
}
} // namespace wireless_error_test

#ifdef REFERENCE_TEST
// input: kind, then per frame status, pressed, frame. out: task, both
// levels, linkOpen, linkBusy, flags, entry; trace gets the events.
extern "C" void* wirelessErrorCreate(int kind) { return new spectrobes::WirelessError(kind); }
extern "C" void wirelessErrorDestroy(void* scene) { delete static_cast<spectrobes::WirelessError*>(scene); }
extern "C" int wirelessErrorUpdate(void* opaque, int* input, unsigned* save, int* out, unsigned* trace) {
    auto& scene = *static_cast<spectrobes::WirelessError*>(opaque);
    spectrobes::WirelessError::Save state{save[0], save[1], save[2], save[3], save[4], save[5]};
    int count = 0;
    scene.update(input[0], uint16_t(input[1]), unsigned(input[2]), state,
                 [&](spectrobes::WirelessError::Event event, uint32_t arg) {
                     trace[count++] = event == spectrobes::WirelessError::Event::leave ? arg : 0x100u * unsigned(event) + arg;
                 });
    const unsigned values[] = {state.linkOpen, state.linkBusy, state.flags, state.entry, state.returnEntry, state.fromLoad};
    for (int i = 0; i < 6; ++i) save[i] = values[i];
    out[0] = int(scene.task);
    out[1] = scene.brightness[0];
    out[2] = scene.brightness[1];
    return count;
}
extern "C" int wirelessErrorTexts(int kind, int choice, unsigned* out) {
    out[0] = spectrobes::WirelessError::message(unsigned(kind));
    out[1] = spectrobes::WirelessError::title(unsigned(choice));
    return 2;
}

extern "C" void* fontViewerCreate() { return new spectrobes::FontViewer; }
extern "C" void fontViewerDestroy(void* viewer) { delete static_cast<spectrobes::FontViewer*>(viewer); }
extern "C" int fontViewerUpdate(void* opaque, int pressed, int* out, int* trace) {
    auto& viewer = *static_cast<spectrobes::FontViewer*>(opaque);
    int count = 0;
    viewer.update(uint16_t(pressed), [&](spectrobes::FontViewer::Event event, int arg) {
        trace[count++] = event == spectrobes::FontViewer::Event::draw ? arg : -1;
    });
    out[0] = int(viewer.task);
    out[1] = viewer.brightness[0];
    out[2] = viewer.brightness[1];
    out[3] = int(viewer.page);
    return count;
}
#endif
