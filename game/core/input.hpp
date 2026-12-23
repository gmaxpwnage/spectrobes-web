#pragma once

#include <cstdint>

namespace spectrobes::input {

struct Repeat {
    uint8_t delay, interval, remaining;

    constexpr Repeat(uint8_t delay, uint8_t interval)
        : delay(delay), interval(interval), remaining(delay) {}

    uint16_t update(bool continuing, uint16_t held, uint16_t pressed) {
        if (!continuing) {
            remaining = delay;
            return pressed;
        }
        if (--remaining) return 0;
        remaining = interval;
        return held;
    }
};

struct Buttons {
    uint16_t held = 0, previous = 0, pressed = 0, released = 0, repeated = 0;
};

// 0201DAF0, 0201D9F0. Input suppression masks the published state.
// Tracking the physical buttons continues while the mask is active.
struct Keypad {
    Buttons raw, visible;
    Repeat repeat;

    Keypad(uint8_t delay, uint8_t interval) : repeat(delay, interval) {}

    void update(uint16_t keys, bool suppressed) {
        raw.previous = raw.held;
        raw.held = keys;
        raw.pressed = keys & ~raw.previous;
        raw.released = raw.previous & ~keys;
        raw.repeated = repeat.update(keys == raw.previous, keys, raw.pressed);
        visible = suppressed ? Buttons{} : raw;
    }
};

struct Sample {
    uint16_t x = 0, y = 0, down = 0, invalid = 0;
};

// 0201D8F8, 0201D6AC. A failed reading during contact freezes the
// previous gesture. The raw sample remains available for diagnostics.
struct Stylus {
    Sample sample, previous, current;
    uint16_t pressed = 0, released = 0, repeated = 0;
    Repeat repeat;
    Buttons visible;

    Stylus(uint8_t delay, uint8_t interval) : repeat(delay, interval) {}

    void update(Sample next, bool suppressed) {
        sample = next;
        if (next.down && next.invalid) return;
        previous = current;
        current = next;
        pressed = current.down && !previous.down;
        released = previous.down && !current.down;
        // The original compares signed deltas, without taking absolute
        // values. Only positive motion over two pixels resets the delay.
        const bool continuing = current.down && previous.down &&
            current.x - previous.x <= 2 && current.y - previous.y <= 2;
        repeated = repeat.update(continuing, current.down, pressed);
        visible = suppressed ? Buttons{} :
            Buttons{current.down, previous.down, pressed, released, repeated};
    }

    uint16_t flags() const {
        return visible.held | visible.previous << 1 | visible.pressed << 2 |
               visible.released << 3 | visible.repeated << 4;
    }
};

} // namespace spectrobes::input
