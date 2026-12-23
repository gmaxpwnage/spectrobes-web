// What the list of the stored Spectrobes and of the custom parts shows (ASUE, overlay 7): the sprites (0209CDA0) and
// their callbacks (0209D8D8 to 0209E85C), files (0209E8A4 to 0209FCE4), the list (020A0590), numbers (020A0AA8), texts
// (020A0CBC to 020A18C4) and models (020A1E0C). What the player can do there is in spectrobe_list.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../items/list_pictures.hpp"

namespace spectrobes {

struct SpectrobeListPictures {
    using Sprite = sprites::Sprite;
    enum Purpose : uint8_t { view, release, parts };
    enum Pen : uint8_t { barHeld = 2, upHeld, downHeld, tabHeld, entryHeld, backHeld };

    // What the callbacks see and change
    struct View {
        int purpose = 0, step = 0, pen = 0, order = 0;
        int selected = -1, count = 0;
        int species = 0, number = 0, partKind = 0;       // of the selected entry
        std::array<int8_t, 4> ratings{};                 // -2 to 2
        uint16_t traits = 0;                             // of its species (+78): element, form and more
        int bubbleX = 0, bubbleY = 0, barAt = 0, scroll = 0, limit = 1, tabDelay = 0;
        bool yes = false;
        std::array<uint8_t, 100> partKinds{};            // of all entries, if they are parts
        bool pressed = false, held = false, shoulder = false;
        int x = 0, y = 0;                                // the pen
        constexpr int element() const { return traits & 7; }
        constexpr int form() const { return traits >> 3 & 15; }  // 0 for a child
        constexpr int family() const { return traits >> 7 & 15; }
        constexpr int talents() const { return traits >> 11; }   // one bit for each of a child's marks
    };

    // 0209DA38
    template <class Word> static void placeTab(Sprite& s, const View& v, Word&& word) {
        const bool front = int(s.data) == v.order;
        s.y = list_screen::tabPlace(front);
        s.active = tabLook(int(s.data), front, word);
        list_screen::restart(s, word);
    }

