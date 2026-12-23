// The pictures of the naming screen (ASUE, overlay 5, 020AA858 to 020AB264, 020AB990 to 020ACDE0 and 020ADFE0 to
// 020AEC40): the card of the Spectrobe on the upper screen and the keyboard below. The keyboard's rules are in
// name_keyboard.hpp, the course of the screen in name_entry.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "awakening_screen.hpp"
#include "name_entry.hpp"

namespace spectrobes::excavation {

struct NamePictures {
    using Kind = NameEntry::Kind;
    static constexpr int away = 384;
    struct Sprite {
        uint32_t look;
        int16_t x, y;
        bool operator==(const Sprite& b) const { return look == b.look && x == b.x && y == b.y; }
    };
    struct Stat {
        uint16_t value, percent, rest;  // `percent` fills the bar, and 100 less `rest` is the part that can still grow
    };
    // What the card reads of a Spectrobe
    struct Card {
        uint16_t traits;                 // bits 0-2 its nature from 1, 3-6 not 0 for one with an effect on others, 7-10 its size, 11-15 four marks
        std::array<int8_t, 4> changes;   // -2 to 2, what it adds to others
        std::array<Stat, 3> stats;

        int nature() const { return traits & 7; }
        int effect() const { return traits >> 3 & 15; }
        int size() const { return traits >> 7 & 15; }
        int marks() const { return traits >> 11; }
    };

    // 020AAAF4, for a new name of one in the storage. Marks and size, or its effect on others
    static std::vector<Sprite> renamed(const Card& card) {
        constexpr std::array<uint32_t, 4> natures{0x020BBDDC, 0x020BBE18, 0x020BBDD0, 0x020BBED8};
        constexpr std::array<uint32_t, 10> sizes{0x020BC1CC, 0x020BBDE8, 0x020BC070, 0x020BBE00, 0x020BC340, 0x020BC1B4, 0x020BBEB4, 0x020BC028, 0x020BC184, 0x020BBFF8};
        constexpr std::array<uint32_t, 5> changes{0x020BC22C, 0x020BBE9C, 0x020BC1FC, 0x020BC1FC, 0x020BC208};
        std::vector<Sprite> all{{natures[unsigned(card.nature() - 1)], 96, 40}, {0x020BC31C, 12, 10}};
        if (!card.effect()) {
            putMarks(card, natures, all);
            all.push_back({sizes[unsigned(card.size())], 220, 8});
            all.push_back({0x020BBE78, 232, 24});
        } else {
            for (int i = 0; i < 4; ++i)
                if (const int change = card.changes[unsigned(i)]) all.push_back({changes[unsigned(change + 2)], int16_t(188 + 16 * i), int16_t(change > 0 ? 74 : 94)});
            all.push_back({0x020BBFB0, 216, 17});
        }
        return all;
    }

    // 020AAE48, for one that has just been awakened. The three bars have 80 pixels in all: the value from the left, the rest from the right.
    static std::vector<Sprite> awakened(const Card& card) {
        constexpr std::array<uint32_t, 4> marks{0x020BBEFC, 0x020BBD88, 0x020BC334, 0x020BC178};
        constexpr std::array<uint32_t, 10> sizes{0x020BBF08, 0x020BC16C, 0x020BC358, 0x020BC364, 0x020BBF14, 0x020BBD7C, 0x020BBD94, 0x020BC154, 0x020BBF20, 0x020BC148};
        std::vector<Sprite> all;
        putMarks(card, marks, all);
        all.push_back({sizes[unsigned(card.size())], 224, 12});
        if (!card.effect()) all.push_back({0x020BC130, 208, 0});
        all.push_back({0x020BBF2C, 12, 12});
        for (int i = 0; i < 3; ++i) {
            const Stat& s = card.stats[unsigned(i)];
            const int filled = s.percent * 80 / 100, room = (100 - s.rest) / 5;
            if (filled) all.push_back({filledLooks[unsigned(filled)], 8, int16_t(80 + 24 * i)});
            if (room) all.push_back({roomLooks[unsigned(room)], 88, int16_t(80 + 24 * i)});
        }
        return all;
    }

