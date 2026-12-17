#pragma once

#include "menu.hpp"

namespace spectrobes::title {

// 020A1720. Five sprites cross the screen, then the hardware blend
// registers drive a flash and a crossfade into the touch prompt.
struct Intro {
    struct Sprite {
        int x, y;
        bool landed = false;
    };
    std::array<Sprite, 5> sprites{{{41,-32}, {59,-32}, {129,-32}, {198,-32}, {216,-32}}};
    uint8_t phase = 0, frame = 0;
    int hold = 0;
    bool fading = false, overlayVisible = false;
    uint16_t brightness = 16;

    template<class Service>
    bool tick(Menu& menu, Service& service) {
        switch (phase) {
            case 0: move(); break;
            case 1: flash(menu); break;
            case 2: {
                const unsigned alpha = ++frame / 2;
                menu.weights = uint16_t(((16 - alpha) << 8) | alpha);
                if (menu.weights != 0x040c) break;
                phase = 3;
                if (menu.prompt.saveState == 1) service(Action::beginSaveNotice);
                break;
            }
        }
        if (phase != 3) return false;
        overlayVisible = false;
        if (!menu.pendingDialog) {
            menu.prompt.remaining = 800000;
            menu.prompt.stage = Menu::Stage::wait;
            menu.prompt.foreground.mode = 0;
        }
        return true;
    }

private:
    // 020A22B0. The ARM shift rounds negative displacements down.
    void move() {
        constexpr int start[] = {41, 59, 129, 198, 216};
        for (int i = 0; i < 5; ++i) {
            auto& sprite = sprites[i];
            const int end = 95 + 16*i;
            const int dx = end - start[i];
            sprite.x += dx / 8 - (dx % 8 < 0);
            sprite.y += 13;
            if (sprite.y >= 72) {
                sprite = {end, 72, true};
                phase = 1;
            }
        }
    }

    // 020A2198
    void flash(Menu& menu) {
        if ((menu.blend & 0xc0) == 0xc0) {
            if (--brightness == 0) {
                menu.blend = (menu.blend & 31) | 0x80;
                fading = false;
                hold = 16;
            }
        } else if (menu.blend & 0x80) {
            if (!fading) {
                if (++brightness >= 16) {
                    brightness = 16;
                    if (--hold == 0) {
                        hold = 16;
                        fading = true;
                    }
                }
            } else if (--brightness == 0) {
                fading = false;
                menu.polygon |= 0x1f00;
                menu.blend = 0x1e41;
                menu.weights = 0x0400;
                frame = 0;
                overlayVisible = true;
                phase = 2;
            }
        }
    }
};

} // namespace spectrobes::title
