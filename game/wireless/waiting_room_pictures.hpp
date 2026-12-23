// ASUE overlay 7, host (020C6E0C) and guest (020C5A28) waiting rooms.
#pragma once

#include "host_list_pictures.hpp"

namespace spectrobes {

struct WaitingRoomPictures {
    using Layout = TradeMenuPictures;
    using Picture = Layout::Picture;
    static constexpr Layout::File file{0x72A, false, 16};

    static constexpr std::array<Layout::Text, 3> texts(bool hosting, int choice) {
        auto title = Layout::texts[1], message = Layout::texts[0], count = Layout::texts[2];
        title.source = hosting || choice == 2 ? 0x45D : 0x460;
        title.offset = 0x1180;
        message.source = hosting ? 0x45E : choice == 2 ? 0x47E : 0x461;
        message.offset = 0;
        count.source = 0x45F;
        count.offset = 0x15C0;
        return {title, message, count};
    }

    template<class Place>
    static void place(bool hosting, int choice, int limit, Place add) {
        add(DuelSetupPictures::pictures[DuelSetupPictures::strength]);
        add(Layout::pictures[Layout::hostMark]);
        if (hosting) add(Picture{false, 96, 6, 0x020E5A04, 0x020C8924});
        if (limit >= 6) {
            LinkScrollPictures scroll(true);
            constexpr int y[] = {56, 48, 182};
            for (int i = 0; i < 3; ++i)
                add(Picture{false, 246, y[i], scroll.items[i].active, scroll.items[i].update});
        }
        add(Picture{false, 0, 0, choice == 2 ? 0x020E57F4u : 0x020E571Cu, 0x020C847C});
    }

    // 020C8924. The start button stays pressed once the host commits.
    template<class Word>
    static void start(sprites::Sprite& s, bool open, int result, int choice, int players, Word word) {
        if (!wireless::stays(s, open)) return;
        const bool ready = choice == 2 ? players >= 3 : players == 2;
        list_screen::show(s, result == 1 ? 0x020E5638 : ready ? 0x020E5674 : 0x020E5A04, word);
    }

    // 020C847C. This marker follows the host at row zero.
    static void marker(sprites::Sprite& s, bool open, int scroll) {
        if (wireless::stays(s, open)) list_screen::move(s, 21, 51 - scroll);
    }
};

} // namespace spectrobes
