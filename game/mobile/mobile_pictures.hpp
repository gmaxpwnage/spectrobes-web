// The pictures of the Mobile's status screen (ASUE, overlay 6, 020B9A40 to 020BC708): the panel with the values of
// the player or of a Spectrobe on one screen, and the eight fields to tap with the model's labels on the other.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../save/species.hpp"

namespace spectrobes {

struct MobilePictures {
    enum Kind : uint8_t { player, child, grown };
    static constexpr int slots = 8;

    // 020BC708
    static constexpr Kind kindOf(int slot) { return slot == 0 ? player : slot == 1 ? child : grown; }

    // The files of each kind of panel. `labels` comes from the archive of the console's language.
    struct Files {
        uint16_t tiles, colors, labels, numbers, frame, backdrop;  // `numbers` and `frame` are maps
    };
    static constexpr std::array<Files, 3> files{{{0x5B7, 0x5B2, 0x68E, 0x5C3, 0x5C2, 0x5C1},
                                                 {0x5B9, 0x5B4, 0x690, 0x5BF, 0x5BD, 0x5BB},
                                                 {0x5B8, 0x5B3, 0x68F, 0x5BE, 0x5BC, 0x5BA}}};

    // 020986E0. The digits of a number, 10 for a blank in place of a leading zero. A number that is too large
    // shows nines, a negative one shows 0.
    static std::vector<uint8_t> digits(int value, unsigned width) {
        std::vector<uint8_t> result(width);
        int limit = 1;
        for (unsigned i = 0; i < width; ++i) limit *= 10;
        value = value >= limit ? limit - 1 : value < 0 ? 0 : value;
        for (unsigned i = width; i-- > 0; value /= 10) result[i] = value || i + 1 == width ? uint8_t(value % 10) : 10;
        return result;
    }

    // Numbers go into the map of the panel as tiles, which keep the palette of the cell. 020BC520, 020BC5AC, 020BC67C
    struct Number {
        uint16_t cell;
        int value;
        uint8_t width;
    };
    static constexpr uint16_t blankSign = 0x3BF, plusSign = 0x3C7;
    static constexpr uint16_t firstDigit(Kind kind) { return kind == player ? 0x3B5 : 0x3E1; }
    static void put(uint16_t* map, uint16_t cell, uint16_t tile) { map[cell] = uint16_t((map[cell] & 0xF000) | tile); }
    static void put(uint16_t* map, Kind kind, const Number& number) {
        const auto shown = digits(number.value, number.width);
        for (unsigned i = 0; i < shown.size(); ++i)
            map[number.cell + i] = uint16_t((map[number.cell] & 0xF000) | (firstDigit(kind) + shown[i]));
    }

    // 020BBCC0, 020BBFB0. Values of the party's record and two of the species.
    struct Spectrobe {
        uint16_t species = 0, hp = 0, maxHp = 0, attack = 0, defense = 0;
        uint8_t level = 0;
        uint8_t speciesValues[2] = {};  // +68 and +69 of the species' record
    };
    static std::array<Number, 7> values(const Spectrobe& s) {
        return {{{0x181, s.hp, 3}, {0x185, s.maxHp, 3}, {0x1E3, s.attack, 3}, {0x243, s.defense, 3},
                 {0x1FB, s.speciesValues[0], 1}, {0x25B, s.speciesValues[1], 1}, {0x88, s.level, 3}}};
    }

    // 020BC3DC. What the player's equipment adds, from the records of its four parts.
    struct Player {
        int money = 0, rank = 0, maxHp = 0;
        uint16_t weapon = 0;       // +62 of the first record
        uint16_t blaster = 0;      // +60 of the second
        int16_t third = 0;         // +68
        uint16_t armor = 0;        // +64 of the fourth
        bool sixth = false;        // whether there is something in the sixth place
    };
    static std::array<Number, 9> values(const Player& p) {
        return {{{0x38, p.money, 7}, {0x23D, p.rank, 1}, {0xA9, p.weapon, 3}, {0x129, p.blaster, 3}, {0x1A9, p.third, 3},
                 {0x229, p.armor, 3}, {0xFC, p.maxHp, 3}, {0x15C, p.blaster + 15, 3}, {0x1BC, p.weapon + 30, 3}}};
    }

