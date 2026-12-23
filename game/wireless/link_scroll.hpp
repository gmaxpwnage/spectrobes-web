#pragma once

#include <algorithm>
#include <cstdint>

// The scroll bar beside the lists of the wireless programs (ASUE ARM9 overlay 7):
// the bar at 020C8BDC and its arrows at 020C8828 and 020C8640. The list is 367
// pixels longer than the screen shows; the bar moves over 109. The table of a
// game of 16 has its own bar (020B38F4, arrows 020B3784 and 020B3614): 119
// pixels of list over 101 of bar, its top at 72.
namespace spectrobes {

struct LinkScroll {
    // What the pen holds (the programs keep it at buffer+0x3094 or +0x30A4).
    enum class Drag : uint8_t { none, row, bar, up, down };
    static constexpr int rowHeight = 32, stepSound = 1;

    int end = 367;    // How far the list scrolls.
    int barEnd = 109; // How far the bar moves.
    int barTop = 64;  // Where the pen stands at the top of the bar.
    int position = 0; // How far the list is scrolled, in pixels.
    int bar = 0;      // Where the bar stands; its sprite is at y = bar + 56 (bar + 64 in the table).

    // The part of the bar under a press of the pen, at x 240 and right of it.
    static Drag touched(int x, int y) {
        if (x < 240) return Drag::none;
        if (y >= 56 && y < 182) return Drag::bar;
        if (y >= 44 && y < 60) return Drag::up;
        if (y >= 178 && y < 194) return Drag::down;
        return Drag::none;
    }

    // Once a frame, after the program's step: the bar follows the pen while it
    // holds it, and every press on an arrow scrolls by one row.
    void updateBar(Drag held, int penY) {
        if (held == Drag::bar) {
            bar = std::min(std::max(penY - barTop, 0), barEnd);
            position = bar * end / barEnd;
        } else {
            bar = position * barEnd / end;
        }
    }

    template<class Host>
    void updateArrow(Drag held, bool pressed, Host& host) {
        if (pressed && (held == Drag::up || held == Drag::down)) {
            position = held == Drag::up ? std::max(position - rowHeight, 0) : std::min(position + rowHeight, end);
            bar = position * barEnd / end;
            host.sound(stepSound);
        }
    }

    template<class Host>
    void update(Drag held, bool pressed, int penY, Host& host) {
        updateBar(held, penY);
        updateArrow(held, pressed, host);
    }
};

} // namespace spectrobes
