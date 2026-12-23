// What the screen with the player's belongings shows (ASUE, overlay 7): its sprites (020963EC, 02095D50) and their
// callbacks (02096B54 to 02098098), the list (0209A37C), the page of the team (02099C5C), numbers, texts, files and
// models. What the player can do there is in item_screen.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "list_pictures.hpp"
#include "../shop/shop_rooms.hpp"

namespace spectrobes {

struct ItemPictures {
    using Sprite = sprites::Sprite;
    enum List : uint8_t { items, equipment, fossils, minerals };
    enum Pen : uint8_t { barHeld = 2, upHeld, downHeld, tabHeld, entryHeld, backHeld };

    // What the callbacks see and change
    struct View {
        struct Member {
            bool present = false;
            uint16_t health = 0, maximum = 0;
        };
        struct Healed {
            int frames = 0, points = 0;
        };
        int list = 0, step = 0, pen = 0;
        int selected = -1, count = 0, quality = 0, customPart = 0;  // the entry with the bubble
        bool leavesField = false, heals = false;                    // what the item does
        int bubbleX = 0, bubbleY = 0;
        int barAt = 0, scroll = 0, tab = 0, tabDelay = 0, fossilCount = 0;
        bool yes = false;
        std::array<Member, 8> team{};    // the player first
        std::array<int, 8> sparkle{};    // 1 starts, 2 runs
        std::array<Healed, 8> healed{};
        std::array<bool, 99> parts{};    // the fossils with a custom part
        bool pressed = false;
        int x = 0, y = 0;                // the pen
    };
    static constexpr std::array<int, 4> limits{136, 328, 808, 472};  // 020D6628
    static constexpr std::array<int, 4> places{30, 46, 99, 64};      // 020D66D8

    // 02096FE8. The tab in front is lowered by 16 pixels. Both lists of a pair have the same tabs.
    template <class Word> static void tabLook(Sprite& s, bool front, int list, Word&& word) {
        list_screen::show(s, word(0x020E31C4 + 8 * (s.data + (list >= fossils ? 2 : 0)) + 4 * front), word);
    }
    // 02096F74, when it appears
    template <class Word> static void placeTab(Sprite& s, const View& v, Word&& word) {
        const bool front = int(s.data) == v.tab;
        list_screen::move(s, int(s.data) * 24, front ? 0 : -16);
        tabLook(s, front, v.list, word);
    }