    // The map of a panel with its numbers
    static void fill(uint16_t* map, Kind kind, const Spectrobe& s) {
        for (const auto& number : values(s)) put(map, kind, number);
    }
    static void fill(uint16_t* map, const Player& p) {
        const auto all = values(p);
        for (const auto& number : all) put(map, player, number);
        // A plus before what a part adds, but never before the third
        for (unsigned i = 2; i < 6; ++i) put(map, uint16_t(all[i].cell - 1), i != 4 && all[i].value ? plusSign : blankSign);
        // 020BC0DC. The box of the sixth place, one of two pictures below the visible part of the map
        const unsigned from = p.sixth ? 0x300 : 0x310;
        for (unsigned row = 0; row < 5; ++row)
            for (unsigned x = 0; x < 13; ++x) map[0x273 + 32 * row + x] = map[from + 32 * row + x];
    }

    // The lines of text in the tiles of the panel, one row of 8 pixels high tiles and another below it
    struct Line {
        enum Text : uint8_t { name, species, part, family, equipment };
        uint16_t offset;
        Text text;
        uint8_t index, columns;
    };
    struct Page {
        uint16_t paper, paperSize, clear, clearSize;  // paper gets the color 17
        uint8_t clearColor;
        std::vector<Line> lines;
    };
    // 020BC0DC, 020BBDE4 and 020BBA84. A species without evolutions has no custom part.
    static constexpr uint16_t partless = 225;
    static Page page(Kind kind, uint16_t species) {
        if (kind == player)
            return {0x7900, 768, 0x7D00, 768, 17,
                    {{0x7900, Line::equipment, 0, 8}, {0x7A00, Line::equipment, 1, 8}, {0x7B00, Line::equipment, 2, 8},
                     {0x7D00, Line::equipment, 3, 8}, {0x7E00, Line::equipment, 4, 8}, {0x7F00, Line::equipment, 5, 8}}};
        if (kind == child)
            return {0x7800, 704, 0x7AC0, 192, 0, {{0x7800, Line::name, 0, 6}, {0x78C0, Line::species, 0, 8}, {0x7AC0, Line::family, 0, 6}}};
        Page result{0x7400, 704, 0x76C0, 192, 0, {{0x7400, Line::name, 0, 6}, {0x74C0, Line::species, 0, 8}}};
        if (species != partless) result.lines.push_back({0x75C0, Line::part, 0, 8});
        result.lines.push_back({0x76C0, Line::family, 0, 6});
        return result;
    }
    // The number of a custom part. `flags` is +18 of the party's record.
    static constexpr uint16_t partNumber(uint16_t species, uint8_t flags) {
        return uint16_t(firstPart(species) + (flags >> 1 & 3) + 1);
    }

    // 020BB7E8. The colors of the chosen field: five rows of 16 entries below the map, copied to its place.
    static constexpr std::array<uint16_t, slots> fieldCells{0x60, 0x70, 0x100, 0x110, 0x1A0, 0x1B0, 0x240, 0x250};
    static void markField(uint16_t* shown, const uint16_t* map, unsigned bytes, int slot) {
        std::copy(map, map + bytes / 2, shown);
        for (unsigned row = 0; row < 5; ++row)
            for (unsigned x = 0; x < 16; ++x) shown[fieldCells[unsigned(slot)] + 32 * row + x] = map[0x300 + 32 * row + x];
    }

    // 020BB5F0. The names on the fields, 7 characters of the record, and the player's as message 0x44B.
    static constexpr uint16_t playerMessage = 0x44B;
    static constexpr std::array<uint8_t, slots> nameTiles{1, 7, 13, 19, 25, 32, 38, 44};

    // Sprites. An animation is the address of its frames, a template that of its look.
    struct Place {
        uint32_t look;
        int16_t x, y;
    };
    static constexpr uint32_t upper = 0x07000000, lower = 0x07000400;

