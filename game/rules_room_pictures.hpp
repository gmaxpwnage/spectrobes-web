// ASUE overlay 7, after a game. Guest 020C39F8 and host 020C4324.
#pragma once

#include "waiting_room_pictures.hpp"

namespace spectrobes {

struct RulesRoomPictures {
    using Layout = TradeMenuPictures;
    using Picture = Layout::Picture;

    // 020C4AFC. Reuse the upper display of the pre-round menu.
    template<class Load>
    static void files(int choice, Load load) {
        DuelSetupPictures::files(choice, [&](Layout::File f) {
            if (f.layer == 0) f.number = 0x708;
            if (f.layer == 5) {
                load(Layout::File{0x6F8, true, 5});
                load(Layout::File{0x72C, false, 15});
                return;
            }
            if (f.layer == 16) f.number = 0x72B;
            if (f.layer == 17) f.number = choice == 2 ? 0x72E : 0x72D;
            load(f);
        });
    }

    static constexpr auto texts = [] {
        auto t = Layout::texts;
        for (auto& panel : t) panel.offset -= 0x858;
        return t;
    }();

    static constexpr uint32_t highlight(int choice, int row) {
        constexpr uint32_t looks[] = {0x020E574C, 0x020E5644, 0x020E5650, 0x020E580C};
        return choice == 2 && row == 0 ? 0x020E55C0 : looks[row];
    }

    template<class Place>
    static void place(bool host, int choice, Place add) {
        add(DuelSetupPictures::pictures[DuelSetupPictures::strength]);
        if (!host) return;
        add(Picture{false, 21, 51, highlight(choice, 0), 0x020C5098});
        add(Picture{false, 22, 50, 0x020E568C, 0x020C503C});
        add(Layout::pictures[Layout::hostMark]);
        add(Picture{false, 96, 6, 0x020E5674, 0x020C8924});
    }

    // The highlight relocates only when its template changes. The adjacent
    // arrows always follow the row at work+0x1A00.
    template<class Word>
    static void cursor(sprites::Sprite& s, bool arrows, bool open, int choice, int row, Word word) {
        if (!wireless::stays(s, open)) return;
        if (arrows) list_screen::move(s, 22, 50 + 32 * row);
        else if (s.active != highlight(choice, row)) {
            list_screen::show(s, highlight(choice, row), word);
            list_screen::move(s, 21, 51 + 32 * row);
        }
    }

    // 020C4EE0. Table 02075350 contains minutes and seconds.
    template<class Host>
    static void draw(int rounds, unsigned time, unsigned flags, Host& host) {
        constexpr int minutes[] = {1, 2, 3, 5, 10, 99};
        host.number(22, 2, 1, rounds);
        if (time < 6) {
            host.number(21, 6, 2, minutes[time]);
            host.number(24, 6, 2, time == 5 ? 59 : 0);
        }
        host.toggle(21, 10, flags & 1 ? 0x2142 : 0x2145);
        host.toggle(21, 14, flags & 2 ? 0x2142 : 0x2145);
    }
};

} // namespace spectrobes