    template <class Word, class Event> static void update(uint32_t callback, Sprite& s, View& v, Word&& word, Event&& event) {
        using namespace list_screen;
        const int data = int(s.data);
        const bool chosen = v.pen == entryHeld;
        const auto bubble = [&](int dx, int dy) {
            if (chosen) move(s, v.bubbleX + dx, v.bubbleY + dy);
            else hide(s);
        };
        const auto mark = [&](int kind) {  // the kind of a part in the list. Marks without use wait outside.
            const int entry = v.scroll / 48 * 5 + data;
            if (entry == v.selected || entry >= v.count || v.partKinds[unsigned(entry)] != kind) return move(s, -100, -100);
            return move(s, entry % 5 * 48 + 8, entry / 5 * 48 + 42 - v.scroll);
        };
        switch (callback) {
        case 0x0209D8DC: case 0x0209E800: if (!chosen) hide(s); return;
        case 0x0209D900: return updateTab(s, v, word, event);
        case 0x0209DAAC: return updateArrow(s, {0x020E3D30, 0x020E3A0C, false}, v.pen == downHeld && v.pressed, v.scroll, v.limit, word, event);
        case 0x0209DBB8: return updateArrow(s, {0x020E3A90, 0x020E3A84, true}, v.pen == upHeld && v.pressed, v.scroll, v.limit, word, event);
        case 0x0209DD08:
            return updateBar(s, {246, 48, 110, 0x020E3C10, 0x020E3AB4}, v.pen == barHeld, v.y, v.pen == 1 || v.pen == upHeld || v.pen == downHeld, v.barAt,
                v.scroll, v.limit, word, event);
        case 0x0209DE68: return mark(2);
        case 0x0209DF58: return mark(1);
        case 0x0209E048: return mark(0);
        case 0x0209E138: return bubble(0, 0);
        case 0x0209E220: return bubble(0, 20);
        case 0x0209E17C:
            if (!chosen) return hide(s);
            move(s, v.bubbleX - 26, v.bubbleY - 27);
            return show(s, word(0x020E3BC8 + 4 * uint32_t(v.partKind)), word);
        case 0x0209E268:  // the level, or how many of the part
            if (!chosen) return hide(s);
            move(s, v.bubbleX + (v.purpose == parts ? 23 : -15) - 4 * data, v.bubbleY - 26);
            return showDigit(s, v.number, data, 0x020E3DE4, word);
        case 0x0209E3DC:  // what the pen drags
            if (chosen && !v.step) {
                if (v.held) move(s, v.x, v.y);
            } else if (!v.step) {
                hide(s);
            }
            return;
        case 0x0209E448: if (!v.step) hide(s); return;
        case 0x0209E46C:  // the cursor of the question
            if (v.step == 1) move(s, v.yes ? 48 : 160, 172);
            else hide(s);
            return;
        case 0x0209E4C4: {  // the ratings of a grown form
            const int rating = v.ratings[unsigned(data)];
            if (!chosen || !v.form() || !rating || rating < -2 || rating > 2) return hide(s);
            const uint32_t look = word(0x020E3D78 + 4 * uint32_t(rating + 2));
            if (s.active == look) return;
            s.y = int32_t(word(0x020D8408 + 4 * uint32_t(rating + 2)));
            return show(s, look, word);
        }
        case 0x0209E5C4: if (!chosen || !v.form()) hide(s); return;
        case 0x0209E60C: if (!chosen || v.form()) hide(s); return;
        case 0x0209E654: return chosen && !v.form() ? show(s, word(0x020E3DBC + 4 * uint32_t(v.family())), word) : hide(s);
        case 0x0209E6DC: if (!chosen || v.form() || !(v.talents() & data)) hide(s); return;
        case 0x0209E73C: return chosen ? show(s, word(0x020E3D58 + 4 * uint32_t(v.element())), word) : hide(s);
        case 0x0209E7A8: if (!chosen || !v.shoulder || v.species < 101) hide(s); return;  // details while L or R is down
        case 0x0209E824:  // the title drops in again for another order
            if (data != v.order) s.data = uint32_t(v.order), restart(s, word);
            return;
        case 0x0209E85C: if (v.pen == backHeld) show(s, 0x020E3A30, word); return;
        }
    }

