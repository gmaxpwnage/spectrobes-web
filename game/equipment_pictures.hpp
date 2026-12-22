// What the equipment screen shows (ASUE, overlay 7): the sprites (020A28F8) and their callbacks (020A301C to 020A3E2C),
// files (020A3E50, 020A4AD0, 020A4CEC), tabs (020A33CC), the list (020A536C), texts and numbers (020A5A10 to
// 020A64A8) and models (020A66DC). What the player can do there is in equipment_screen.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "equipment_model.hpp"
#include "list_pictures.hpp"

namespace spectrobes {

struct EquipmentPictures {
    using Sprite = sprites::Sprite;
    enum Slot : uint8_t { guard, firstWeapon, secondWeapon, armor, item, ultimate };
    enum Pen : uint8_t { barHeld = 2, upHeld, downHeld, tabHeld, entryHeld, backHeld };

    // What the callbacks see and change
    struct View {
        int slot = 0, step = 0, pen = 0, tab = 0;
        int worn = -1, selected = -1, count = 0;  // places in the list; how many the player has of the selected one
        bool ultimates = false;                   // The sixth tab is there.
        int bubbleX = 0, bubbleY = 0, barAt = 0, scroll = 0, limit = 1, tabDelay = 0;
        int changed = 0;                          // frames since something new was put on, from 60 down
        bool moved = false;                       // The mark on the upper screen goes to another slot.
        int signal = 0;                           // 0204CA74, if other players are connected
        bool pressed = false;
        int x = 0, y = 0;                         // the pen
    };
    // 020D8FFC. Only the armor needs more than one page. The others have neither a bar nor arrows.
    static constexpr int limit(int slot) { return slot == armor ? 40 : -56; }

    // 020A3318
    template <class Word> static void placeTab(Sprite& s, const View& v, Word&& word) {
        const int tab = int(s.data);
        list_screen::move(s, tab * 24, 0);
        s.y = list_screen::tabPlace(tab == v.tab);
        list_screen::show(s, tabLook(tab, tab == v.tab, word), word);
    }

    template <class Word, class Event> static void update(uint32_t callback, Sprite& s, View& v, Word&& word, Event&& event) {
        using namespace list_screen;
        const int data = int(s.data);
        const bool chosen = v.pen == entryHeld;
        const auto bubble = [&](int dx, int dy) {
            if (chosen) move(s, v.bubbleX + dx, v.bubbleY + dy);
            else hide(s);
        };
        switch (callback) {
        case 0x020A301C:  // the title drops in again for another slot
            if (data != v.slot) s.data = uint32_t(v.slot), restart(s, word);
            return;
        case 0x020A3054: if (v.pen == backHeld) show(s, 0x020E45F4, word); return;
        case 0x020A309C: case 0x020A3E2C: if (!chosen) hide(s); return;
        case 0x020A30C0:  // the place to drop an entry shines for a second
            if (s.active == 0x020E4714 && v.changed) show(s, 0x020E448C, word);
            else if (s.active == 0x020E448C && !--v.changed) show(s, 0x020E4714, word);
            return;
        case 0x020A3150: return updateTab(s, v, word, event);
        case 0x020A34C8:
            if (v.limit < 0) return hide(s);
            return updateArrow(s, {0x020E44F8, 0x020E4540, false}, v.pen == downHeld && v.pressed, v.scroll, v.limit, word, event);
        case 0x020A35EC:
            if (v.limit < 0) return hide(s);
            return updateArrow(s, {0x020E4534, 0x020E4528, true}, v.pen == upHeld && v.pressed, v.scroll, v.limit, word, event);
        case 0x020A376C:
            if (v.limit < 0) return hide(s);
            return updateBar(s, {245, 45, 111, 0x020E45A0, 0x020E4600}, v.pen == barHeld, v.y, true, v.barAt, v.scroll, v.limit, word, event);
        case 0x020A38D4: return chosen ? show(s, word(0x020D8EE8 + 4 * uint32_t(v.signal)), word) : hide(s);
        case 0x020A395C: return chosen ? hide(s) : show(s, word(0x020D8E18 + 4 * uint32_t(v.signal)), word);
        case 0x020A39E4:  // the mark of what the player has on, in the list and
            if (v.worn < 0 || v.selected == v.worn) return hide(s);
            return move(s, v.worn % 5 * 48 + 36, v.worn / 5 * 48 + 42 - v.scroll);
        case 0x020A3A94: return v.worn == v.selected ? bubble(20, -28) : hide(s);  // on the bubble
        case 0x020A3AF0: return bubble(0, 0);
        case 0x020A3B30: return bubble(0, 20);
        case 0x020A3B74:
            if (!chosen) return hide(s);
            bubble(-15 - 4 * data, -25);
            return showDigit(s, std::min(v.count, 99), data, 0x020E4788, word);
        case 0x020A3C98:  // what the pen drags
            if (chosen && !v.step) move(s, v.x, v.y);
            else if (v.step != 1) hide(s);
            return;
        case 0x020A3CF8: if (!chosen || v.slot >= item) hide(s); return;
        case 0x020A3D44:  // the mark of the slot on the upper screen
            if (chosen) return hide(s);
            if (!v.moved) return;
            s.x = int32_t(word(0x020D9210 + 8 * uint32_t(v.slot))), s.y = int32_t(word(0x020D9214 + 8 * uint32_t(v.slot)));
            restart(s, word);
            v.moved = false;
            return;
        case 0x020A3DD4: if (chosen || !v.ultimates) hide(s); return;
        case 0x020A3E08: if (chosen) hide(s); return;
        }
    }

