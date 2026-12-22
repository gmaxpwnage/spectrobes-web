// The pictures of the cube list (ASUE, overlay 6, 020BDA90 to 020C0EA0): sprites, texts and model files. What
// happens on the screen is in cube_list.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace spectrobes {

struct CubePictures {
    static constexpr int cubes = 22, columns = 5, hidden = 256;

    // 020BFA00. The sprites of the screen to tap. The last twenty mark the unread cubes in the visible rows.
    enum Sprite : uint8_t { close, thumb, scrollUp, scrollDown, box, slot, nextPage, lastPage, slotLit, bubble, sign, title, arrow, icon,
                            spriteCount };
    struct Place {
        uint32_t look;
        int16_t x, y;
    };
    static constexpr uint32_t markLook = 0x020DAB64;
    static constexpr std::array<Place, spriteCount> places{{
        {0x020DABA0, hidden, 4}, {0x020DAB88, 245, 47}, {0x020DAB70, 245, 38}, {0x020DAB7C, 245, 180}, {0x020DABAC, 8, 0},
        {0x020DABD0, 64, 8}, {0x020DABB8, 120, 0}, {0x020DABC4, 120, 0}, {0x020DABDC, 24, 16}, {0x020DAB58, hidden, hidden},
        {markLook, hidden, hidden}, {0x020DAB40, hidden, hidden}, {0x020DAB94, hidden, hidden}, {0x020DAB34, hidden, hidden}}};
    static constexpr int marks = 20;

    // 020BF62C. What a frame leaves out
    struct Shown {
        bool over = false;      // the cube is over the slot
        bool browsing = false;
        bool page = false, last = false;  // a text is up, with its last page
        bool held = false;
    };
    static constexpr std::array<bool, spriteCount> leftOut(const Shown& s) {
        std::array<bool, spriteCount> out{};
        out[box] = out[slot] = !s.browsing;
        out[slotLit] = !s.browsing || !s.over;
        out[nextPage] = !s.page || s.last;
        out[lastPage] = !s.page || !s.last;
        const bool away = s.browsing && !s.held;
        out[bubble] = out[sign] = out[title] = out[icon] = away;
        out[arrow] = away || s.page;
        return out;
    }

    // 020BDA90. Where the bubble's parts go, from `bubble` to `icon`
    struct Offset {
        int8_t x, y;
    };
    static constexpr std::array<Offset, 5> around{{{0, 0}, {7, -28}, {-32, 16}, {-2, -28}, {-16, -20}}};
    static constexpr std::array<uint32_t, 2> bubbleAnimations{0x020D43AC, 0x020D43CC};  // read before, unread

    // 020BF78C. The arrow above the bubble bobs: how far it is off, and for how many frames
    static constexpr std::array<int8_t, 4> bobbing{0, -2, -4, -6};
    static constexpr std::array<uint8_t, 4> bobbingFrames{4, 6, 8, 16};
    struct Bob {
        uint8_t step = 0, count = 0;
        bool update(int& y) {  // whether the arrow moves to `y`, from its usual place
            if (++count <= bobbingFrames[step]) return false;
            y = bobbing[step];
            count = 0, step = uint8_t((step + 1) % 4);
            return true;
        }
    };

    // 020C0D44. A cube that the player lacks: the empty field below the visible part of the map covers its place.
    static constexpr int cellOf(int cube) { return cube / columns * 192 + cube % columns * 6; }
    static void cover(uint16_t* map, uint32_t found) {
        for (int cube = 0; cube < cubes; ++cube) {
            if (found >> cube & 1) continue;
            for (int row = 0; row < 6; ++row) std::copy_n(map + 792 + 32 * row, 6, map + cellOf(cube) + 32 * row);
        }
    }

    // 020C0454. Three texts, each in tiles of its own: the title of a cube, its subtitle and a page of three lines
    struct Text {
        uint16_t offset, middle, columns, rows;
    };
    static constexpr std::array<Text, 3> texts{{{0x5800, 48, 12, 3}, {0x6000, 96, 24, 3}, {0x6800, 112, 28, 6}}};
    static constexpr int top = 2;
    static constexpr uint16_t left(const Text& text, uint32_t width) { return uint16_t(text.middle - (width & 0x1FFFF) / 2); }
    static constexpr int height(const Text& text) { return 8 * text.rows - 6; }

