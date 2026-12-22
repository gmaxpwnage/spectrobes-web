// The pictures of the lab's and the Mobile's menus (ASUE, overlay 6, 020B00D8 to 020B1C20 and 020B5CD8 to
// 020B7688): the backdrop that turns with the ring, the labels, and the sprites. The menus are in lab_menu.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "lab_menu.hpp"

namespace spectrobes {

// 020B192C and 020B7188. A picture of 32 by 24 tiles in four steps, one for each 8 frames that the ring turns.
struct MenuBackdrop {
    static constexpr int frames = 32, steps = 4, width = 32, height = 24;
    enum Set : uint8_t { middle, corner, side };  // four pictures each, for the place of the entry in front
    static constexpr uint16_t flipX = 0x400, flipY = 0x800;

    Set set = middle;
    int frame = 0;
    uint16_t flip = 0;

    // `place` is the marker's, 0 for the middle; `way` is 1, -1 or 0 for a ring at rest.
    void update(int place, int way) {
        if (way == 1) frame = (frame + 1) % frames;
        else if (way == -1) frame = (frame + frames - 1) % frames;
        constexpr std::array<uint16_t, 7> flips{0, 0, flipX, flipY, flipX | flipY, 0, flipY};  // 020D119C, 020D2184
        flip = flips[unsigned(place)];
        set = place == 0 ? middle : place <= 4 ? corner : side;
    }
    unsigned picture() const { return unsigned(set) * steps + unsigned(frame) / 8; }

    // Only one quarter was drawn: the others are the same picture the other way around.
    void draw(const uint16_t* map, uint16_t* shown) const {
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x) {
                const int fromY = flip & flipY ? height - 1 - y : y, fromX = flip & flipX ? width - 1 - x : x;
                shown[y * width + x] = uint16_t(map[fromY * width + fromX] ^ flip);
            }
    }
};

struct LabMenuPictures {
    static constexpr int hidden = 256;
    struct Place {
        uint32_t look;
        int16_t x, y;
    };
    struct Labels {
        std::array<std::array<uint8_t, 5>, 3> number;  // 020D19E4, 020D231C
        bool lit;  // the sheet of the places has every label twice, and the one in front is the first
    };
    static constexpr Labels lab{{{{0, 8, 2, 4, 6}, {6, 11, 5, 7, 10}, {10, 1, 3, 12, 12}}}, false};
    static constexpr Labels mobile{{{{0, 3, 1, 2, 4}, {3, 6, 5, 8, 8}, {}}}, true};

    // A sheet is 16 tiles wide and in rows of 2048 bytes. A label of 64 by 32 pixels is 8 tiles wide: two of them
    // lie side by side. The name below the ring always comes from such a sheet.
    static constexpr unsigned pairOffset(unsigned number) { return number / 2 * 4096 + number % 2 * 512; }
    static constexpr unsigned nameOffset(const Labels& labels, int page, int entry) {
        return pairOffset(labels.number[unsigned(page)][unsigned(entry)]);
    }
    static constexpr unsigned placeOffset(const Labels& labels, int page, int entry, bool front) {
        const unsigned number = labels.number[unsigned(page)][unsigned(entry)];
        return labels.lit ? number * 4096 + (front ? 0 : 512) : pairOffset(number);
    }
    // 020B1374 and 020B6CF8. Cuts a label out of its sheet: the left half, then the right one, as the sprite of
    // two halves needs it.
    static void cut(const uint8_t* sheet, unsigned offset, uint8_t* tiles) {
        for (unsigned half = 0; half < 2; ++half)
            for (unsigned row = 0; row < 4; ++row, tiles += 256) std::copy_n(sheet + offset + 256 * half + 1024 * row, 256, tiles);
    }

    // 020B0734 and 020B6278. The arrows beside the name sway outwards by up to 14 pixels.
    struct Arrows {
        static constexpr std::array<uint8_t, 8> holds{6, 3, 2, 1, 1, 2, 3, 3};  // 020D9C80, 020DA068
        static constexpr int left = 62, right = 196, top = 160;
        int step = 0, way = 1, waited = 0, distance = 0;  // `distance` in pixels
        void update() {
            if (++waited <= holds[unsigned(step)]) return;
            if (step == 0) way = 1;
            if (step == 7) way = -1;
            distance += 2 * way;
            step += way;
            waited = 0;
        }
        int leftX() const { return left - distance; }
        int rightX() const { return right + distance; }
    };

    // 020B61D8. The two signs of the Mobile that come in from the right, 6 pixels at a time
    struct Signs {
        static constexpr int steps = 46, start = 256;
        int step = 0, waited = 0, way = 0;
        static constexpr int hold(int step) { return step == 0 ? 8 : step == 44 ? 60 : step == 45 ? 0 : 4; }  // 020DA1A8
        void update() {
            if (++waited <= hold(step)) return;
            way -= 6;
            waited = 0;
            if (++step >= steps) step = way = 0;
        }
        int x() const { return start + way; }
    };

    // The sprites. 020B0C78 and 020B6778 on both screens, in the order they are made
    struct Sprites {
        Place title;         // on the lower screen, as are the next two
        uint32_t marker, cursor;
        std::array<Place, 2> panels;     // on the upper screen, as are the next four
        uint32_t name, nameFrame, leftArrow, rightArrow;
        uint32_t place, lowerSign, upperSign;  // 020B0EA8 and 020B69B4
    };
    static constexpr Sprites labSprites{{0x020D9A9C, 0, 72}, 0x020D9AFC, 0x020D9ACC, {{{0x020D9AA8, hidden, -2}, {}}},
                                        0x020D9BA4, 0x020D9B98, 0x020D9BB0, 0x020D9B20, 0x020D9B74, 0x020D9B14, 0x020D9B80};
    static constexpr Sprites mobileSprites{{0x020D9F1C, 0, 72}, 0x020D9F70, 0x020D9F10, {{{0x020D9F94, hidden, -7}, {0x020D9F04, hidden, 0}}},
                                           0x020D9EF8, 0x020D9EC8, 0x020D9EEC, 0x020D9F4C, 0x020D9F64, 0x020D9F88, 0x020D9F28};
    static constexpr int nameX = 128, nameY = 172, signY = 96;
};

} // namespace spectrobes