    // `turned` runs when another list comes up, and `scrolled` after the list has moved. Both redraw it.
    template <class Word, class Event> static void update(uint32_t callback, Sprite& s, View& v, Word&& word, Event&& event) {
        const int data = int(s.data);
        const auto digit = [&](int value, uint32_t looks) { list_screen::showDigit(s, value, data, looks, word); };  // 020976F0, 02097964, 02097BA4
        const auto bubble = [&](int dx, int dy) {
            if (v.pen == entryHeld) list_screen::move(s, v.bubbleX + dx, v.bubbleY + dy);
            else list_screen::hide(s);
        };
        const auto arrow = [&](Pen pen, const list_screen::Arrow& a) { list_screen::updateArrow(s, a, v.pen == pen && v.pressed, v.scroll, limits[unsigned(v.list)], word, event); };
        const int limit = limits[unsigned(v.list)];
        switch (callback) {
        case 0x02096B54:  // the circles at the top: throw a fossil away, or use an item
            if (v.list != fossils) return list_screen::hide(s);
            return list_screen::show(s, v.step ? 0x020E3090 : 0x020E30CC, word);
        case 0x02096BE8:
            if (v.list != items) return list_screen::hide(s);
            return list_screen::show(s, v.step ? 0x020E2CA0 : 0x020E2C7C, word);
        case 0x02096C7C:  // the title drops in again for another list
            if (data != v.list) s.data = uint32_t(v.list), list_screen::restart(s, word);
            return;
        case 0x02096CB4: return updateTab(s, v, word, event);
        case 0x02097130: return arrow(downHeld, {0x020E2DCC, 0x020E2B80, false});
        case 0x02097248: return arrow(upHeld, {0x020E2BA4, 0x020E2E14, true});
        case 0x020973A0: return list_screen::updateBar(s, {245, 45, 111, 0x020E2EB0, 0x020E3108}, v.pen == barHeld, v.y, true, v.barAt, v.scroll, limit, word, event);
        case 0x02097500: {  // the mark of a fossil with a custom part in the list
            const int entry = v.scroll / 48 * 5 + data;
            if (v.list != fossils || entry >= places[fossils] || entry == v.selected || !v.parts[unsigned(entry)]) return list_screen::hide(s);
            return list_screen::move(s, entry % 5 * 48 + 36, entry / 5 * 48 + 42 - v.scroll);
        }
        case 0x020975F4: return bubble(0, 0);
        case 0x02097634: return bubble(0, 20);
        case 0x02097678: return v.list == fossils && v.customPart ? bubble(20, -28) : list_screen::hide(s);
        case 0x020976F0:
            if (v.pen != entryHeld) return list_screen::hide(s);
            list_screen::move(s, v.bubbleX - 15 - 4 * data, v.bubbleY - 25);
            return digit(std::min(v.count, 99), 0x020E31E4);
        case 0x02097810:  // what the pen drags
            if (v.pen == entryHeld && !v.step) list_screen::move(s, v.x, v.y);
            else if (!v.step) list_screen::hide(s);
            return;
        case 0x02097870: if (v.step != 1 && v.step != 2) list_screen::hide(s); return;
        case 0x0209789C:  // the cursor of the question
            if (v.step == 1) list_screen::move(s, v.yes ? 44 : 148, 172);
            else list_screen::hide(s);
            return;
        case 0x020978F4:
            if (v.list != fossils || v.pen != entryHeld) return list_screen::hide(s);
            return list_screen::show(s, word(0x020E2A04 + 4 * uint32_t(v.customPart)), word);
        case 0x02097964: return v.list == fossils && v.pen == entryHeld ? digit(v.quality, 0x020E320C) : list_screen::hide(s);
        case 0x02097A68: if (v.list != minerals) list_screen::hide(s); return;
        case 0x02097A8C: if (v.list != fossils || v.pen != entryHeld) list_screen::hide(s); return;
        case 0x02097AC0: if (v.list != fossils) list_screen::hide(s); return;
        case 0x02097AE4: if (v.list != equipment) list_screen::hide(s); return;
        case 0x02097B08: if (v.list != items || v.pen != entryHeld || (!v.heals && !v.leavesField)) list_screen::hide(s); return;
        case 0x02097B5C: if (v.pen == backHeld) list_screen::show(s, 0x020E2F1C, word); return;
        case 0x02097BA4: return v.list == fossils ? digit(v.fossilCount, 0x020E320C) : list_screen::hide(s);
        case 0x02097C94: {  // health on 80 pixels
            const auto& m = v.team[unsigned(data)];
            if (v.pen == entryHeld || v.list != items || !m.present) return list_screen::hide(s);
            const int length = m.health * 80 / m.maximum;
            return length > 0 ? list_screen::show(s, word(0x020E385C + 4 * uint32_t(std::min(length, 80))), word) : list_screen::hide(s);
        }
        case 0x02097DDC:
            if (v.list != items || v.pen == entryHeld || (data && (!v.team[unsigned(data)].present || !v.team[unsigned(data)].health))) list_screen::hide(s);
            return;
        case 0x02097E58: {  // sparkles over a member that got health, until the end of their script
            int& state = v.sparkle[unsigned(data)];
            if (v.list != items || v.pen == entryHeld || state <= 0) return list_screen::hide(s);
            if (state == 1) list_screen::restart(s, word), ++state;
            else if (state == 2 && s.script == word(s.active + 8) + 104) state = 0;
            return;
        }
        case 0x02097F34: {  // the points fly up: ones, tens, hundreds, and the pictures on both sides. The last one counts.
            const int part = data >> 3;
            auto& h = v.healed[unsigned(data & 7)];
            if (v.list != items || v.pen == entryHeld || h.frames <= 0) return list_screen::hide(s);
            if (h.frames == 60) {
                constexpr int powers[]{1, 10, 100};
                if (part < 3) s.active = word(0x020D72A8 + 4 * uint32_t(h.points / powers[part] % 10));
                list_screen::restart(s, word);
            }
            if (part == 4) --h.frames;
            return;
        }
        case 0x02098098: if (v.list != equipment && v.pen != entryHeld) list_screen::hide(s); return;
        }
    }

