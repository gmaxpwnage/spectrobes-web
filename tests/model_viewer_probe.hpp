#pragma once

#include <cassert>
#include <vector>
#include "../game/book/model_viewer.hpp"

namespace model_viewer_test {
using spectrobes::ModelViewer;

inline void testModelViewer() {
    assert(ModelViewer::species(0, 21) == 22 && ModelViewer::species(0, 22) == 101 && ModelViewer::species(0, 68) == 225);
    assert(ModelViewer::species(1, 45) == 46 && ModelViewer::species(1, 46) == 101 && ModelViewer::species(1, 66) == 703);
    assert((ModelViewer::digits(7) == std::array<uint16_t, 3>{10, 10, 7}));
    assert((ModelViewer::digits(1234) == std::array<uint16_t, 3>{9, 9, 9}));
    assert((ModelViewer::digits(40) == std::array<uint16_t, 3>{10, 4, 0}));

    ModelViewer viewer;
    std::vector<std::array<int, 6>> loads;
    int frames = 0, left = 0;
    auto host = [&](ModelViewer::Event event, int a, int b, int c, int d, int e, int f) {
        if (event == ModelViewer::Event::reload) loads.push_back({a, b, c, d, e, f});
        else if (event == ModelViewer::Event::animate) ++frames;
        else ++left;
    };
    for (int i = 0; i < 32; ++i) viewer.update(0, 0, true, false, host);
    assert(viewer.task == ModelViewer::Task::waitRelease && frames == 0);
    viewer.update(ModelViewer::down, ModelViewer::down, false, false, host);
    assert(viewer.row == 1 && viewer.task == ModelViewer::Task::browse);
    // Holding left wraps to the last entry, then repeats every five frames.
    for (int i = 0; i < 6; ++i) viewer.update(ModelViewer::left, 0, false, false, host);
    assert(viewer.settings[1] == 67);
    viewer.update(0, 0, false, false, host);
    assert(loads.size() == 2 && loads[0][1] == 1 && loads[0][2] == 225 && loads[1][2] == 224);
    viewer.update(ModelViewer::l | ModelViewer::a, 0, false, true, host);
    assert(viewer.rotation[1] == 200 && viewer.rotation[0] == 200 && viewer.paused);
    viewer.update(ModelViewer::select, ModelViewer::a, false, false, host);
    assert(viewer.rotation[0] == 0 && viewer.rotation[1] == 0);
    viewer.update(0, ModelViewer::start, false, false, host);
    for (int i = 0; i < 32; ++i) viewer.update(0, 0, false, false, host);
    assert(left == 1);
}
} // namespace model_viewer_test

#ifdef REFERENCE_TEST
extern "C" void* modelViewerCreate() { return new spectrobes::ModelViewer; }
extern "C" void modelViewerDestroy(void* viewer) { delete static_cast<spectrobes::ModelViewer*>(viewer); }
// input: held, pressed, pen down, tapped. out: task, levels, row, settings,
// applied, rotation, paused, delay. trace: 7 words per event.
extern "C" int modelViewerUpdate(void* opaque, const int* input, int* out, int* trace) {
    auto& viewer = *static_cast<spectrobes::ModelViewer*>(opaque);
    int count = 0;
    viewer.update(uint16_t(input[0]), uint16_t(input[1]), input[2] != 0, input[3] != 0,
                  [&](spectrobes::ModelViewer::Event event, int a, int b, int c, int d, int e, int f) {
                      for (int value : {int(event), a, b, c, d, e, f}) trace[count++] = value;
                  });
    *out++ = int(viewer.task);
    *out++ = viewer.brightness[0];
    *out++ = viewer.brightness[1];
    *out++ = viewer.row;
    for (auto value : viewer.settings) *out++ = value;
    for (auto value : viewer.applied) *out++ = value;
    for (auto value : viewer.rotation) *out++ = value;
    *out++ = viewer.paused;
    *out++ = viewer.delay;
    return count / 7;
}
extern "C" int modelViewerSpecies(unsigned sheet, unsigned entry) { return spectrobes::ModelViewer::species(sheet, entry); }
extern "C" void modelViewerDigits(int value, int* out) {
    for (auto digit : spectrobes::ModelViewer::digits(value)) *out++ = digit;
}
#endif

