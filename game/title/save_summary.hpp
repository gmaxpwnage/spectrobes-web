// What the title shows of the saved game (ASUE, overlay 6, 020A0870, 020A1D5C and 020A1F18): the play time, the
// planet with the place on it, and a picture of the planet with a marker.
#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace spectrobes::title {

struct SaveSummary {
    struct Spot {
        unsigned planet = 0, part = 0;
    };
    static constexpr uint16_t none = 0xC53;

    // `room` is save+0x1634: the planet and its part from 1 on in the upper two digits.
    static Spot spot(uint16_t room) {
        Spot s{uint16_t((room >> 12) - 1), uint16_t((room >> 8 & 15) - 1)};
        if (s.planet == 2) {
            if (s.part == 2) s.part = 1;
        } else if (s.planet == 1) {
            if (s.part == 1) s.part = 0;
        } else if (s.planet == 3) {
            if (s.part == 0) s.part = (room & 15) == 8 ? 2 : 1;
            else if (s.part == 1) s.part = 0;
        }
        if (s.part > 3) s.part = 0;
        return s;
    }
    // The table of names (020232B4) has the first and the third planet the other way around.
    static unsigned namesOf(unsigned planet) { return planet == 0 ? 2 : planet == 2 ? 0 : planet; }

    // "HHH:MM" in the font's letters, blanks for the leading zeros of the hours. It stops at 999 hours.
    static std::u16string time(uint32_t seconds) {
        constexpr char16_t zero = 16, colon = 26;
        const unsigned minutes = seconds % 3600 / 60;
        unsigned hours = seconds / 3600;
        if (hours > 999) hours = 999;
        std::u16string text(6, 0);
        for (int i = 2; i >= 0; --i, hours /= 10)
            if (hours || i == 2) text[i] = char16_t(zero + hours % 10);
        text[3] = colon, text[4] = char16_t(zero + minutes / 10), text[5] = char16_t(zero + minutes % 10);
        return text;
    }

    // The four lines of 32 by 2 tiles. The two headings, "Play Time" and "Planet" in the console's language,
    // end at the same places in every language.
    struct Line {
        uint32_t offset;
        int right;  // 0: the line starts at the left
    };
    static constexpr std::array<Line, 4> lines{{{0x1000, 72}, {0x1800, 48}, {0x2000, 0}, {0x2800, 0}}};
    static int start(const Line& line, int width) { return line.right ? uint16_t(line.right - width) : 0; }

    // The picture of the planet, the one of its name, and where the marker goes from the middle of the screen
    struct Picture {
        uint16_t map, label;
        int8_t x, y;
    };
    static constexpr Picture pictures[7][3] = {
        {{0x664, 0x658, 8, -36}, {none, none, 0, 0}, {none, none, 0, 0}},
        {{0x665, 0x659, 0, -31}, {none, none, 0, 0}, {none, none, 0, 0}},
        {{0x666, 0x65A, 4, -19}, {0x667, 0x65B, 4, -9}, {none, none, 0, 0}},
        {{0x668, 0x65C, -16, -27}, {0x669, 0x65D, 8, -23}, {0x66A, 0x65E, 4, -9}},
        {{0x66B, 0x65F, 0, -22}, {0x66B, 0x65F, -54, -26}, {0x66B, 0x65F, 49, -36}},
        {{0x66C, 0x660, -2, -20}, {none, none, 0, 0}, {none, none, 0, 0}},
        {{0x66D, 0x661, 0, -28}, {none, none, 0, 0}, {none, none, 0, 0}},
    };
    static const Picture& picture(Spot s) { return pictures[s.planet > 6 ? 0 : s.planet][s.part]; }
};

} // namespace spectrobes::title