    struct Record {
        bool lower;
        int16_t x, y;
        uint32_t look, update, data = 0;
    };
    static constexpr uint32_t resting = 0x0201D2F4;  // no callback of its own
    static std::vector<Record> sprites(int list, int barAt) {
        std::vector<Record> all{{false, 72, 0, 0x020E3078, list >= fossils ? resting : 0x02098098}};
        if (list < fossils) {  // 020963EC, with eight places for the team
            all.push_back({false, 0, 144, 0x020E3180, 0x02098098});
            for (unsigned i = 0; i < 8; ++i) {
                const int16_t x = int16_t(i % 2 * 128), y = int16_t(i / 2 * 48);
                const auto add = [&](int dx, int dy, uint32_t look, uint32_t update, uint32_t data) {
                    all.push_back({false, int16_t(x + dx), int16_t(y + dy), look, update, data});
                };
                add(96, 4, 0x020E3018, 0x02097F34, i + 16), add(104, 4, 0x020E3018, 0x02097F34, i + 8), add(112, 4, 0x020E3018, 0x02097F34, i);
                add(120, 4, 0x020E30D8, 0x02097F34, i + 24), add(88, 8, 0x020E315C, 0x02097F34, i + 32);
                add(8, 8, 0x020E3060, 0x02097E58, i), add(44, 20, 0x020E3054, 0x02097DDC, i), add(42, 32, 0x020E3168, 0x02097C94, i);
            }
            all.push_back({false, 0, 24, 0x020E2C4C, 0x02097AE4});
        } else {  // 02095D50
            all.insert(all.end(), {{false, 218, 6, 0x020E2BD4, 0x02097BA4, 0}, {false, 210, 6, 0x020E2BD4, 0x02097BA4, 1}, {false, 202, 6, 0x020E2BD4, 0x02097BA4, 2},
                {false, 223, 5, 0x020E2BBC, 0x02097AC0}, {false, 234, 22, 0x020E300C, 0x02097AC0}, {false, 242, 22, 0x020E300C, 0x02097AC0},
                {false, 200, 60, 0x020E2FA0, 0x02097AC0}, {false, 232, 60, 0x020E2BD4, 0x02097964, 0}, {false, 224, 60, 0x020E2BD4, 0x02097964, 1},
                {false, 200, 104, 0x020E2AF0, 0x02097AC0}, {false, 218, 104, 0x020E2F70, 0x020978F4}, {false, 192, 40, 0x020E2BEC, 0x02097AC0},
                {false, 0, 24, 0x020E2C4C, 0x02097A68}, {false, 0, 144, 0x020E3180, 0x02097A68}});
        }
        const bool findings = list >= fossils;
        all.insert(all.end(), {{true, 148, 172, 0x020E2ACC, 0x0209789C}, {true, 0, 140, 0x020E3048, 0x02097870}, {true, 128, 80, 0x020E2DC0, 0x02097810}});
        if (findings) all.insert(all.end(), {{true, 130, 0, 0x020E30CC, 0x02096B54}, {true, 130, 0, 0x020E2B68, 0x02097A8C}});
        else all.insert(all.end(), {{true, 66, 0, 0x020E2C7C, 0x02096BE8}, {true, 66, 0, 0x020E2B68, 0x02097B08}});
        all.insert(all.end(), {{true, 192, -8, 0x020E2EC8, 0x02097B5C}, {true, 192, 0, 0x020E2FB8, resting}, {true, 168, 20, 0x020E30F0, 0x02096C7C, uint32_t(list)},
            {true, 245, int16_t(barAt + 45), 0x020E2EB0, 0x020973A0}, {true, 240, 30, 0x020E2BA4, 0x02097248}, {true, 240, 177, 0x020E2DCC, 0x02097130},
            {true, 0, 0, findings ? 0x020E2D18u : 0x020E2B08u, 0x02096CB4, 0}, {true, 0, 0, findings ? 0x020E2D00u : 0x020E2C04u, 0x02096CB4, 1},
            {true, 128, 80, 0x020E2F4C, 0x020976F0, 0}, {true, 128, 80, 0x020E2F4C, 0x020976F0, 1}, {true, 128, 80, 0x020E2B8C, 0x02097678},
            {true, 128, 80, 0x020E2E44, 0x02097634}, {true, 128, 80, 0x020E2F94, 0x020975F4}});
        if (findings) for (uint32_t i = 0; i < 20; ++i) all.push_back({true, 128, 80, 0x020E2B8C, 0x02097500, i});
        return all;
    }

