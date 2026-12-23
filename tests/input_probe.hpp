#pragma once

#include "../game/core/input.hpp"

#ifdef REFERENCE_TEST
extern "C" void inputTrace(const uint16_t* trace, unsigned frames, uint16_t* out) {
    using namespace spectrobes::input;
    Keypad pad(30, 15);
    Stylus pen(30, 15);
    auto buttons = [&](Buttons b) {
        *out++ = b.held;
        *out++ = b.previous;
        *out++ = b.pressed;
        *out++ = b.released;
        *out++ = b.repeated;
    };
    auto sample = [&](Sample s) {
        *out++ = s.x;
        *out++ = s.y;
        *out++ = s.down;
        *out++ = s.invalid;
    };
    for (unsigned i = 0; i < frames; ++i, trace += 6) {
        pad.update(trace[0], trace[5]);
        pen.update({trace[1], trace[2], trace[3], trace[4]}, trace[5]);
        buttons(pad.raw);
        buttons(pad.visible);
        *out++ = pad.repeat.remaining;
        *out++ = pen.current.invalid;
        *out++ = pen.flags();
        buttons(pen.visible);
        *out++ = pen.current.x;
        *out++ = pen.current.y;
        *out++ = pen.previous.x;
        *out++ = pen.previous.y;
        sample(pen.sample);
        sample(pen.previous);
        sample(pen.current);
        *out++ = pen.pressed;
        *out++ = pen.released;
        *out++ = pen.repeated;
        *out++ = pen.repeat.remaining;
    }
}
#endif