    struct Record {
        bool lower;
        int16_t x, y;
        uint32_t look, update, data = 0;
    };
    static constexpr uint32_t resting = 0x0201D2F4;  // no callback of its own
    static std::vector<Record> sprites(int purpose) {
        std::vector<Record> all;
        if (purpose != parts) all = {{false, 0, 128, 0x020E3ACC, 0x0209E7A8}, {false, 0, 128, 0x020E3AD8, 0x0209E7A8}, {false, 12, 12, 0x020E3BF8, 0x0209E800},
            {false, 212, 18, 0x020E3B5C, 0x0209E5C4}, {false, 96, 42, 0x020E3C04, 0x0209E73C}, {false, 217, 40, 0x020E3CA0, 0x0209E6DC, 8},
            {false, 200, 56, 0x020E3BA4, 0x0209E6DC, 4}, {false, 234, 56, 0x020E3C04, 0x0209E6DC, 2}, {false, 217, 72, 0x020E3C58, 0x0209E6DC, 16},
            {false, 219, 8, 0x020E3B2C, 0x0209E654}, {false, 231, 25, 0x020E3AE4, 0x0209E60C}, {false, 188, 74, 0x020E3C28, 0x0209E4C4, 0},
            {false, 204, 74, 0x020E3C28, 0x0209E4C4, 1}, {false, 220, 74, 0x020E3C28, 0x0209E4C4, 2}, {false, 236, 74, 0x020E3C28, 0x0209E4C4, 3}};
        else all = {{false, 4, 140, 0x020E3BF8, 0x0209E800}};
        all.insert(all.end(), {{true, 160, 28, 0x020E3AA8, 0x0209E46C}, {true, 0, 140, 0x020E3AF0, 0x0209E448}, {true, 128, 80, 0x020E3C7C, 0x0209E3DC}});
        constexpr uint32_t tabs[]{0x020E3C4C, 0x020E3D24, 0x020E3B38, 0x020E3BEC};
        for (uint32_t i = 0; i < 4; ++i) {  // parts have only one order
            if (purpose == parts) all.push_back({true, int16_t(24 * i), 0, 0x020E3CC4, resting});
            else all.push_back({true, int16_t(24 * i), 0, tabs[i], 0x0209D900, i});
        }
        if (purpose != parts) all.insert(all.end(), {{true, 129, 17, 0x020E3A18, 0x0209D8DC}, {true, 113, 1, purpose == view ? 0x020E3BD4u : 0x020E3B8Cu, 0x0209D8D8}});
        all.insert(all.end(), {{true, 208, -8, 0x020E3A3C, 0x0209E85C}, {true, 168, 0, 0x020E3CD0, resting}, {true, 168, 20, 0x020E3B08, 0x0209E824},
            {true, 246, 48, 0x020E3C10, 0x0209DD08}, {true, 246, 38, 0x020E3A90, 0x0209DBB8}, {true, 246, 182, 0x020E3D30, 0x0209DAAC},
            {true, 0, 0, 0x020E3A00, 0x0209E268, 0}, {true, 0, 0, 0x020E3A00, 0x0209E268, 1}, {true, 0, 0, 0x020E3A00, 0x0209E268, 2}});
        if (purpose != parts) {
            all.insert(all.end(), {{true, 128, 80, 0x020E3C64, 0x0209E220}, {true, 128, 80, 0x020E3BB0, 0x0209E138}});
            return all;
        }
        all.insert(all.end(), {{true, 128, 80, 0x020E3B98, 0x0209E220}, {true, 0, 0, 0x020E3CDC, 0x0209E17C}, {true, 128, 80, 0x020E3A24, 0x0209E138}});
        constexpr std::array<std::array<uint32_t, 2>, 3> marks{{{0x020E3CDC, 0x0209E048}, {0x020E3CF4, 0x0209DF58}, {0x020E3D0C, 0x0209DE68}}};
        for (const auto& m : marks) for (uint32_t i = 0; i < 20; ++i) all.push_back({true, 0, 0, m[0], m[1], i});
        return all;
    }

    // 020A0590 with 020A0A24. Frames have the color of the element.
    static constexpr list_screen::Patterns patterns{0x020E43D4, 0x020E3DA4, 0x020E438C};
    static constexpr int palette(bool filled, int element) { return filled ? (element + 11) & 15 : 15; }

    // Files for the upper screen: palettes, two sets of tiles for layer 5, the second from tile 576, and the
    // maps of the layers 15 to 17. A grown form has another page than a child (0209FBC0, 0209FCE4).
    static constexpr std::array<int, 6> pageFiles(bool grown) {
        return grown ? std::array<int, 6>{0x6DF, 0x6D7, 0x6DA, 0x6EA, 0x6E7, 0x6E4} : std::array<int, 6>{0x6E1, 0x6D8, 0x6DB, 0x6EC, 0x6E9, 0x6E6};
    }
    static constexpr int marksFile = 0x6D9, marksTile = 160;  // also on layer 5
    struct File {
        int number, slot;
    };
    static constexpr std::array<File, 5> partFiles{{{0x6E0, 0}, {0x6DC, 5}, {0x6EB, 15}, {0x6E8, 16}, {0x6E5, 17}}};
    static constexpr std::array<File, 8> sharedFiles{{{0x6DE, 1}, {0x6D5, 12}, {0x6E3, 2}, {0x6DD, 8}, {0x6ED, 18}, {0x6EE, 19}, {0x6E2, 3}, {0x6D6, 13}}};