    // 0209A37C
    static constexpr list_screen::Patterns patterns{0x020E37FC, 0x020E31AC, 0x020E37B4};
    // The palette of an entry's frame: fossils are filled or empty, all others have a color for their kind (02022D14,
    // 02022CA0).
    static constexpr int palette(int list, int entry, int fossilCount, int kind) {
        return list == fossils ? (entry < fossilCount ? 10 : 11) : (kind + 10) & 15;
    }

    // 02099C5C. The team: two in a row, each with a portrait of 16 tiles, a name, and health in the color of its element.
    struct Card {
        int column, line, portrait, name, palette;
    };
    static constexpr std::array<uint16_t, 8> names{0x140, 0x146, 0x14C, 0x152, 0x158, 0x160, 0x166, 0x16C};  // 020D7010
    static constexpr int faintedPalette = 12;
    static Card card(int member, const View::Member& m, int element) {
        return {member % 2 * 16, member / 2 * 6, 384 + 16 * member, names[unsigned(member)], m.present && m.health ? (element & 7) + 8 : faintedPalette};
    }
    // 0209A038. Three digits that end at `column`. 02099C5C puts health at +10 and its maximum at +14, on the fourth line.
    static std::array<uint16_t, 3> health(int value) {
        std::array<uint16_t, 3> tiles{};
        for (int i = 2; i >= 0 && (value || i == 2); --i, value /= 10) tiles[unsigned(i)] = uint16_t(0x5173 + value % 10);
        return tiles;
    }

    // 0209B034 and 0209AFE8. The traits of a mineral, or question marks if the player does not know them (0x7FFF)
    static std::vector<uint16_t> trait(int value) {
        if (value == 0x7FFF) return {21, 22, 23};
        std::vector<uint16_t> tiles(4);
        const bool negative = value < 0;
        if (negative) value = -value;
        int i = 3;
        do tiles[unsigned(i--)] = uint16_t(value % 10 + 1), value /= 10;
        while (value && i);
        if (negative) tiles[unsigned(i)] = 12;
        return tiles;
    }

