// What the shops and the picture book load (ASUE, overlay 3): their backgrounds (02099B68, 0209B920, 0209E0A8,
// 020A1108, 020A40E4, 020AAA60, 020AAC60), the wares that turn on the upper screen (02096458 to 020968CC), the frames
// of the minerals (020A00C0) and the models of the viewer (020AD364 to 020ADA2C).
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "../core/geometry.hpp"

namespace spectrobes::shops {

struct Rooms {
    static constexpr int none = -1;

    // Files go to one of the 28 slots for backgrounds, or straight to the video memory.
    struct File {
        uint16_t number;
        uint32_t to;
    };
    enum Room : uint8_t { items, tools, equipment, minerals, book, viewer, viewerOfSpecials };
    static std::vector<File> files(Room room) {
        switch (room) {
        case items:
            return {{0x5FC, 0}, {0x5F3, 4}, {0x60C, 15}, {0x60D, 16}, {0x60E, 17}, {0x5FE, 2}, {0x5F5, 8}, {0x60F, 18}, {0x610, 19}, {0x611, 20},
                {0x612, 21}, {0x5FD, 1}, {0x5F4, 12}, {0x5FF, 3}, {0x5FB, 13}};
        case tools:
            return {{0x600, 0}, {0x5F3, 4}, {0x60C, 15}, {0x60D, 16}, {0x60E, 17}, {0x602, 2}, {0x5F5, 8}, {0x60F, 18}, {0x613, 19}, {0x611, 20},
                {0x614, 21}, {0x601, 1}, {0x5F4, 12}, {0x603, 3}, {0x5FB, 13}};
        case equipment:  // with a picture for each of the four pages
            return {{0x604, 0}, {0x5F6, 4}, {0x619, 16}, {0x61A, 17}, {0x606, 2}, {0x5F8, 8}, {0x60F, 18}, {0x61B, 19}, {0x611, 20}, {0x61C, 21},
                {0x605, 1}, {0x5F7, 12}, {0x607, 3}, {0x5FB, 13}, {0x617, 0x6008000}, {0x616, 0x6008800}, {0x618, 0x6009000}, {0x615, 0x6009800}};
        case minerals:
            return {{0x608, 0}, {0x5F9, 4}, {0x61D, 15}, {0x60D, 16}, {0x61E, 17}, {0x60A, 2}, {0x5FA, 8}, {0x60F, 18}, {0x61F, 19}, {0x611, 20},
                {0x620, 21}, {0x609, 1}, {0x5F4, 12}, {0x60B, 3}, {0x5FB, 13}};
        case book:  // the frames of both pages, twice as high as the screen
            return {{0x5D1, 0}, {0x5C6, 4}, {0x5DF, 0x6008000}, {0x5E0, 0x6008800}, {0x5DD, 0x6009000}, {0x5DE, 0x6009800}, {0x5DB, 0x600A000},
                {0x5DC, 0x600A800}, {0x5D9, 0x600B000}, {0x5DA, 0x600B800}, {0x5D3, 2}, {0x5C9, 8}, {0x5E5, 18}, {0x5E4, 19}, {0x5E3, 21},
                {0x5E1, 0x6209000}, {0x5E2, 0x6209800}, {0x5D0, 1}, {0x5C5, 12}, {0x5D2, 3}, {0x5C8, 13}};
        case viewer:
            return {{0x5D5, 0}, {0x5CB, 4}, {0x5E8, 15}, {0x5E6, 16}, {0x5E7, 17}, {0x5D7, 2}, {0x5CD, 8}, {0x5F1, 19}, {0x5EA, 21},
                {0x5EC, 0x6209000}, {0x5ED, 0x6209800}, {0x5EE, 0x620A000}, {0x5D4, 1}, {0x5CA, 12}, {0x5D6, 3}, {0x5CC, 13}};
        case viewerOfSpecials:
            return {{0x5D5, 0}, {0x5CB, 4}, {0x5E9, 15}, {0x5E7, 16}, {0x5E7, 17}, {0x5D7, 2}, {0x5CD, 8}, {0x5F2, 19}, {0x5EF, 20}, {0x5EB, 21},
                {0x5D4, 1}, {0x5CA, 12}, {0x5D6, 3}, {0x5CC, 13}};
        }
        return {};
    }

    // The blending of the upper screen: its layers and the two weights (02089C60)
    struct Blend {
        uint16_t layers, weights;
    };
    static constexpr Blend blend(Room room) {
        return room == equipment ? Blend{0x944, 0x509} : room == book ? Blend{0x1442, 0x80A} : room >= viewer ? Blend{0xC43, 0x40D} : Blend{0x844, 0x509};
    }

