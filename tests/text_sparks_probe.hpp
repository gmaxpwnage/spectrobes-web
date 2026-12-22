// The sparks beside the text and the list of events (overlay 1).
#pragma once

#include <cassert>
#include <iterator>

#include "../game/map/text_sparks.hpp"

namespace text_sparks_test {
using namespace spectrobes;

inline void testTextSparks() {
    static int16_t arctangent[129]{}, sinCos[8192]{};
    for (int i = 0; i < 4096; ++i) sinCos[2 * i + 1] = 4096;  // everything flies to the right
    const AngleTables tables{arctangent, sinCos};
    map::TextSparks trail;
    trail.update(tables);
    assert(!trail.age);
    trail.send(148, 120, true);
    trail.update(tables);
    assert(trail.sparks[0].screenX == 137 && trail.sparks[1].delay == 1 && trail.sparks[1].screenX == 128);
    for (int i = 0; i < 20; ++i) trail.update(tables);
    assert(trail.sparks[0].x == 148 * 4096 && trail.sparks[0].shown && !trail.sparks[4].shown);

    map::EventPicker picker;
    picker.press(map::EventPicker::left);
    assert(picker.event == 626 && picker.press(map::EventPicker::a).run);
    picker.press(map::EventPicker::up);
    assert(picker.event == 0);
}
} // namespace text_sparks_test

#ifdef REFERENCE_TEST
extern "C" void* sparksNew() { return new spectrobes::map::TextSparks; }
extern "C" void sparksDelete(void* trail) { delete static_cast<spectrobes::map::TextSparks*>(trail); }

// op: 0 update, 1 send (x, y, together), 2 show (x). Writes ten numbers for each spark, then age and active.
extern "C" void sparksCall(void* state, int op, int x, int y, int together, const int16_t* arctangent,
                           const int16_t* sinCos, int* out) {
    auto& trail = *static_cast<spectrobes::map::TextSparks*>(state);
    if (op == 0) trail.update({arctangent, sinCos});
    if (op == 1) trail.send(x, y, together);
    if (op == 2) trail.show(x);
    for (const auto& s : trail.sparks) {
        const int row[] = {s.x, s.y, s.frame, s.wait, s.delay, s.speed, s.shown, s.screenX, s.screenY, s.palette};
        out = std::copy(std::begin(row), std::end(row), out);
    }
    *out++ = trail.age, *out = trail.active;
}

extern "C" int pickEvent(int event, int keys, int* result) {
    spectrobes::map::EventPicker picker{uint16_t(event)};
    const auto pressed = picker.press(uint16_t(keys));
    result[0] = pressed.toggle, result[1] = pressed.run, result[2] = pressed.leave;
    return picker.event;
}
#endif