    // 020BA7C4. On the screen to tap: the button to go back and its frame.
    static constexpr std::array<Place, 2> back{{{0x020DA360, 208, -7}, {0x020DA444, 200, 0}}};
    // Three more while a model cannot be shown yet
    static constexpr std::array<Place, 3> waiting{{{0x020DA2A0, 24, 128}, {0x020DA2D0, 0, 128}, {0x020DA324, 64, 80}}};
    static constexpr uint32_t slashLook = 0x020DA36C, barLook = 0x020DA378, separatorLook = 0x020DA3A8;
    static constexpr std::array<uint32_t, slots> portraitLooks{0x020DA2C4, 0x020DA2B8, 0x020DA4A4, 0x020DA2DC,
                                                               0x020DA2E8, 0x020DA4BC, 0x020DA2AC, 0x020DA4C8};
    static constexpr std::array<uint32_t, 11> digitLooks{0x020DA3C0, 0x020DA3D8, 0x020DA3E4, 0x020DA3FC, 0x020DA42C, 0x020DA48C,
                                                         0x020DA480, 0x020DA468, 0x020DA39C, 0x020DA348, 0x020DA300};
    static constexpr int left(int slot) { return slot % 2 ? 128 : 0; }
    static constexpr int top(int slot) { return slot / 2 * 40; }
    static constexpr Place slash(int slot) { return {slashLook, int16_t(left(slot) + 46 - slot % 2 * 2), int16_t(42 + top(slot))}; }
    static constexpr Place bar(int slot) { return {barLook, int16_t(left(slot) + 41), int16_t(52 + top(slot))}; }
    static constexpr Place portrait(int slot) { return {portraitLooks[unsigned(slot)], int16_t(left(slot) + 8), int16_t(28 + top(slot))}; }

    // The hit points, a line between them and the most there can be. A blank is moved off the screen.
    static constexpr Place digit(int slot, unsigned column, uint8_t shown) {
        return {digitLooks[shown], int16_t(left(slot) + 64 + 8 * int(column) + (shown == 10 ? 256 : 0)), int16_t(42 + top(slot))};
    }
    static constexpr Place separator(int slot) { return {separatorLook, int16_t(left(slot) + 88), int16_t(42 + top(slot))}; }

    // One of 80 frames of the bar
    static constexpr int barFrame(uint16_t hp, uint16_t maxHp) { return maxHp ? hp * 79 / maxHp : 0; }

    // The palette of a portrait: one for each of the three elements, and a gray one for the child, who has none,
    // and for a Spectrobe without hit points
    static constexpr int portraitPalette(uint16_t hp, unsigned element) { return hp && element ? 12 + int(element) : 11; }

    // 020BA40C. On the other screen: `details` lies under the text about a Spectrobe, the rest belongs to the kinds.
    static constexpr Place details{0x020DA2F4, 0, 120};
    static constexpr std::array<Place, 3> playerSprites{{{0x020DA414, 0, 156}, {0x020DA4B0, 224, 156}, {0x020DA450, 0, 20}}};
    static constexpr std::array<Place, 8> childSprites{{{0x020DA3CC, 12, 12}, {0x020DA384, 220, 7}, {0x020DA30C, 232, 24},
                                                        {0x020DA438, 90, 28}, {0x020DA420, 216, 72}, {0x020DA438, 200, 56},
                                                        {0x020DA474, 216, 40}, {0x020DA45C, 232, 56}}};
    static constexpr std::array<Place, 7> grownSprites{{{0x020DA3CC, 12, 12}, {0x020DA33C, 212, 16}, {0x020DA438, 90, 28},
                                                        {0x020DA498, 188, 74}, {0x020DA498, 204, 74}, {0x020DA498, 220, 74},
                                                        {0x020DA498, 236, 74}}};

    // The halfword at +78 of a species' record
    struct Traits {
        unsigned element = 0, family = 0, marks = 0;
        static constexpr Traits of(uint16_t value) { return {value & 7u, value >> 7 & 15u, value >> 11 & 31u}; }
    };
    static constexpr uint32_t nothing = 0x020D2F28;
    static constexpr std::array<uint32_t, 4> elements{0x020D2F08, 0x020D2FE8, 0x020D3588, 0x020D3578};
    static constexpr std::array<uint32_t, 10> families{0x020D3138, 0x020D3148, 0x020D3088, 0x020D3548, 0x020D3598,
                                                       0x020D30B8, 0x020D30C8, 0x020D3438, 0x020D3458, 0x020D30F8};
    static constexpr std::array<uint32_t, 5> ratings{0x020D2FA8, 0x020D34A8, nothing, 0x020D34E8, 0x020D3508};

    // The palette of the large portrait
    static constexpr int largePalette(uint16_t hp, unsigned element) { return hp && element ? int(element) - 1 : 3; }