    // Numbers in the map of a background. The palette of the cells stays.
    // 020ACB9C. Three digits, without zeros in front
    static constexpr std::array<int, 3> digits(int value) {
        const int hundreds = value / 100, tens = value % 100 / 10;
        return {hundreds ? hundreds : -1, value >= 10 ? tens : -1, value % 10};
    }
    struct Number {
        int column, row, digits;
        uint16_t first, blank;  // the tile of 0, and that of no digit
        void draw(int value, uint16_t* map) const {
            const auto shown = NamePictures::digits(value);
            for (int i = 0; i < digits; ++i) {
                uint16_t& cell = map[32 * row + column + i];
                const int digit = shown[unsigned(3 - digits + i)];
                cell = uint16_t((cell & 0xFC00) | (digit < 0 ? blank : first + digit));
            }
        }
    };
    // 020AB990, on main background 3: level, health, most health, attack, defense, and two of one digit
    static constexpr std::array<Number, 7> renamedNumbers{{{8, 4, 3, 0x95, 0}, {5, 12, 3, 2, 12}, {1, 12, 3, 2, 12}, {3, 15, 3, 2, 12}, {3, 18, 3, 2, 12}, {27, 16, 1, 2, 12}, {27, 19, 1, 2, 12}}};
    // 020ABF8C, on main background 1: level, health, attack, defense
    static constexpr std::array<Number, 4> awakenedNumbers{{{8, 4, 3, 0x1C4, 0x1CE}, {8, 9, 3, 0x1C4, 0x1CE}, {8, 12, 3, 0x1C4, 0x1CE}, {8, 15, 3, 0x1C4, 0x1CE}}};

    // Files. The awakened one is 020ABF8C, the renamed one 020AB990, one from another player 020AB264.
    using File = AwakeningScreen::File;
    static std::vector<File> upperFiles(Kind kind, bool grown) {
        using Slot = DisplaySlot;
        if (kind == Kind::awakened)
            return {{0x64C, Slot::mainColors}, {0x639, Slot::mainTiles + 1}, {0x657, Slot::mainMap + 1}, {0x658, Slot::mainMap + 2},
                    {0x659, Slot::mainMap + 3}, {0x64B, Slot::mainSpriteColors}, {0x636, Slot::mainSpriteTiles}};
        if (kind == Kind::wireless)
            return {{0x79D, Slot::mainColors}, {0x798, Slot::mainTiles}, {0x7A9, Slot::mainMap}, {0x7A8, Slot::mainMap + 1},
                    {0x7A5, Slot::mainMap + 2}, {0x7A4, Slot::mainMap + 3}};
        const auto file = [&](int child) { return uint16_t(child - grown); };
        return {{file(0x685), Slot::mainColors}, {file(0x682), Slot::mainTiles + 1}, {file(0x687), Slot::mainMap + 1}, {file(0x689), Slot::mainMap + 2},
                {file(0x68B), Slot::mainMap + 3}, {0x683, Slot::mainSpriteColors}, {0x680, Slot::mainSpriteTiles}};
    }
    // 020AB6E8, and 020AB450 for a name from another player. The sheets and the maps of the keys go to memory.
    static std::vector<File> lowerFiles(Kind kind, bool bothModes) {
        using Slot = DisplaySlot;
        if (kind == Kind::wireless)
            return {{0x7A3, Slot::subColors}, {0x79A, Slot::subTiles}, {0x63A, Slot::subTiles + 2}, {0x7AB, Slot::subMap}, {0x7A0, Slot::subSpriteColors}, {0x634, Slot::subSpriteTiles}};
        return {{uint16_t(bothModes ? 0x651 : 0x652), Slot::subColors}, {0x647, Slot::subTiles + 1}, {0x63A, Slot::subTiles + 2}, {0x65D, Slot::subMap},
                {0x653, Slot::subSpriteColors}, {0x637, Slot::subSpriteTiles}};
    }
    static constexpr std::array<uint16_t, 9> sheets{0x63B, 0x63C, 0x63F, 0x640, 0x641, 0x642, 0x643, 0x63D, 0x63E};  // 020B89D4, 020B7584
    static constexpr uint16_t frames(Kind kind, int i) { return uint16_t((kind == Kind::wireless ? 0x7BB : 0x667) + i); }  // the maps of the keys
    static constexpr uint16_t glyphs(int i) { return uint16_t(0x66B + i); }                                              // and of what they say

    // The keyboard. 020AE340. Its characters lie 4096 bytes into the tiles of sub background 2. Letters have two half
    // sheets, of which the second is the one with the punctuation.
    struct Part {
        int sheet, offset, size;
    };
    static std::vector<Part> page(int page, int shift) {
        constexpr std::array<int, 5> first{0, 2, 4, 5, 6};  // 020B75F8
        if (page == 1) return {{shift == 1 ? 8 : 7, 4096, 4096}, {shift == 1 || shift == 2 ? 3 : 2, 8192, 4096}};
        return {{first[unsigned(page)] + (page == 0 ? shift : 0), 4096, 12288}};
    }
    static constexpr int map(int page) { return std::min(page, 3); }  // 020B75EC

