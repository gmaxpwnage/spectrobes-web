// ASUE overlay 7. Pictures before a duel, 020C2AC0 (host) and 020C1D4C (guest).
#pragma once

#include "trade_menu_pictures.hpp"

namespace spectrobes {

struct DuelSetupPictures {
    using Layout = TradeMenuPictures;
    using Picture = Layout::Picture;

    // 020C2F40. Only choices 0 and 2 request a map for layer 19.
    template<class Load>
    static void files(int choice, Load load) {
        for (auto file : Layout::files) {
            if (file.layer == 19) {
                if (choice != 0 && choice != 2) continue;
                file.number = 0x720 + choice;
            }
            if (file.layer == 3) file.number = 0x707;
            if (file.layer == 13) file.number = 0x6F7;
            load(file);
        }
    }
    static constexpr auto texts = [] {
        auto panels = Layout::texts;
        panels[0].source = 0x469;
        return panels;
    }();

    enum Kind { hostMark, strength, battle, team, items };
    static constexpr std::array<Picture, 5> pictures{{
        Layout::pictures[Layout::hostMark],
        {true, 240, 176, 0x020E4FB4, 0x020CAE98},
        {false, 112, 40, 0x020E5848, 0x020C350C},
        {false, 112, 96, 0x020E562C, 0x020C3420},
        {false, 112, 152, 0x020E5614, 0x020C3330}
    }};

    // 020C2E64 creates the shared sprites after the host's mark.
    template<class Place>
    static void place(bool hosting, int choice, Place add) {
        for (int i = hosting && choice == 0 ? hostMark : strength; i <= items; ++i) add(pictures[i]);
    }

    template<class Word>
    static void update(sprites::Sprite& s, Kind kind, bool open, int result, int signal, Word word) {
        if (!wireless::stays(s, open)) return;
        constexpr uint32_t dim[] = {0x020E586C, 0x020E5770, 0x020E58D8};
        constexpr uint32_t chosen[] = {0x020E55B4, 0x020E5830, 0x020E5560};
        uint32_t look;
        if (kind == strength) look = word(0x020DAAE8 + 4 * signal);
        else if (kind == hostMark) {
            if (result != 0) return;
            look = 0x020E55FC;
        } else if (result == -1) look = pictures[kind].look;
        else if (result == 0 || (result == 1 && kind != battle)) look = dim[kind - battle];
        else if (result == kind - battle + 1) look = chosen[kind - battle];
        else return;
        list_screen::show(s, look, word);
    }
};

} // namespace spectrobes
