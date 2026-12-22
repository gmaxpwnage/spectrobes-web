#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace spectrobes {

// The money on a shop's screen rolls to its new value (ASUE, ARM9 overlay 3,
// 02097D54).
struct MoneyCounter {
    static constexpr int32_t most = 1 << 24, lastDigits = 9'999'999;

    int32_t shown;

    explicit MoneyCounter(int32_t money) : shown(money) {}

    bool rolling() const { return direction != 0; }

    // Once per frame. A press of the pen ends the rolling. Returns true while
    // the counter ticks.
    bool update(int32_t money, bool pressed) {
        if (!direction) {
            if (money == shown) return false;
            direction = money > shown ? 1 : -1;
            step = stepFor(std::abs(money - shown));
            return false;
        }
        shown = std::clamp(shown + direction * step, 0, most);
        const bool passed = direction > 0 ? shown > money || money >= lastDigits : shown < money;
        if (passed || pressed) {
            shown = money;
            direction = 0;
        }
        return true;
    }

private:
    int32_t step = 0;
    int direction = 0;

    // 1, 11, 111 or 1111, growing with every second digit of the difference.
    static int32_t stepFor(int32_t difference) {
        int32_t result = 1;
        for (difference = difference % 10'000'000 / 100; difference; difference /= 100) result = result * 10 + 1;
        return result;
    }
};

} // namespace spectrobes