    struct Record {
        bool lower;
        int16_t x, y;
        uint32_t look, update, data = 0;
    };
    // `connected`: the player came from a room for several players (020A2610).
    static std::vector<Record> sprites(bool connected, bool ultimates) {
        std::vector<Record> all;
        if (connected) all = {{false, 120, 176, 0x020E4558, 0x020A395C}, {false, 240, 176, 0x020E46A8, 0x020A38D4}};
        all.insert(all.end(), {{false, 72, 0, 0x020E4648, 0x020A3E2C}, {false, 0, 144, 0x020E4684, 0x020A3E2C}, {false, 0, 156, 0x020E4510, 0x020A3E08},
            {false, 224, 156, 0x020E451C, 0x020A3DD4}, {false, 256, 256, 0x020E454C, 0x020A3D44}, {false, 0, 24, 0x020E463C, 0x020A3CF8},
            {true, 128, 80, 0x020E4564, 0x020A3C98}, {true, 143, 0, 0x020E4714, 0x020A30C0}, {true, 143, 0, 0x020E4588, 0x020A309C},
            {true, 192, -8, 0x020E45AC, 0x020A3054}, {true, 192, 0, 0x020E4630, 0x0201D2F4}, {true, 168, 20, 0x020E4498, 0x020A301C},
            {true, 245, 45, 0x020E45A0, 0x020A376C}, {true, 240, 30, 0x020E4534, 0x020A35EC}, {true, 240, 177, 0x020E44F8, 0x020A34C8}});
        constexpr uint32_t tabs[]{0x020E45D0, 0x020E4654, 0x020E466C, 0x020E4690, 0x020E46B4, 0x020E46D8};
        for (uint32_t i = 0; i < (ultimates ? 6u : 5u); ++i) all.push_back({true, 0, 0, tabs[i], 0x020A3150, i});
        for (uint32_t i = 0; i < 2; ++i) all.push_back({true, 128, 80, 0x020E4618, 0x020A3B74, i});
        all.insert(all.end(), {{true, 0, 0, 0x020E44B0, 0x020A3A94}, {true, 128, 80, 0x020E44E0, 0x020A3B30}, {true, 128, 80, 0x020E44A4, 0x020A3AF0},
            {true, 0, 0, 0x020E44B0, 0x020A39E4}});
        return all;
    }