    // Texts
    using Panel = list_screen::Panel;
    static constexpr Panel title{8, 672, 1, 8, 17, 2, 0, 0};       // 0209E8A4, message 0x43F or, for parts, 0x440
    static constexpr Panel question{8, 480, 6, 28, 0, 0, 4, 0};    // 020A0DE4, 020A0F50; cleared by 020A0CBC
    static constexpr std::array<int, 2> answers{56, 168};          // the middle of the messages 0x4CC and 0x4CD
    static constexpr int answerLine = 28;
    static constexpr Panel bubbleText{13, 0xF8, 1, 8, 0, 2, 0, 0};    // 020A16CC, the name of a part
    static constexpr Panel partName{5, 736, 2, 12, 0, 0, 2, 2}, partOwner{5, 800, 2, 12, 0, 0, 2, 2};
    static constexpr Panel bubbleName{13, 0x100, 1, 6, 0, 2, 0, 0};   // 020A18C4, the name of a Spectrobe
    static constexpr Panel name{5, 13, 1, 6, 0, 2, 0, 0}, species{5, 19, 1, 8, 17, 2, 0, 0}, part{5, 27, 1, 8, 17, 2, 0, 0}, friendName{5, 35, 1, 6, 0, 2, 0, 0};
    // 020A11C8. The description is a text of 24 by 8 tiles on three sprites, each a block of tiles of layer 12.
    static constexpr int descriptionLines = 8, descriptionColumns = 24;
    static constexpr int descriptionTile(int line, int block) { return 0x1D8 + 64 * block + 8 * line; }
    // 020A1B2C. The portrait of the selected entry in four strips, for the bubble and for the upper screen
    static constexpr int bubblePortrait(int strip) { return 0xE4 - 4 * strip; }   // layer 13
    static constexpr int pagePortrait(int strip) { return 0x14A - 4 * strip; }    // layer 12

    // 020A0AA8 and 020A0BDC. Numbers on the map of layer 15, blank in front, up to three digits
    struct Number {
        int value, digits, style, column, line;
    };
    static constexpr int large = 149, small = 2;
    template <class Record> static std::vector<Number> numbers(const Record& r, int first, int second) {
        std::vector<Number> all{{r.level, 3, large, 10, 4}, {r.health, 3, small, 3, 12}, {r.maximum, 3, small, 7, 12}, {r.attack, 3, small, 5, 15}, {r.defense, 3, small, 5, 18}};
        if (r.species >= 101) all.insert(all.end(), {{first, 1, small, 27, 16}, {second, 1, small, 27, 19}});
        return all;
    }
    template <class Put> static void draw(const Number& n, Put&& put) {
        int value = n.value < 0 ? -n.value : n.value;
        for (int i = 0; i < n.digits; ++i, value /= 10) put(n.column - i, n.line, uint16_t(0xA000 + n.style + (value || !i ? value % 10 : 10)));
    }

    // 020A1E0C with 020A1FDC. The body and up to four models of its custom part, or of a part alone, which has its
    // own places for the bones and stands higher. `row` is 02022EAC.
    struct Model {
        uint32_t row, bones;  // files at +0 and +2 + 2 * color, clips at +16
        int32_t y;
    };
    static constexpr int32_t clipSpeed = 2048;
    static constexpr uint16_t turning = 100;
    template <class Word> static std::vector<Model> models(int purpose, uint32_t row, int part, Word&& word) {
        std::vector<Model> all;
        if (purpose != parts) all.push_back({row, row + 48, -0xF000});
        for (uint32_t i = 0; i < 4; ++i)
            if (const uint32_t m = word(row + 152 + 16 * uint32_t(part) + 4 * i)) all.push_back({m, m + (purpose == parts ? 80 : 48), purpose == parts ? 0 : -0xF000});
        return all;
    }

private:
    template <class Word> static uint32_t tabLook(int tab, bool front, Word&& word) { return word((front ? 0x020E3D48 : 0x020E3D68) + 4 * uint32_t(tab)); }
    // 0209D900. A tab can be touched at any height once the pen went down on one.
    template <class Word, class Event> static void updateTab(Sprite& s, View& v, Word&& word, Event&& event) {
        const int tab = int(s.data);
        if (v.pen == tabHeld && !v.tabDelay && tab == v.x / 24 && tab != v.order) {
            v.tabDelay = 8;
            v.order = tab;
            event.turned();
            event.sound(1);
        }
        if (v.tabDelay <= 0) return;
        const bool front = tab == v.order;
        list_screen::show(s, tabLook(tab, front, word), word);
        list_screen::slideTab(s, front, v.tabDelay);
    }
};

} // namespace spectrobes