    // 020C0240. The first letter of a page. FFFE ends a line.
    static unsigned pageStart(const uint16_t* letters, unsigned page) {
        unsigned at = 0;
        for (unsigned lines = 0; lines < 3 * page;) lines += letters[at++] == 0xFFFE;
        return at;
    }

    // The items that the cubes hold: the parts 41 to 60 and the two tools of the mineral cubes
    static constexpr int minerals = 20;
    static constexpr uint16_t item(int cube) { return uint16_t(cube < minerals ? cube + 41 : cube + 33); }

    // 020BE848. The model, the texture and the clip of a cube; the two last have no clip and are 4/5 as large, the others 6/5.
    struct Files {
        uint16_t model, texture, clip;
    };
    static constexpr Files files(int cube) {
        return cube < minerals ? Files{0x552, 0x525, 0x4F8} : Files{uint16_t(0x69C + cube - minerals), uint16_t(0x67E + cube - minerals), 0};
    }

    // 020BEDAC. Four poses of the two rings: the model, the texture and four clips
    using Ring = std::array<uint16_t, 6>;
    static constexpr std::array<std::array<Ring, 2>, 4> rings{{
        {{{0x599, 0x592, 0x577, 0x57E, 0x584, 0x58B}, {0x59A, 0x593, 0x578, 0x57F, 0x585, 0x58C}}},
        {{{0x59B, 0x594, 0x579, 0x580, 0x586, 0x58D}, {0x59C, 0x595, 0x57A, 0x581, 0x587, 0x58E}}},
        {{{0x59D, 0x596, 0x57B, 0x582, 0x588, 0x58F}, {0x59E, 0x597, 0x57C, 0x583, 0x589, 0x590}}},
        {{{0x59B, 0x594, 0x579, 0x580, 0x586, 0x58D}, {0x59C, 0x595, 0x57A, 0x581, 0x587, 0x58E}}},
    }};
    static constexpr Ring stand{0x598, 0x591, 0x576, 0x57D, 0, 0x58A};

    // 020BF3A0. Moves a model so that it turns around the middle of its box. `node` is the joint to move; one
    // that has no place of its own gets 12 more bytes, and all that lies behind them moves on.
    static void center(std::vector<uint8_t>& file, unsigned node) {
        const auto half = [&](size_t at) { return uint16_t(file[at] | file[at + 1] << 8); };
        const auto word = [&](size_t at) { return uint32_t(half(at) | half(at + 2) << 16); };
        const auto putHalf = [&](size_t at, int value) { file[at] = uint8_t(value), file[at + 1] = uint8_t(value >> 8); };
        const auto put = [&](size_t at, uint32_t value) { putHalf(at, int(value)), putHalf(at + 2, int(value >> 16)); };
        const size_t set = word(half(12)), first = word(set + half(set + 14) + 12);
        if (set + first == 0) return;
        const size_t model = set + first, box = model + 20, nodes = model + 64;
        const size_t entries = nodes + half(nodes + 6);
        const size_t joint = nodes + word(entries + half(entries) * node + 4);
        const auto corner = [&](unsigned i) { return int16_t(half(box + 24 + 2 * i)); };
        const auto size = [&](unsigned i) { return int16_t(half(box + 30 + 2 * i)); };
        if (!(half(joint) & 1)) {
            for (unsigned i = 0; i < 3; ++i) {
                put(joint + 4 + 4 * i, word(joint + 4 + 4 * i) + uint32_t(-2 * corner(i) - size(i)));
                putHalf(box + 24 + 2 * i, size(i) / 2);
            }
            return;
        }
        // Without a place: the flag goes and the place is put in after the first four bytes.
        putHalf(joint, half(joint) ^ 1);
        const size_t length = word(8);
        put(8, uint32_t(length + 12));
        put(set + 4, word(set + 4) + 12);
        for (size_t at : {size_t(0), size_t(4), size_t(8), size_t(12), size_t(16)}) put(model + at, word(model + at) + 12);
        file.insert(file.begin() + long(joint + 4), 12, 0);
        for (unsigned i = 0; i < 3; ++i) {
            put(joint + 4 + 4 * i, uint32_t(-2 * corner(i) - size(i)));
            putHalf(box + 24 + 2 * i, -size(i) / 2);
        }
    }
};

} // namespace spectrobes