    // 020ADFE0. The name as sprites of 8 by 16 pixels, two tiles each: where the halves of a glyph are in its sheet.
    // `place` is the second word of the glyph in 020B9D74. A name of 6 is further to the right than one of 11.
    static constexpr int glyphOffset(int place) { return (place >> 4) * 2048 + (place & 15) * 64; }
    static constexpr int nameOffset(int limit) { return limit == 6 ? 256 : 64; }
    static void drawName(const NameKeyboard& keys, const uint16_t* table, const uint8_t* const* sheets, uint8_t* tiles) {
        bool ended = false;
        for (int i = 0; i < keys.limit; ++i) {
            ended = ended || keys.text[unsigned(i)] == NameKeyboard::end;
            const uint16_t* entry = table + 2 * (ended ? 0 : keys.text[unsigned(i)]);
            const uint8_t* from = sheets[entry[0]] + glyphOffset(entry[1]);
            for (int half = 0; half < 2; ++half) std::copy_n(from + 1024 * half, 64, tiles + nameOffset(keys.limit) + 1024 * half + 64 * i);
        }
    }

    // 020AEA24. The mark under the place of the next letter
    static constexpr int caretX(int length, int limit) { return 16 * (length == limit ? limit - 1 : length) + (limit == 6 ? 80 : 32); }

    // 020AEA68. The frame around the key in hand comes in four sizes.
    static Sprite cursor(const NameKeyboard& keys, const KeyboardTables& tables, Kind kind) {
        const auto key = keyOf(tables, keys.page, keys.code(tables));
        const bool link = kind == Kind::wireless;
        if (key.width == 24) return {link ? 0x020B5680u : 0x020B55C0u, key.x, key.y};
        if (key.width == 80) return {link ? 0x020B56C0u : 0x020B5600u, key.x, key.y};
        if (key.width == 42) return {link ? 0x020B5C78u : 0x020B5BA8u, 212, 120};
        return {link ? 0x020B5640u : 0x020B5580u, key.x, key.y};
    }
    // 020AEBE0. A key by its code: characters from 0, punctuation from 100, the others from 200
    static KeyboardTables::Key keyOf(const KeyboardTables& t, int page, int code) {
        if (code >= 100 && code < 200) return t.punctuation[code - 100];
        if (code >= 200) return page == 0 ? t.kanaControls[code - 200] : page == 1 ? t.letterControls[code - 200] : t.controls[code - 200];
        return page == 0 ? t.kana[code] : page == 1 ? t.letters[code] : page == 2 ? t.symbols[code] : t.extra[code];
    }

    // 020AE83C. The tab of the page in front, and the lit shift key. The looks of the tabs are words at `tabLooks`.
    static constexpr std::array<uint32_t, 5> tabLooks{0x020BBEF0, 0x020BC160, 0x020BC13C, 0x020BC0E8, 0x020BC244};
    static constexpr int tabX(int page) { return 68 + 24 * page; }
    static constexpr int tabY = 167;
    static constexpr Sprite shiftKey(int page, int shift, Kind kind) {
        const bool link = kind == Kind::wireless;
        if (page == 0) return shift ? Sprite{link ? 0x020B451Cu : 0x020B44ECu, 32, 172} : Sprite{link ? 0x020B450Cu : 0x020B3FACu, 8, 172};
        if (page == 1 && shift == 1) return {link ? 0x020B453Cu : 0x020B44DCu, 224, 172};
        if (page == 1 && shift == 2) return {link ? 0x020B452Cu : 0x020B3FBCu, 200, 172};
        return {0, away, away};
    }

    // 020AE13C. The key that accepts the name is only there when the name has something in it.
    static constexpr Sprite acceptKey(Kind kind) { return {kind == Kind::wireless ? 0x020BB948u : 0x020BB9A8u, 212, 120}; }

    // 020AE20C. Ten sprites in the corner of which eight are visible: they move up by one with each letter.
    struct Strip {
        static constexpr int sprites = 10, visible = 8;
        int first = 0;
        void turn() { ++first; }
        // the place of `sprite` after the turn that started from `first`
        static constexpr int x(int sprite, int first) {
            const int at = ((sprite - first) % sprites + sprites) % sprites;
            return at < visible ? 8 + 8 * at : -64;
        }
    };