#include "../game/book/model_lineup.hpp"

namespace model_viewer_test {
using spectrobes::ModelLineup;

inline void testModelLineup() {
    ModelLineup lineup;
    std::array<ModelLineup::Stored, 6> save{};
    std::vector<int> loads;
    int left = 0;
    auto host = [&](ModelLineup::Event event, int slot, int, int species, int, int, int) {
        if (event == ModelLineup::Event::load) loads.push_back(slot * 1000 + species);
        if (event == ModelLineup::Event::leave) ++left;
    };
    for (int i = 0; i < 33; ++i) lineup.update(0, 0, false, save, host);
    assert(lineup.task == ModelLineup::Task::browse);
    // Slot 1: sheet down to 2 (empty), which also resets the entry.
    lineup.update(0, ModelLineup::right, false, save, host);
    lineup.update(ModelLineup::x, 0, false, save, host);
    assert(lineup.line[1].sheet == 2 && lineup.line[1].entry == 0);
    // Slot 2, entry row: up by Y wraps from 68 to 0 on sheet 0.
    lineup.update(0, ModelLineup::right | ModelLineup::down, false, save, host);
    assert(lineup.cursor == 8);
    lineup.line[2].entry = 68;
    for (int i = 0; i < 5; ++i) lineup.update(ModelLineup::y, 0, false, save, host);
    assert(lineup.line[2].entry == 0);
    lineup.update(0, ModelLineup::select, false, save, host);
    assert((loads == std::vector<int>{101, 2001, 3101, 4101, 5101}));
    assert(save[1].sheet == 2 && save[1].species == 1 && save[2].species == 1 && save[0].species == 101);
    lineup.update(0, ModelLineup::start, false, save, host);
    for (int i = 0; i < 32; ++i) lineup.update(0, 0, false, save, host);
    assert(left == 1);
}
} // namespace model_viewer_test

#ifdef REFERENCE_TEST
extern "C" void* modelLineupCreate() { return new spectrobes::ModelLineup; }
extern "C" void modelLineupDestroy(void* lineup) { delete static_cast<spectrobes::ModelLineup*>(lineup); }
// input: held, pressed, pen down. save: 30 halfwords. out: task, levels,
// cursor, delay, 30 fields. trace: 7 words per event.
extern "C" int modelLineupUpdate(void* opaque, const int* input, uint16_t* save, int* out, int* trace) {
    auto& lineup = *static_cast<spectrobes::ModelLineup*>(opaque);
    std::array<spectrobes::ModelLineup::Stored, 6> stored;
    for (unsigned i = 0; i < 6; ++i) stored[i] = {save[5*i], save[5*i+1], save[5*i+2], save[5*i+3], save[5*i+4]};
    int count = 0;
    lineup.update(uint16_t(input[0]), uint16_t(input[1]), input[2] != 0, stored,
                  [&](spectrobes::ModelLineup::Event event, int a, int b, int c, int d, int e, int f) {
                      for (int value : {int(event), a, b, c, d, e, f}) trace[count++] = value;
                  });
    for (unsigned i = 0; i < 6; ++i) {
        const auto& s = stored[i];
        const uint16_t values[] = {s.sheet, s.species, s.motion, s.color, s.part};
        for (unsigned j = 0; j < 5; ++j) save[5*i+j] = values[j];
    }
    *out++ = int(lineup.task);
    *out++ = lineup.brightness[0];
    *out++ = lineup.brightness[1];
    *out++ = lineup.cursor;
    *out++ = lineup.delay;
    for (auto& slot : lineup.line)
        for (unsigned row = 0; row < 5; ++row) *out++ = slot.field(row);
    return count / 7;
}
#endif