    // A model that shows a ware. It turns by half a degree in each frame (0209687C).
    struct Model {
        int model, texture, clip = none;
        friend bool operator==(const Model& a, const Model& b) { return a.model == b.model && a.texture == b.texture && a.clip == b.clip; }
    };
    static constexpr uint16_t turning = 91;

    // 02096458. The minerals 41 to 60 share one picture.
    static constexpr Model mineral(int number) {
        const int picture = number <= 40 ? number - 1 : number <= 60 ? 40 : number - 20;
        return {0x52A + picture, 0x4FD + picture, 0x4D0 + picture};
    }
    // 020966D4. `row` is 02022D60 of the number, which counts from the first battle item, 47. These do not move.
    static constexpr Model item(int row) { return {0x696 + row, 0x678 + row}; }
    // 02096624. The player, who wears the glove and one of the other pieces
    static constexpr Model player{0x884, 0x871, 0x86E};
    // 02096520 with 020963A4, 0209633C, 020962D0 and 0209629C. Ten numbers in a row are for the same place. `look` is
    // from the item table (+76, bits 18 and 19). Suits, the last page, have the player's model with another texture.
    static constexpr int page(int number) { return number <= 10 ? 0 : number <= 20 ? 1 : number <= 30 ? 2 : 3; }
    template <class Half, class Word> static Model piece(int number, int look, Half&& half, Word&& word) {
        if (!number) return {0x885, 0x875, 0x86F};  // the bare hand
        return pieceOf(page(number), look, half, word);
    }
    template <class Half, class Word> static Model pieceOf(int kind, int look, Half&& half, Word&& word) {
        if (kind == 3) return {int(half(0x020813C0)), int(half(0x020775D8 + 2 * uint32_t(look))), 0x86E};
        constexpr uint32_t tables[]{0x02077600, 0x020775F4, 0x0207760C};
        const uint32_t row = word(tables[kind] + 4 * uint32_t(look));
        return {int(half(row)), int(half(row + 2)), 0x86F};
    }

    // 020A00C0. The list of minerals has frames of 6 by 6 tiles, five in a row. Its layer is a ring of 32 lines, and
    // each frame takes the palette of its mineral. The palettes of 20 minerals stay in memory.
    // `cell(line, column)` is the pattern, and `put(line, column, value)` writes the layer.
    template <class Cell, class Put>
    static void frames(int scroll, const std::array<uint8_t, 20>& palettes, Cell&& cell, Put&& put) {
        constexpr int shown = 24, side = 6, columns = 5;  // the pattern repeats after as many lines as are shown
        const int top = scroll / 8;
        for (int i = 0; i < shown; ++i) {
            const int line = top + i, first = line / side * columns % 20;
            for (int column = 0; column < columns * side; ++column)
                put(line % 32, column, uint16_t(palettes[unsigned(first + column / side)] << 12 | (cell(line % shown, column) & 0xFFF)));
        }
    }

    // 020AD364. The stage of the viewer: up to three models with four clips each, for a child, a grown and an evolved form
    struct Stage {
        struct Part {
            int model;
            std::array<int, 4> clips;
        };
        std::array<Part, 3> parts;
        int32_t limit, y, z;
    };
    static constexpr int32_t stageSpeed = 0x555;  // a third
    static constexpr Stage stage(int stage) {
        if (stage == 0) return {{{{0x76C, {0x5D9, 0, 0, 0}}, {0, {0, 0, 0, 0}}, {0x770, {0x5DA, 0, 0x5ED, 0}}}}, 0x4EB, -0x5200, -0x5E00};
        if (stage == 1) return {{{{0x772, {0x5DB, 0x5E8, 0, 0}}, {0, {0, 0, 0, 0}}, {0x776, {0x5DC, 0, 0, 0}}}}, 0x579, -0x6ECC, -0x4100};
        return {{{{0x778, {0x5DD, 0, 0x5EE, 0}}, {0x779, {0x5DE, 0, 0x5EF, 0}}, {0, {0, 0, 0, 0}}}}, 0x359, -0x5000, -0x6C00};
    }

    // 020AD700. The Spectrobe on it has a quarter of its height (0206F1DC) and looks a little to the side, except for
    // the last row of the table.
    static constexpr Vector3 place{0, -0x4000, -0x2000};
    static constexpr int32_t size(int32_t height) { return height >> 2; }
    static constexpr uint16_t turned(int row) { return row == 69 ? 0 : 24 * 182; }
};

} // namespace spectrobes::shops