    // 020AA858. The sprites of the lower screen as they are made: the flash, cursor, caret, tab, shift key, the key
    // that accepts, the strip and the button to go back. Cursor, caret and tab then move to their places.
    static std::vector<Sprite> lower(Kind kind) {
        const bool link = kind == Kind::wireless;
        std::vector<Sprite> all{{link ? 0x020BB828u : 0x020BBB88u, away, away}, {link ? 0x020BBB70u : 0x020BB9FCu, 128, 16},
                                {link ? 0x020BBB70u : 0x020BB9FCu, away, 48}, {link ? 0x020BB8ACu : 0x020BB840u, -64, -64},
                                {link ? 0x020BBB94u : 0x020BB834u, -64, -64}, acceptKey(kind)};
        constexpr std::array<uint32_t, 10> strip{0x020BB7B0, 0x020BBBA0, 0x020BBBAC, 0x020BB84C, 0x020BB7BC, 0x020BB9F0, 0x020BB9B4, 0x020BB858, 0x020BB9E4, 0x020BB864};
        for (int i = 0; i < Strip::sprites && !link; ++i) all.push_back({strip[unsigned(i)], int16_t(Strip::x(i, 0)), 8});
        all.push_back({kind == Kind::awakened ? 0x020BB99Cu : link ? 0x020BBB64u : 0x020BB990u, 238, 18});
        return all;
    }

    // 020AC718, 020AC5B4. The message about a name that is not allowed. The other kinds have it on a background.
    static constexpr uint16_t rejected = 0x4E2, invitation = 0x52F;
    static std::vector<Sprite> message(Kind kind) {
        if (kind == Kind::awakened) return {{0x020BC37C, 0, 143}};
        if (kind == Kind::rename) return {{0x020BBF68, 16, 127}, {0x020BBE3C, 0, 127}};
        return {};
    }

private:
    static void putMarks(const Card& card, const std::array<uint32_t, 4>& looks, std::vector<Sprite>& all) {
        constexpr std::array<int, 4> bits{8, 4, 2, 16};  // 020B7514
        constexpr std::array<std::array<int16_t, 2>, 4> places{{{216, 40}, {232, 56}, {200, 56}, {216, 72}}};
        for (unsigned i = 0; i < 4; ++i)
            if (card.marks() & bits[i]) all.push_back({looks[i], places[i][0], places[i][1]});
    }
    // 020BC5F0 and 020BC5A8
    static constexpr std::array<uint32_t, 81> filledLooks{
        0x020BC124, 0x020BC124, 0x020BC118, 0x020BBF98, 0x020BBD58, 0x020BBD4C, 0x020BC3F4, 0x020BC100, 0x020BBDB8, 0x020BBE84,
        0x020BC0DC, 0x020BC40C, 0x020BC01C, 0x020BC1F0, 0x020BC2F8, 0x020BBFE0, 0x020BC484, 0x020BC220, 0x020BC064, 0x020BBFEC,
        0x020BC10C, 0x020BBD64, 0x020BC250, 0x020BC0AC, 0x020BC088, 0x020BC034, 0x020BC1D8, 0x020BC34C, 0x020BC460, 0x020BBF8C,
        0x020BC1C0, 0x020BBF44, 0x020BC3A0, 0x020BC2E0, 0x020BC274, 0x020BC4A8, 0x020BC310, 0x020BBE48, 0x020BC2B0, 0x020BC0C4,
        0x020BBE54, 0x020BBEC0, 0x020BBF74, 0x020BC280, 0x020BC298, 0x020BC2A4, 0x020BC2C8, 0x020BC094, 0x020BC0A0, 0x020BBE60,
        0x020BC04C, 0x020BC25C, 0x020BBF80, 0x020BC0D0, 0x020BBEE4, 0x020BBDAC, 0x020BBECC, 0x020BBDA0, 0x020BBE90, 0x020BC3DC,
        0x020BC1A8, 0x020BC370, 0x020BC2BC, 0x020BC3E8, 0x020BBD70, 0x020BBDC4, 0x020BBE24, 0x020BC4B4, 0x020BC268, 0x020BC49C,
        0x020BC388, 0x020BC214, 0x020BC478, 0x020BC46C, 0x020BC238, 0x020BC040, 0x020BC448, 0x020BC43C, 0x020BC190, 0x020BC394,
        0x020BC424};
    static constexpr std::array<uint32_t, 18> roomLooks{
        0x020BC3D0, 0x020BC3D0, 0x020BBE6C, 0x020BC304, 0x020BBF5C, 0x020BC400, 0x020BC2EC, 0x020BC3C4, 0x020BC3AC, 0x020BC3B8,
        0x020BBF38, 0x020BC058, 0x020BC07C, 0x020BC490, 0x020BBFD4, 0x020BC004, 0x020BBFBC, 0x020BBFC8};
};

} // namespace spectrobes::excavation
