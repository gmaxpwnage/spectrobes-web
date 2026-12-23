// ASUE overlay 7. Guest setup 020BD9C4, host setup 020BE0F8.
#pragma once

#include "wireless_sprites.hpp"
#include "../items/list_pictures.hpp"

namespace spectrobes {

struct TradeMenuPictures {
    struct File { int number; bool tiles; int layer; };
    // 020BE744 also clears map 15 after the last upload.
    static constexpr std::array<File, 14> files{{
        {0x706, false, 2}, {0x6F6, true, 8}, {0x71F, false, 18}, {0x721, false, 19},
        {0x723, false, 20}, {0x724, false, 21}, {0x705, false, 3}, {0x6F1, true, 13},
        {0x709, false, 0}, {0x6F9, true, 5}, {0x72F, false, 16}, {0x730, false, 17},
        {0x70A, false, 1}, {0x6FA, true, 12}
    }};
    static constexpr int clearedMap = 15;
    struct Text { int source, offset; list_screen::Panel panel; };
    static constexpr std::array<Text, 3> texts{{
        {0x45E, 0x858, {8, 864, 5, 28, 0, 0, 0, 0}},
        {0, 0x19D8, {8, 788, 2, 17, 0, 0, 0, 0}},
        {0, 0x1E18, {8, 822, 2, 17, 0, 0, 0, 0}}
    }};
    enum Kind { strength, hostMark, first, second, third };
    struct Picture { bool lower; int x, y; uint32_t look, callback; };
    static constexpr std::array<Picture, 5> pictures{{
        {true, 240, 176, 0x020E589C, 0x020BEBEC},
        {false, 208, 0, 0x020E56C8, 0x020CAFA4},
        {false, 112, 40, 0x020E5608, 0x020BEB5C},
        {false, 112, 96, 0x020E58F0, 0x020BEACC},
        {false, 112, 152, 0x020E5794, 0x020BEA3C}
    }};

    template<class Place>
    static void place(bool hosting, Place add) {
        for (int i = strength; i <= third; ++i)
            if (hosting || i != hostMark) add(pictures[i]);
    }

    // The selection lives at save+0x1B18. A change of result alone does
    // not reset a highlighted sprite to its original template.
    template<class Word>
    static void update(sprites::Sprite& s, Kind kind, bool open, int result, int selection, int signal, Word word) {
        if (!wireless::stays(s, open)) return;
        constexpr uint32_t chosen[] = {0x020E5584, 0x020E57B8, 0x020E54C4};
        uint32_t look;
        if (kind == strength) look = word(0x020DA338 + 4 * signal);
        else if (kind == hostMark && result == 0) look = 0x020E55FC;
        else if (kind >= first && result == 1 && selection == kind - first) look = chosen[kind - first];
        else return;
        list_screen::show(s, look, word);
    }
};

} // namespace spectrobes
