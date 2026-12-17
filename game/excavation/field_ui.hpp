#pragma once

#include "../angles.hpp"
#include <array>

namespace spectrobes::excavation {

// 020A156C. The timer discards the fractional overshoot each second.
struct DigClock {
    bool running = false;
    uint16_t minutes = 0, seconds = 0, fraction = 0;

    void advance() {
        if (!running) return;
        fraction += 167;
        if (fraction >= 10000) {
            fraction = 0;
            ++seconds;
        }
        if (seconds >= 60) {
            seconds = 0;
            ++minutes;
        }
        if (minutes >= 100) {
            minutes = 99;
            seconds = 59;
            fraction = 9999;
        }
    }

    std::array<int, 6> digits() const {
        return {minutes / 10, minutes % 10, seconds / 10, seconds % 10,
                fraction / 1000, fraction / 100 % 10};
    }
};

// 020A185C. DS background coefficients use eight fractional bits.
struct BackgroundTransform {
    int16_t xx, xy, yx, yy;
    int32_t x, y;

    static BackgroundTransform rotate(uint16_t angle, const AngleTables& tables) {
        const int index = (angle >> 4) * 2;
        const int sine = tables.sinCos[index], cosine = tables.sinCos[index + 1];
        // Map screen (47, 87) to texture (63, 63) throughout the rotation.
        return {int16_t(cosine >> 4), int16_t(-sine >> 4),
                int16_t(sine >> 4), int16_t(cosine >> 4),
                (63 * 4096 - 47 * cosine + 87 * sine) >> 4,
                (63 * 4096 - 47 * sine - 87 * cosine) >> 4};
    }
};

struct DigInput {
    bool pressedA = false, pressedB = false, horizontal = false, tapped = false;
    uint16_t x = 0, y = 0;
    bool released = false;
    uint16_t releaseX = 0, releaseY = 0;

    // 020A0ED0 tests inclusive endpoints in table order. The finish and
    // exit buttons share row 173, which belongs to finish.
    static int buttonAt(int x, int y) {
        if (x < 224 || x > 256) return -1;
        constexpr int top[] = {3, 28, 68, 108, 141, 173};
        for (int i = 0; i < 6; ++i) {
            const int height = i == 0 || i == 5 ? 16 : 32;
            if (y >= top[i] && y <= top[i] + height) return i;
        }
        return -1;
    }

    static int panelButton(int x, int y) {
        for (int i = 0; i < 9; ++i) {
            const int left = 48 + 48 * (i % 3), top = 28 + 40 * (i / 3);
            if (x >= left && x <= left + 32 && y >= top && y <= top + 32)
                return 6 + i;
        }
        return buttonAt(x, y);
    }

    int toolbarButton() const {
        if (tapped) return buttonAt(x, y);
        return pressedB ? 5 : -1;
    }
};

struct Confirmation {
    uint16_t choice = 0;
    std::array<uint8_t, 3> spriteFlags{};
    bool highlightChanged = false;

    // 0209D59C and 0209D3A4. The right button (0) resumes digging.
    // A first tap moves the highlight. A second tap accepts that choice.
    bool accepted(const DigInput& input) {
        highlightChanged = false;
        int target = -1;
        if (input.tapped) {
            if (input.y < 112 || input.y > 136) return false;
            if (input.x >= 126 && input.x <= 174) target = 0;
            if (input.x >= 54 && input.x <= 102) target = 1;
        } else if (input.horizontal) {
            target = choice ^ 1;
        } else if (input.pressedB) {
            choice = 0;
            return true;
        } else if (input.pressedA) {
            return true;
        }
        if (target < 0) return false;
        if (target == choice) return true;
        choice = uint16_t(target);
        highlightChanged = true;
        return false;
    }

    void hide() {
        for (auto& flags : spriteFlags) flags |= 2;
    }
};

struct ToolPanel {
    enum class Phase : uint16_t { hidden, opening, active, dragging, closing };
    Phase phase = Phase::hidden;
    int16_t cursor = 0;
    uint16_t ticks = 0;
    std::array<int32_t, 9> positions{};
    std::array<int16_t, 9> remaining{};
    int dragX = -64, dragY = -64;

    void hide() {
        phase = Phase::hidden;
        dragX = dragY = -64;
        for (int i = 0; i < 9; ++i) positions[i] = (64 + 48 * (i % 3) + 176) * 65536;
    }

    // 020A065C moves all nine objects in 16.16 coordinates.
    bool slide(int pixels) {
        for (auto& position : positions) position += pixels * 65536;
        return --ticks == 0;
    }
};

struct FieldUI {
    DigInput input;
    DigClock clock;
    Confirmation dialog;
    ToolPanel panel;
    bool ready = false, locked = false, canFinish = false;
    bool notificationPending = false, notificationShown = false;
    uint16_t angle = 0;
    uint32_t displayControl = 0;
    uint16_t toolState = 0, toolTimer = 0;
    uint32_t dialogState = 0;
    std::array<uint16_t, 3> tools{};
    int highlightedSlot = -1;

    void highlight(uint16_t tool) {
        highlightedSlot = -1;
        for (int i = 0; i < 3; ++i) {
            if (tools[i] == tool) {
                highlightedSlot = i;
                break;
            }
        }
    }
};

} // namespace spectrobes::excavation