    using Panel = list_screen::Panel;
    static constexpr Panel title{9, 480, 1, 8, 17, 2, 0, 0};       // 0209ADE0, messages 0x441 to 0x444
    static constexpr Panel question{8, 512, 6, 26, 0, 0, 4, 0};    // 0209B23C, cleared by 0209B114
    static constexpr Panel description{5, 32, 6, 24, 0, 0, 0, 4};  // 0209B748, cleared by 0209B628
    static constexpr Panel name{5, 224, 3, 12, 0, 0, 0, 6};        // 0209BA1C, cleared by 0209B978
    static constexpr Panel bubble{13, 0x12E, 1, 8, 0, 2, 0, 0};    // 0209BA1C
    // 0209B3A8. The two answers are centered on these places.
    static constexpr std::array<int, 2> answers{52, 156};
    static constexpr int answerLine = 28;

    // Files of the pages on the upper screen (0209860C, 02098518, 02098404, 02098310): palettes, the tiles of
    // layer 6, and the maps of the layers 15, 16 and 17
    static constexpr std::array<std::array<int, 5>, 4> files{{{0x6C7, 0x6BF, 0x6D4, 0x6CF, 0x6CC}, {0x6C8, 0x6C0, 0x6D3, 0x6D0, 0x6CD},
        {0x6C9, 0x6C1, 0x6D4, 0x6D1, 0x6CE}, {0x6C8, 0x6C0, 0x6D3, 0x6D0, 0x6CD}}};
    // 020980C8. The rest goes to the slots for backgrounds: palettes to 1 and tiles to 12, which the page of the items
    // has for itself (also 02096CB4 and 02099AAC), and what all pages share
    static constexpr std::array<int, 2> lowerFiles(int list) { return list == items ? std::array<int, 2>{0x6C5, 0x6BC} : std::array<int, 2>{0x6C6, 0x6BB}; }
    struct Shared {
        int number, slot;
    };
    static constexpr std::array<Shared, 7> sharedFiles{{{0x6C2, 5}, {0x6C4, 2}, {0x6BE, 8}, {0x6CA, 18}, {0x6CB, 19}, {0x6C3, 3}, {0x6BD, 13}}};

    // 0209C510. The model of the selected entry. It turns by 100 in each frame (02098BB0).
    static constexpr int32_t modelSize = 8192, clipSpeed = 2048;
    static constexpr uint16_t turning = 100;
    static constexpr shops::Rooms::Model model(int list, int id) {
        if (list == items) return shops::Rooms::item(id - 47);
        if (list == fossils) return {0x45F + (id ? id - 501 : 22), 0x449 + (id ? id - 501 : 22)};
        return shops::Rooms::mineral(id);
    }
    // 0209BFEC with 0209C22C. The player with the equipment on: a suit, and one of the other pieces. An entry of the
    // list replaces the piece of its kind (020A6EC8 to 020A6CFC).
    static constexpr Vector3 playerPlace{0, -0x14000, 0};
    struct Worn {
        shops::Rooms::Model model;
        uint32_t clips, bones;  // where four of each are
    };
    template <class Half, class Word> static Worn worn(int kind, int look, Half&& half, Word&& word) {
        if (kind == 3) return {shops::Rooms::pieceOf(3, look, half, word), 0x020813D0, 0x020813F0};
        constexpr uint32_t tables[]{0x02077600, 0x020775F4, 0x0207760C};
        const uint32_t row = word(tables[kind] + 4 * uint32_t(look));
        return {shops::Rooms::pieceOf(kind, look, half, word), row + 16, row + 48};
    }

private:
    // 02096CB4
    template <class Word, class Event> static void updateTab(Sprite& s, View& v, Word&& word, Event&& event) {
        const int tab = int(s.data);
        if (v.pen == tabHeld && !v.tabDelay && v.x >= tab * 24 && v.x < (tab + 1) * 24 && v.y < 32 && v.tab != tab) {
            v.tab = tab, v.tabDelay = 8;
            v.list ^= 1;
            v.scroll = v.barAt = 0;
            event.turned();
            event.sound(1);
        }
        if (v.tabDelay <= 0) return;
        const bool front = tab == v.tab;
        tabLook(s, front, v.list, word);
        list_screen::slideTab(s, front, v.tabDelay);
    }
};

} // namespace spectrobes