    // 020A33CC. Below the tabs, in the lines 2 and 3 of layer 19, are three columns each: another picture on the left of
    // the tab in front, on its right and for itself.
    template <class Word, class Half, class Put> static void drawTabs(int front, bool ultimates, Word&& word, Half&& half, Put&& put) {
        for (int tab = 0; tab < (ultimates ? 6 : 5); ++tab) {
            const uint32_t from = word(0x020E46E4 + (tab < front ? 0 : tab > front ? 4 : 8));
            for (int i = 0; i < 6; ++i) put(2 + i / 3, 3 * tab + i % 3, half(from + 2 * uint32_t(i)));
        }
    }

    // 020A536C with 020A598C. Frames have the color of the entry's kind, empty ones that of number 0.
    static constexpr list_screen::Patterns patterns{0x020E4DA8, 0x020E4738, 0x020E4D60};
    static constexpr int palette(int kind) { return (kind + 10) & 15; }

    // Files of the upper screen: palettes, the tiles of layer 5, the maps of the layers 15 to 17, palettes to slot 1 and
    // the tiles of layer 12. The page of an entry has more tiles, for layer 6.
    static constexpr std::array<int, 7> pageFiles(bool entry) {
        return entry ? std::array<int, 7>{0x6B1, 0x6AC, 0x6B6, 0x6B5, 0x6B4, 0x6AF, 0x6A8} : std::array<int, 7>{0x6B0, 0x6AA, 0x6B9, 0x6B8, 0x6B7, 0x6AE, 0x6A7};
    }
    static constexpr int moreTiles = 0x6AB;
    struct File {
        int number, slot;
    };
    static constexpr std::array<File, 5> sharedFiles{{{0x6B3, 2}, {0x6AD, 8}, {0x6BA, 19}, {0x6B2, 3}, {0x6A9, 13}}};
    struct Box {
        int layer, column, line, columns, lines;
    };
    // Items have no numbers, so these parts of their page are cleared.
    static constexpr std::array<Box, 2> cleared{{{15, 4, 6, 3, 7}, {16, 0, 4, 8, 10}}};
    // Without an Ultimate form its slot is covered with the empty corner of layer 15, and the end of the tabs is moved.
    struct Copy {
        int layer, columns, lines, toColumn, toLine, column, line;
    };
    static constexpr std::array<Copy, 2> withoutUltimate{{{15, 13, 4, 19, 20, 16, 25}, {19, 18, 5, 0, 0, 0, 25}}};
    // 020A4CEC. The pictures of the item and of the Ultimate form in use, layer 12
    static constexpr int itemTile = 0, ultimateTile = 0x10;

    // Texts
    using Panel = list_screen::Panel;
    static constexpr Panel title{9, 480, 1, 8, 17, 2, 0, 0};          // 020A5B70, a message for each slot at 020D902C
    static constexpr Panel description{5, 32, 6, 24, 0, 0, 0, 4};     // 020A5C0C
    static constexpr Panel bubbleName{13, 0x12E, 1, 8, 0, 2, 0, 0};   // 020A5DAC
    static constexpr Panel name{5, 224, 3, 12, 0, 0, 0, 6};
    static constexpr Panel wornName(int slot) { return {5, uint16_t(0x3C8 + 8 * slot + (slot >= armor ? 8 : 0)), 1, 8, 17, 2, 0, 0}; }  // 020A5F2C
    static constexpr int bubblePicture(int strip) { return 0x11A - 4 * strip; }  // 020A64A8, layer 13

    // 020A5A10. The defense, attack and health that an entry adds, all in column 6 of the lines 6, 9 and 12
    struct Bonus {
        int health, attack, defense;
    };
    // 020A5A88. Up to three digits, then a minus sign, then blanks: four tiles from right to left
    static constexpr std::array<uint16_t, 4> small(int value) {
        std::array<uint16_t, 4> tiles{};
        unsigned used = 0;
        for (int left = value < 0 ? -value : value; used < 3; left /= 10) {
            tiles[used++] = uint16_t(left % 10 + 1);
            if (left < 10) break;
        }
        if (value < 0) tiles[used] = 12;
        return tiles;
    }