    // 020BA0B0. The family (sprite 1), the element (3) and four marks (4 to 7) of a child
    static constexpr uint32_t mark(const Traits& traits, unsigned i) { return traits.marks & (16u >> i) ? elements[i] : nothing; }

    // 020B9E80. Four ratings of a grown Spectrobe from -2 to 2 (sprites 3 to 6), the bad ones 20 lower
    struct Rating {
        uint32_t animation;
        int16_t y;
    };
    static constexpr Rating rating(int8_t value, unsigned i) {
        return {ratings[unsigned(value + 2)], int16_t(grownSprites[3 + i].y + (value < 0 ? 20 : 0))};
    }

    // 020BAE18. The place of the marker beside the player's gloves
    static constexpr int gearRow(int gear) { return 20 + 32 * gear; }

    // 020B9A84. Which sprites are left out of a frame. `shown` still is the field of the frame before.
    struct Hidden {
        bool details = false;
        std::array<bool, 3> player{};
        bool child = false, grown = false, ratings = false;
        uint8_t ratingLayer = 128;
    };
    static constexpr Hidden hidden(int shown, int next, int pictured, bool text, bool sixth) {
        const Kind a = kindOf(shown), b = kindOf(next);
        Hidden h;
        h.details = !text;
        const bool isPlayer = a == player && b == player;
        h.player = {!isPlayer, !isPlayer || !sixth, !isPlayer || text};
        h.child = a != child || b != child;
        h.grown = a != grown || b != grown;
        h.ratings = h.grown || pictured != next;
        h.ratingLayer = text ? 129 : 128;
        return h;
    }

    // 020B9D14. The button blinks ten times when it is tapped.
    static constexpr std::array<uint32_t, 2> backAnimations{0x020D3518, 0x020D3528};
    static constexpr int backBlinks = 10;

    // 020BB038. The text about a Spectrobe: `length` from `row` on in file 0x7D3, 24 tiles wide in eight lines
    static constexpr uint16_t detailsFile = 0x7D3;

    // 020B8754, 020B87F0. What the screen says in place of a team, one message for each tap
    static std::vector<uint16_t> messages(int reason) {
        return reason == 2 ? std::vector<uint16_t>{0x503} : std::vector<uint16_t>{0x505, 0x507};
    }
};

// 020B8C88 to 020B9A40. The turning model of the chosen field with what it wears.
struct MobileModels {
    struct Clip {
        uint16_t file = 0;  // 0: none
        int16_t bone = 0;
    };
    struct Model {
        uint16_t file = 0, texture = 0;
        std::array<Clip, 4> clips{};
    };
    static constexpr int32_t clipSpeed = 2048, y = -32768, z = -53248;
    static constexpr uint16_t turn = 100;  // taken off the angle of both in each frame

    // `half` reads the row of a model, 56 bytes: the body, seven textures, four clips and their bones at +48.
    template <class Half>
    static Model model(Half&& half, unsigned color) {
        Model m;
        m.file = half(0);
        if (!m.file) return m;
        m.texture = half(2 + 2 * color);
        for (unsigned i = 0; i < 4; ++i)
            if ((m.clips[i].file = half(16 + 2 * i)) != 0) m.clips[i].bone = int16_t(half(48 + 2 * i));
        return m;
    }

    // A Spectrobe has its size of 0206F1DC, cut to four fifths. The word at +152 + 16 * part of its row (02022EAC)
    // names the row of its custom part, and `flags` is +18 of the party's record.
    static int32_t scale(int32_t size) { return int32_t(size * 0.8); }
    static constexpr unsigned partRow(uint8_t flags) { return 152 + 16 * (flags >> 1 & 3); }

    // The player's row is 020813C0. The armor decides the texture, and the gloves have rows of their own. `traits`
    // is the word at +76 of the record of an equipment.
    static constexpr uint32_t playerRow = 0x020813C0;
    static constexpr std::array<uint16_t, 4> armorTextures{0x871, 0x872, 0x873, 0x874};
    static constexpr unsigned look(uint32_t traits) { return traits >> 18 & 3; }
    static constexpr std::array<uint32_t, 3> gloveRows{0x02077600, 0x020775F4, 0x0207760C};  // tables by look
};

} // namespace spectrobes
