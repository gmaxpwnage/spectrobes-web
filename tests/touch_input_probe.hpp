// The touch screen as the scenes read it.
#pragma once

#include <cassert>
#include <cstring>

#include "../game/core/touch_input.hpp"

namespace touch_input_test {
using namespace spectrobes::touch_input;
inline void testTouchInput() {
    TouchInput pen;
    pen.update({});
    assert(!pen.down() && pen.x == 0 && pen.position().x == 0);
    pen.update({100, 200, 1, 0});
    assert(pen.pressed() && pen.taps == 1 && pen.y == 191 && !pen.movement().x);
    pen.update({110, 50, 1, 2});
    assert(!pen.pressed() && pen.movement().x == 10 && !pen.movement().y);
    pen.update({});
    assert(pen.released() && pen.position().x == 110 && !pen.movement().x);
    pen.update({1, 1, 1, 0});
    assert(pen.taps == 2);
    for (int i = 0; i < 11; ++i) pen.update({});
    assert(!pen.taps);
}
} // namespace touch_input_test

#ifdef REFERENCE_TEST
// `state` has the game's layout. `answers`: down, pressed, released, position, movement
extern "C" void touchInputUpdate(int32_t* state, const uint16_t* sample, int32_t* answers) {
    using namespace touch_input_test;
    static_assert(sizeof(TouchInput) == 60);
    TouchInput pen;
    std::memcpy(static_cast<void*>(&pen), state, sizeof pen);
    pen.update({sample[0], sample[1], sample[2], sample[3]});
    std::memcpy(state, &pen, sizeof pen);
    const Point at = pen.position(), moved = pen.movement();
    const int32_t all[]{pen.down(), pen.pressed(), pen.released(), at.x, at.y, moved.x, moved.y};
    std::memcpy(answers, all, sizeof all);
}
#endif