    // 020A5F2C with 020A63B0 and 020A6360: the numbers of the first page, on layer 15. A plus sign stands on the left.
    struct Number {
        int value, digits, column, line;
        bool plus = false;
    };
    struct Dashes {
        int count, column, line;
    };
    // What a slot adds: `bonus` is the row's half at 62, 60, 68 or 64.
    static constexpr Number bonus(int slot, int bonus) { return {bonus, 4, 11, 5 + 4 * slot, true}; }
    static std::vector<Dashes> empty(int slot, bool ultimates) {
        if (slot <= armor) return {{8, 4, 3 + 4 * slot}, {4, 8, 5 + 4 * slot}};
        if (slot == item) return {{8, 4, 22}};
        return ultimates ? std::vector<Dashes>{{8, 20, 22}} : std::vector<Dashes>{};
    }
    static constexpr std::array<Number, 5> totals(int minerals, int health, int attack, int defense, int level) {
        return {{{std::min(minerals, 9999999), 7, 30, 1}, {health, 3, 30, 7}, {attack, 3, 30, 10}, {defense, 3, 30, 13}, {level, 1, 29, 17}}};
    }
    template <class Put> static void draw(const Number& n, Put&& put) {
        int value = n.value;
        for (int i = 0; i < n.digits; ++i, value /= 10) {
            const bool shown = value || !i;
            put(n.column - i, n.line, uint16_t(0xA3B5 + (shown ? value % 10 : n.plus && i == n.digits - 1 ? 18 : 10)));
        }
    }
    template <class Put> static void draw(const Dashes& d, Put&& put) {
        for (int i = 0; i < d.count; ++i) put(d.column + i, d.line, uint16_t(0xA394));
    }

    // 020A66DC. The body, which is the armor, and what it holds: what is worn in the slot that is open, or the selected
    // entry. The guard takes the place of a weapon that is missing.
    struct Shown {
        int body = 0, held = 0;   // numbers of items, 0 for no model
        bool battleItem = false;  // `held` stands alone, with the model 0x696 and the texture 0x678 for number 47
    };
    static constexpr Shown shown(int slot, const std::array<uint8_t, 4>& gear, int selected) {
        if (selected && slot >= item) return {0, selected, true};
        if (selected) return slot == armor ? Shown{selected, gear[guard]} : Shown{gear[armor], selected};
        const int weapon = slot == firstWeapon || slot == secondWeapon ? gear[unsigned(slot)] : 0;
        return {gear[armor], weapon ? weapon : gear[guard]};
    }
    static constexpr int32_t modelSize = 8192, clipSpeed = 2048;
    static constexpr int32_t modelY(const Shown& s) { return s.battleItem ? 0 : -0x14000; }
    static constexpr uint16_t turning = 100;

private:
    template <class Word> static uint32_t tabLook(int tab, bool front, Word&& word) { return word(0x020E47B0 + 8 * uint32_t(tab) + 4 * front); }
    // 020A3150
    template <class Word, class Event> static void updateTab(Sprite& s, View& v, Word&& word, Event&& event) {
        const int tab = int(s.data);
        if (v.pen == tabHeld && !v.tabDelay && v.x / 24 == tab && v.y < 32 && v.tab != tab) {
            v.tab = v.slot = tab;
            v.tabDelay = 8;
            v.moved = true;
            v.scroll = v.barAt = 0;
            event.turned();
            event.sound(1);
        }
        if (v.tabDelay <= 0) return;
        list_screen::show(s, tabLook(tab, tab == v.tab, word), word);
        list_screen::slideTab(s, tab == v.tab, v.tabDelay);
    }
};

} // namespace spectrobes
