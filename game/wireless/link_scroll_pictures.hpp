// ASUE overlay 7. The nearby host list and the wireless rooms use the same
// three callbacks with different offsets into the scene's work buffer.
#pragma once

#include "link_scroll.hpp"
#include "../items/list_pictures.hpp"
#include "wireless_sprites.hpp"

namespace spectrobes {

struct LinkScrollPictures {
    using Drag = LinkScroll::Drag;
    std::array<sprites::Sprite, 3> items{};

    LinkScrollPictures(bool room) {
        constexpr uint32_t callbacks[2][3] = {
            {0x020C8B68, 0x020C87B4, 0x020C85CC},
            {0x020C8AF4, 0x020C8740, 0x020C8558}
        };
        constexpr uint32_t looks[] = {0x020E5764, 0x020E5920, 0x020E5CF8};
        for (int i = 0; i < 3; ++i) {
            items[i].active = looks[i];
            items[i].update = callbacks[room][i];
        }
    }

    // Run instead of LinkScroll::update when stepping the sprites. The bar
    // is drawn before an arrow can move it, so its y can lag by one frame.
    template<class Word, class Host>
    void update(LinkScroll& scroll, bool open, Drag held, bool pressed, int y, Word word, Host& host) {
        auto& bar = items[0];
        if (wireless::stays(bar, open)) {
            scroll.updateBar(held, y);
            list_screen::show(bar, held == Drag::bar ? 0x020E57A0 : 0x020E5764, word);
            bar.y = (scroll.bar + 56) * 65536;
        }
        for (int i = 1; i <= 2; ++i) {
            auto& s = items[i];
            if (!wireless::stays(s, open)) continue;
            const bool up = i == 1;
            const uint32_t lit = up ? 0x020E55D8 : 0x020E55F0;
            if (pressed && held == (up ? Drag::up : Drag::down)) {
                scroll.updateArrow(held, pressed, host);
                if (s.active != lit) {
                    list_screen::show(s, lit, word);
                    s.bytes27[0] = 20;
                }
            }
            if (s.active == lit && !--s.bytes27[0])
                list_screen::show(s, up ? 0x020E5920 : 0x020E5CF8, word);
        }
    }
};

} // namespace spectrobes
