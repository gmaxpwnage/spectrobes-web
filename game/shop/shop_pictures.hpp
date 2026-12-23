// The pictures of the four shops (overlay 3): the wares, the box for the amount, the dragged ware with
// its name, the description, the price and the questions. The rules are in shop.hpp. The shops share
// the code up to 020988A4; each has its own copies for its icons and its description.
#pragma once

#include <algorithm>

#include "../console/screen_host.hpp"

namespace spectrobes::shops {
using screens::Placement;
using screens::ScreenHost;
using screens::Sprite;
using screens::Window;
using screens::lower;
using screens::upper;

// The records of the four shops: battle items, tools, equipment and minerals.
// 02099410
inline constexpr Placement itemSprites[] = {
    {Placement::sprite, lower, 0, 0, 0x020B1928}, {Placement::sprite, upper, 58, 8, 0x020B1354},
    {Placement::sprite, upper, 177, 25, 0x020B1294}, {Placement::sprite, upper, 162, 110, 0x020B12B8},
    {Placement::sprite, upper, 150, 122, 0x020B12B8, 1}, {Placement::sprite, upper, 138, 134, 0x020B12B8, 2},
    {Placement::sprite, upper, 167, 113, 0x020B1288, 2}, {Placement::sprite, upper, 152, 88, 0x020B12AC, 2},
    {Placement::sprite, upper, 128, 96, 0x020B191C, 2}, {Placement::sprite, lower, 208, 0, 0x020B130C, 5},
    {Placement::sprite, lower, 0, 128, 0x020B13C0, 5}, {Placement::sprite, lower, 60, 170, 0x020B13CC, 3},
    {Placement::sprite, lower, 180, 170, 0x020B13B4, 3}, {Placement::sprite, lower, 0, 0, 0x020B13D8, 3},
    {Placement::sprite, lower, 120, 0, 0x020B1348, 3}, {Placement::sprite, lower, 120, 0, 0x020B1388, 3},
    {Placement::sprite, lower, 120, 0, 0x020B133C, 3}, {Placement::sprite, lower, 0, 0, 0x020B13A8, 3},
    {Placement::sprite, lower, 176, 29, 0x020B12A0, 3}, {Placement::sprite, lower, 124, 8, 0x020B1330},
    {Placement::sprite, lower, 76, 8, 0x020B1330, 1}, {Placement::sprite, lower, 28, 8, 0x020B1330, 2},
};
// 02099260
inline constexpr Placement itemWindows[] = {
    {Placement::window, 4, 0, 864, 0x020B1944}, {Placement::window, 12, 0, 1, 0x020B13E4, 32},
    {Placement::window, 12, 0, 9, 0x020B13F0, 36}, {Placement::window, 8, 0, 160, 0x020B1964},
    {Placement::window, 8, 0, 176, 0x020B1964, 1}, {Placement::window, 8, 0, 192, 0x020B1964, 2},
    {Placement::window, 8, 0, 208, 0x020B1964, 3}, {Placement::window, 8, 0, 224, 0x020B1964, 4},
    {Placement::window, 8, 0, 240, 0x020B1964, 5}, {Placement::window, 8, 0, 256, 0x020B1964, 6},
    {Placement::window, 8, 0, 272, 0x020B1964, 7}, {Placement::window, 8, 0, 288, 0x020B1964, 8},
    {Placement::window, 8, 0, 304, 0x020B1964, 9}, {Placement::window, 8, 0, 320, 0x020B1964, 10},
    {Placement::window, 8, 0, 336, 0x020B1964, 11}, {Placement::window, 8, 0, 352, 0x020B1964, 12},
    {Placement::window, 8, 0, 368, 0x020B1964, 13}, {Placement::window, 8, 0, 384, 0x020B1964, 14},
    {Placement::window, 8, 0, 400, 0x020B1964, 15}, {Placement::window, 8, 0, 416, 0x020B1964, 16},
    {Placement::window, 8, 0, 432, 0x020B1964, 17}, {Placement::window, 8, 0, 448, 0x020B1964, 18},
    {Placement::window, 8, 0, 464, 0x020B1964, 19}, {Placement::window, 13, 0, 512, 0x020B1970},
    {Placement::window, 13, 0, 528, 0x020B1970, 1}, {Placement::window, 13, 0, 569, 0x020B13FC, 1},
};
// 0209B260
inline constexpr Placement toolSprites[] = {
    {Placement::sprite, lower, 0, 0, 0x020B19E0}, {Placement::sprite, upper, 128, 96, 0x020B1300},
    {Placement::sprite, upper, 58, 8, 0x020B1354}, {Placement::sprite, upper, 177, 25, 0x020B1294},
    {Placement::sprite, upper, 167, 113, 0x020B1288}, {Placement::sprite, upper, 152, 88, 0x020B19C8},
    {Placement::sprite, upper, 128, 96, 0x020B19D4}, {Placement::sprite, lower, 208, 0, 0x020B130C, 5},
    {Placement::sprite, lower, 0, 128, 0x020B13C0, 5}, {Placement::sprite, lower, 60, 170, 0x020B13CC, 3},
    {Placement::sprite, lower, 180, 170, 0x020B13B4, 3}, {Placement::sprite, lower, 0, 0, 0x020B13D8, 3},
    {Placement::sprite, lower, 120, 0, 0x020B1348, 3}, {Placement::sprite, lower, 120, 0, 0x020B1388, 3},
    {Placement::sprite, lower, 120, 0, 0x020B133C, 3}, {Placement::sprite, lower, 0, 0, 0x020B13A8, 3},
    {Placement::sprite, lower, 176, 29, 0x020B12A0, 3}, {Placement::sprite, lower, 108, 8, 0x020B1330},
    {Placement::sprite, lower, 0, 0, 0x020B1318}, {Placement::sprite, lower, 0, 0, 0x020B1318, 1},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 2}, {Placement::sprite, lower, 0, 0, 0x020B1318, 3},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 4}, {Placement::sprite, lower, 0, 0, 0x020B1318, 5},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 6}, {Placement::sprite, lower, 0, 0, 0x020B1318, 7},
};
// 0209B0B0
inline constexpr Placement toolWindows[] = {
    {Placement::window, 4, 0, 864, 0x020B1A00}, {Placement::window, 12, 0, 1, 0x020B13E4, 32},
    {Placement::window, 12, 0, 9, 0x020B13F0, 36}, {Placement::window, 8, 0, 160, 0x020B1A20},
    {Placement::window, 8, 0, 176, 0x020B1A20, 1}, {Placement::window, 8, 0, 192, 0x020B1A20, 2},
    {Placement::window, 8, 0, 208, 0x020B1A20, 3}, {Placement::window, 8, 0, 224, 0x020B1A20, 4},
    {Placement::window, 8, 0, 240, 0x020B1A20, 5}, {Placement::window, 8, 0, 256, 0x020B1A20, 6},
    {Placement::window, 8, 0, 272, 0x020B1A20, 7}, {Placement::window, 8, 0, 288, 0x020B1A20, 8},
    {Placement::window, 8, 0, 304, 0x020B1A20, 9}, {Placement::window, 8, 0, 320, 0x020B1A20, 10},
    {Placement::window, 8, 0, 336, 0x020B1A20, 11}, {Placement::window, 8, 0, 352, 0x020B1A20, 12},
    {Placement::window, 8, 0, 368, 0x020B1A20, 13}, {Placement::window, 8, 0, 384, 0x020B1A20, 14},
    {Placement::window, 8, 0, 400, 0x020B1A20, 15}, {Placement::window, 8, 0, 416, 0x020B1A20, 16},
    {Placement::window, 8, 0, 432, 0x020B1A20, 17}, {Placement::window, 8, 0, 448, 0x020B1A20, 18},
    {Placement::window, 8, 0, 464, 0x020B1A20, 19}, {Placement::window, 13, 0, 512, 0x020B1A2C},
    {Placement::window, 13, 0, 528, 0x020B1A2C, 1}, {Placement::window, 13, 0, 569, 0x020B13FC, 1},
};
// 0209D524
inline constexpr Placement equipmentSprites[] = {
    {Placement::sprite, lower, 0, 0, 0x020B1B28}, {Placement::sprite, upper, 128, 96, 0x020B1300},
    {Placement::sprite, upper, 58, 8, 0x020B1354}, {Placement::sprite, upper, 177, 25, 0x020B1294},
    {Placement::sprite, upper, 13, 2, 0x020B1B44}, {Placement::sprite, upper, 168, 81, 0x020B1AF0, 9858},
    {Placement::sprite, upper, 168, 101, 0x020B1AFC, 9854}, {Placement::sprite, upper, 168, 121, 0x020B1AC0, 9852},
    {Placement::sprite, upper, 168, 81, 0x020B1AD8, 9852}, {Placement::sprite, upper, 168, 101, 0x020B1ACC, 9852},
    {Placement::sprite, upper, 168, 121, 0x020B1AE4, 9852}, {Placement::sprite, upper, 24, 48, 0x020B1AA8, 9852},
    {Placement::sprite, upper, 168, 71, 0x020B1A90, 9852}, {Placement::sprite, upper, 168, 91, 0x020B1A84, 9852},
    {Placement::sprite, upper, 168, 111, 0x020B1A9C, 9852}, {Placement::sprite, upper, 160, 44, 0x020B1AB4, 9852},
    {Placement::sprite, lower, 208, 0, 0x020B130C, 5}, {Placement::sprite, lower, 0, 128, 0x020B13C0, 5},
    {Placement::sprite, lower, 60, 170, 0x020B13CC, 3}, {Placement::sprite, lower, 180, 170, 0x020B13B4, 3},
    {Placement::sprite, lower, 0, 0, 0x020B13D8, 3}, {Placement::sprite, lower, 176, 29, 0x020B12A0, 3},
    {Placement::sprite, lower, 120, 0, 0x020B1348, 3}, {Placement::sprite, lower, 120, 0, 0x020B1388, 3},
    {Placement::sprite, lower, 120, 0, 0x020B133C, 3}, {Placement::sprite, lower, 0, 0, 0x020B13A8, 3},
    {Placement::sprite, lower, 124, 8, 0x020B1330}, {Placement::sprite, lower, 23, -21, 0x020B1B50},
    {Placement::sprite, lower, 48, -21, 0x020B1B50, 1}, {Placement::sprite, lower, 73, -21, 0x020B1B50, 2},
    {Placement::sprite, lower, 98, -21, 0x020B1B50, 3}, {Placement::sprite, lower, 0, 0, 0x020B1318},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 1}, {Placement::sprite, lower, 0, 0, 0x020B1318, 2},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 3}, {Placement::sprite, lower, 0, 0, 0x020B1318, 4},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 5}, {Placement::sprite, lower, 0, 0, 0x020B1318, 6},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 7}, {Placement::sprite, lower, 0, 0, 0x020B1318, 8},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 9}, {Placement::sprite, lower, 0, 0, 0x020B1318, 10},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 11}, {Placement::sprite, lower, 0, 0, 0x020B1318, 12},
    {Placement::sprite, lower, 0, 0, 0x020B1318, 13}, {Placement::sprite, lower, 0, 0, 0x020B1318, 14},
};
// 0209D1C8
inline constexpr Placement equipmentWindows[] = {
    {Placement::window, 4, 0, 864, 0x020B1B8C}, {Placement::window, 12, 0, 1, 0x020B13E4, 32},
    {Placement::window, 12, 0, 64, 0x020B1BAC, 9844}, {Placement::window, 12, 0, 68, 0x020B1BB8, 9844, 9846},
    {Placement::window, 12, 0, 72, 0x020B1BB8, 9844, 9844}, {Placement::window, 12, 0, 76, 0x020B1BB8, 9844, 9850},
    {Placement::window, 12, 0, 272, 0x020B1BDC, 9844, 9850}, {Placement::window, 12, 0, 304, 0x020B1BDC, 9844, 9846},
    {Placement::window, 12, 0, 336, 0x020B1BDC, 9844, 9844}, {Placement::window, 12, 0, 368, 0x020B1BD0, 9858},
    {Placement::window, 12, 0, 400, 0x020B1BE8, 9854}, {Placement::window, 12, 0, 432, 0x020B1BC4, 9852},
    {Placement::window, 8, 0, 160, 0x020B1BF4}, {Placement::window, 8, 0, 176, 0x020B1BF4, 1},
    {Placement::window, 8, 0, 192, 0x020B1BF4, 2}, {Placement::window, 8, 0, 208, 0x020B1BF4, 3},
    {Placement::window, 8, 0, 224, 0x020B1BF4, 4}, {Placement::window, 8, 0, 240, 0x020B1BF4, 5},
    {Placement::window, 8, 0, 256, 0x020B1BF4, 6}, {Placement::window, 8, 0, 272, 0x020B1BF4, 7},
    {Placement::window, 8, 0, 288, 0x020B1BF4, 8}, {Placement::window, 8, 0, 304, 0x020B1BF4, 9},
    {Placement::window, 8, 0, 320, 0x020B1BF4, 10}, {Placement::window, 8, 0, 336, 0x020B1BF4, 11},
    {Placement::window, 8, 0, 352, 0x020B1BF4, 12}, {Placement::window, 8, 0, 368, 0x020B1BF4, 13},
    {Placement::window, 8, 0, 384, 0x020B1BF4, 14}, {Placement::window, 8, 0, 400, 0x020B1BF4, 15},
    {Placement::window, 8, 0, 416, 0x020B1BF4, 16}, {Placement::window, 8, 0, 432, 0x020B1BF4, 17},
    {Placement::window, 8, 0, 448, 0x020B1BF4, 18}, {Placement::window, 8, 0, 464, 0x020B1BF4, 19},
    {Placement::window, 13, 0, 512, 0x020B1C00}, {Placement::window, 13, 0, 528, 0x020B1C00, 1},
    {Placement::window, 13, 0, 569, 0x020B13FC, 1},
};
// 020A0730
inline constexpr Placement mineralSprites[] = {
    {Placement::sprite, lower, 0, 0, 0x020B1CAC}, {Placement::sprite, upper, 32, 48, 0x020B1C58},
    {Placement::sprite, upper, 32, 72, 0x020B1C64}, {Placement::sprite, upper, 32, 96, 0x020B1C70},
    {Placement::sprite, upper, 58, 8, 0x020B1354}, {Placement::sprite, upper, 177, 25, 0x020B1294},
    {Placement::sprite, upper, 162, 110, 0x020B12B8}, {Placement::sprite, upper, 150, 122, 0x020B12B8, 1},
    {Placement::sprite, upper, 138, 134, 0x020B12B8, 2}, {Placement::sprite, upper, 167, 113, 0x020B1288, 2},
    {Placement::sprite, upper, 152, 88, 0x020B12AC, 2}, {Placement::sprite, upper, 64, 80, 0x020B1C7C},
    {Placement::sprite, upper, 64, 104, 0x020B1C88}, {Placement::sprite, lower, 208, 0, 0x020B130C, 5},
    {Placement::sprite, lower, 248, 54, 0x020B1CA0, 5}, {Placement::sprite, lower, 242, 46, 0x020B1C94},
    {Placement::sprite, lower, 242, 183, 0x020B1C94, 1}, {Placement::sprite, lower, 0, 128, 0x020B13C0, 1},
    {Placement::sprite, lower, 60, 170, 0x020B13CC, 3}, {Placement::sprite, lower, 180, 170, 0x020B13B4, 3},
    {Placement::sprite, lower, 0, 0, 0x020B13D8, 3}, {Placement::sprite, lower, 120, 0, 0x020B1CD8},
    {Placement::sprite, lower, 120, 0, 0x020B1CD8, 1}, {Placement::sprite, lower, 120, 0, 0x020B1348, 1},
    {Placement::sprite, lower, 120, 0, 0x020B1388, 1}, {Placement::sprite, lower, 120, 0, 0x020B1CCC, 1},
    {Placement::sprite, lower, 0, 0, 0x020B13A8, 1}, {Placement::sprite, lower, 176, 29, 0x020B12A0, 1},
    {Placement::sprite, lower, 124, 8, 0x020B1330}, {Placement::sprite, lower, 76, 8, 0x020B1330, 1},
    {Placement::sprite, lower, 28, 8, 0x020B1330, 2},
};
// 020A054C
inline constexpr Placement mineralWindows[] = {
    {Placement::window, 12, 0, 156, 0x020B1D2C}, {Placement::window, 4, 0, 864, 0x020B1D0C},
    {Placement::window, 12, 0, 1, 0x020B13E4, 32}, {Placement::window, 12, 0, 9, 0x020B13F0, 36},
    {Placement::window, 8, 0, 160, 0x020B1D38, 36, 9196}, {Placement::window, 8, 0, 176, 0x020B1D38, 36, 9200},
    {Placement::window, 8, 0, 192, 0x020B1D38, 36, 9204}, {Placement::window, 8, 0, 208, 0x020B1D38, 36, 9208},
    {Placement::window, 8, 0, 224, 0x020B1D38, 36, 9212}, {Placement::window, 8, 0, 240, 0x020B1D38, 36, 9216},
    {Placement::window, 8, 0, 256, 0x020B1D38, 36, 9220}, {Placement::window, 8, 0, 272, 0x020B1D38, 36, 9224},
    {Placement::window, 8, 0, 288, 0x020B1D38, 36, 9228}, {Placement::window, 8, 0, 304, 0x020B1D38, 36, 9232},
    {Placement::window, 8, 0, 320, 0x020B1D38, 36, 9236}, {Placement::window, 8, 0, 336, 0x020B1D38, 36, 9240},
    {Placement::window, 8, 0, 352, 0x020B1D38, 36, 9244}, {Placement::window, 8, 0, 368, 0x020B1D38, 36, 9248},
    {Placement::window, 8, 0, 384, 0x020B1D38, 36, 9252}, {Placement::window, 8, 0, 400, 0x020B1D38, 36, 9256},
    {Placement::window, 8, 0, 416, 0x020B1D38, 36, 9260}, {Placement::window, 8, 0, 432, 0x020B1D38, 36, 9264},
    {Placement::window, 8, 0, 448, 0x020B1D38, 36, 9268}, {Placement::window, 8, 0, 464, 0x020B1D38, 36, 9272},
    {Placement::window, 13, 0, 512, 0x020B1D44}, {Placement::window, 13, 0, 528, 0x020B1D44, 1},
    {Placement::window, 13, 0, 569, 0x020B13FC, 1},
};

// One ware on a page, 32 bytes.
struct Tile {
    int16_t id = 0;                    // +0
    uint16_t count = 0;                // +2, how many minerals the player has
    int32_t price = 0;                 // +4
    std::array<int16_t, 4> traits{};   // +8; the equipment has one for each page
    uint8_t index = 0;                 // +16
    bool mark = false;                 // +17, bought or not for sale
    uint8_t palette = 0;               // +19, of the name's frame and the icon
    uint32_t name = 0, title = 0, description = 0;  // +20, +24, +28: texts

    int16_t trait(unsigned page) const { return traits[page]; }
};

// What the pictures read of the shop's data at work+0x11BB4.
struct Screen {
    enum Pen : uint16_t { held = 1, overBox = 2, box = 32 };
    uint32_t placing = 0;          // +0
    uint16_t step = 0;             // +4
    uint16_t message = 0;          // +6, a question or a refusal shows
    uint16_t locked = 0;           // +8
    uint16_t chosen = 0;           // +10
    uint16_t pen = 0;              // +12
    int16_t boxNumber = 0;         // +16, the box under the pen
    uint8_t page = 0;              // +18
    uint8_t yes = 0;               // +20
    std::array<Tile, 2> shown{};   // the chosen ware of the page, by the two pointers at +44 + 2184 * page
    std::array<Tile, 68> tiles{};  // +52 + 2184 * page
    int16_t x = 0, y = 0;          // +8780, the chosen ware
    std::array<uint16_t, 2> drop{};  // +8804, the box's place
    int16_t scroll = 0, scrollStart = 0;  // +8816, +8820

    bool busy() const { return message || locked; }
};

struct ShopHost {
    ScreenHost screen;
    std::function<void(uint32_t to, unsigned bytes)> blank;                // 02042554, zeros in video memory
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> move;  // 02042568
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> show;  // 02042738
    std::function<void(uint32_t buffer, unsigned bytes)> erase;            // 020426A4
    std::function<int(uint32_t text, unsigned font)> width;                // 02021C3C
    std::function<int(unsigned message)> messageWidth;                     // 0201E184, then 02021C3C
    enum Icons : uint32_t { items = 0x02022310, equipment = 0x020221B8, minerals = 0x02022454 };
    std::function<void(Icons, uint16_t id, uint32_t layer, unsigned tile)> icon;
    std::function<void(unsigned layer, unsigned at, unsigned palette)> palette;  // 02095974, 4 by 4 tiles
    uint16_t pen = 0;                                                      // 02089BD6: 4 pressed, 8 released

    // 02089CF0: where the tiles of a layer are, and one of them.
    uint32_t tiles(uint32_t layer, unsigned tile = 0) const { return screen.word(0x02089CF0 + 28 * layer) + 32 * tile; }
};

namespace pictures {
constexpr uint32_t idle = 0x0206EDF4;
constexpr uint32_t itemLayer = 12;

inline void play(Sprite& s, uint32_t script) { s.wait = 1, s.script = script; }
inline void hide(Sprite& s) { s.cell = 0, s.script = idle; }

// Beside the chosen ware, but not below 154.
inline void follow(Sprite& s, const Screen& r, int dx = 0, int dy = 0) {
    const int y = std::min<int>(int16_t(r.y - int16_t(r.scroll - r.scrollStart)), 154);
    s.x = (r.x + dx) * 65536, s.y = (y + dy) * 65536;
}

// 020973A0: a line of text in the middle of `columns` tiles, straight into video memory.
inline void label(uint32_t buffer, uint32_t text, uint32_t to, unsigned columns, unsigned bytes, const ShopHost& host) {
    host.erase(buffer, bytes);
    if (text) {
        const int free = int(columns * 8) - host.width(text, 1);
        host.screen.text(buffer, text, {1, columns, 1, uint16_t(free / 2), 0});
    }
    host.show(buffer, to, bytes);
}

// 02097884: seven digits of 8 by 16. The digits are in the layer from tile 80 on, those of the player's money (02097B8C) in the next one from 144.
inline void money(const Window& w, int32_t value, const ShopHost& host, uint32_t layer = itemLayer, unsigned from = 80) {
    const auto digit = [&](unsigned d, unsigned at) {
        const unsigned tile = uint16_t(w.row + at);
        host.move(host.tiles(layer, from + d), host.tiles(layer, tile), 32);
        host.move(host.tiles(layer, from + 32 + d), host.tiles(layer, tile + 32), 32);
    };
    value = std::min(value, 9999999);
    host.blank(host.tiles(layer, w.row), 224);
    host.blank(host.tiles(layer, w.row + 32), 224);
    digit(0, 6);
    const auto digits = screens::digits<7>(uint32_t(value));
    if (value)
        for (unsigned i = 0; i < 7; ++i)
            if (digits[i] < 10) digit(digits[i], i);
}

// 0209F060 and 020A21F0: a number of 8 by 8 digits after its sign, on `Count` + 1 tiles. The one of
// three digits is not made for a number below zero: it takes tiles in front of the digits.
template <std::size_t Count>
void trait(int value, unsigned tile, const ShopHost& host) {
    host.blank(host.tiles(itemLayer, uint16_t(tile)), 32 * (Count + 1));
    host.move(host.tiles(itemLayer, 16), host.tiles(itemLayer, uint16_t(tile + Count)), 32);
    int limit = 1;
    for (std::size_t i = 1; i < Count; ++i) limit *= 10;
    bool started = false;
    for (unsigned i = 0; i < Count; ++i, limit /= 10) {
        const int digit = value / limit % 10;
        started |= digit != 0;
        if (started) host.move(host.tiles(itemLayer, unsigned(16 + digit)), host.tiles(itemLayer, uint16_t(tile + i + 1)), 32);
    }
}
inline void sign(int value, unsigned tile, const ShopHost& host) {
    if (value) host.move(host.tiles(itemLayer, value < 0 ? 27 : 26), host.tiles(itemLayer, tile), 32);
}

// 020A20B0: what a mineral adds to a trait. 0x7FFF is a word of three tiles.
inline void mineralTrait(int value, unsigned tile, const ShopHost& host) {
    if (value == 0 || value == 0x7FFF) {
        for (unsigned i = 0; i < 3; ++i)
            host.move(host.tiles(itemLayer, value ? 28 + i : 27), host.tiles(itemLayer, tile + i), 32);
    } else {
        trait<2>(value < 0 ? -value : value, tile, host);
        sign(value, tile, host);
    }
}

// 0209F254: a bar of `width` pixels in tiles of the layer.
inline void bar(const Window& w, int width, const ShopHost& host) {
    const int full = width / 8;
    for (int i = 0; i < full; ++i) host.move(host.tiles(w.layer, 103), host.tiles(w.layer, unsigned(w.row + i)), 32);
    if (width % 8 > 0)
        host.move(host.tiles(w.layer, unsigned(96 + width % 8)), host.tiles(w.layer, unsigned(w.row + full)), 32);
}

// 0209E6F8: the arrow at the end of a trait's bar, for more or for less than now.
inline void barEnd(Sprite& s, unsigned index, int now, int then) {
    const int end = int16_t(now / 12), change = int16_t((now - then) / 12);
    s.x = int32_t(uint32_t(s.words[0] + (now < then ? int16_t(end) : int16_t(end) - change) + 1) << 16);
    s.cell = index;
}

// The five boxes for an amount and the pen's three places open and close with the same steps.
inline void close(Sprite& s) { s.wait = 1, hide(s), s.words[0] = 0; }
inline void open(Sprite& s, uint32_t script) {
    if (!s.words[0]) play(s, script), s.words[0] = 1;
}

// Which ware the grid's window shows after scrolling.
inline const Tile& gridTile(const Screen& r, uint16_t place) {
    return r.tiles[unsigned(r.scroll / 48 / 4 * 5 + place)];
}

inline void picture(const Window& w, ShopHost::Icons icons, uint16_t id, const ShopHost& host) {
    if (!id) host.blank(host.tiles(w.layer, w.row), 512);
    else host.icon(icons, id, w.layer, w.row);
}

// Where a place of the grid is in the map of layer 20: four of five rows fit into one screen of tiles.
inline uint32_t gridCell(uint32_t place) { return place % 5 * 6 + place / 5 * 192 + 33; }

// A description of five lines.
inline void describe(const Window& w, uint32_t text, unsigned bytes, const ShopHost& host) {
    host.erase(w.field2C, bytes);
    host.screen.text(w.field2C, text, {0, 28, 5, 16, 0});
}
inline void showText(const Window& w, unsigned bytes, const ShopHost& host) {
    host.show(w.field2C, host.tiles(w.layer, w.row), bytes);
}
inline void showNone(const Window& w, unsigned bytes, const ShopHost& host) {
    host.erase(w.field2C, bytes);
    showText(w, bytes, host);
}
} // namespace pictures

inline bool runSprite(uint32_t callback, Sprite& s, const Screen& r, const ShopHost& host) {
    using namespace pictures;
    struct Fixed { uint32_t setup, cell; };
    static constexpr Fixed fixed[] = {
        {0x02096A2C, 0x020ADAC0}, {0x02096A3C, 0x020ADAAC}, {0x02096A4C, 0x020ADA98}, {0x02096A5C, 0x020ADB7C},
        {0x0209BE8C, 0x020AE568}, {0x0209E6A8, 0x020AE7AC}, {0x0209E6B8, 0x020AE798}, {0x0209E6C8, 0x020AE7C0},
        {0x0209E6D8, 0x020AE790}, {0x0209E6E8, 0x020AE7D4}, {0x0209E924, 0x020AE878}, {0x0209E934, 0x020AE8A0},
        {0x0209E944, 0x020AE88C}, {0x020A1660, 0x020AEB10}, {0x020A1670, 0x020AEB08}, {0x020A1680, 0x020AEB00}};
    for (const auto& entry : fixed)
        if (callback == entry.setup) return s.cell = entry.cell, true;

    // The dragged ware in the shop's own copy: a sprite with the palette of the ware's kind.
    struct Dragged { uint32_t setup, tag, source; bool colored; };
    static constexpr Dragged dragged[] = {{0x0209A294, 0x020B1934, 0x020AE520, false}, {0x0209C06C, 0x020B19EC, 0x020AE750, true},
                                          {0x0209EB3C, 0x020B1B34, 0x020AE8C8, true}, {0x020A1C30, 0x020B1CB8, 0x020AEC08, true}};
    const auto& screen = host.screen;
    const auto& ware = r.shown[0];
    for (const auto& entry : dragged) {
        if (callback != entry.setup) continue;
        s.buffer = screen.buffer(26, entry.tag);
        screen.copy(s.buffer, entry.source, 26);
        if (entry.colored)  // 02095A08
            for (unsigned part = 1; part <= 4; ++part) {
                const auto tile = uint16_t(ware.palette << 12 | (screen.half(entry.source + 6 * part) & 0xFFF));
                screen.write(s.buffer + 6 * part, &tile, 1);
            }
        s.cell = 0;
        return true;
    }

    switch (callback) {
    // The three coins of the amount slide by 12 pixels for each step of the box, in eight frames.
    case 0x02096BA4:
        s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t(s.y >> 16);
        s.words = {uint16_t(r.boxNumber), 0, 8, 0};
        s.bytes48[0] = uint8_t(r.placing);
        return true;
    case 0x02096A6C: {
        auto& [last, step, frames, moving] = s.words;
        if (uint16_t(r.boxNumber) != last) {
            s.x = int32_t((s.field38 + step * 12u) << 16), s.y = int32_t((s.field3C - step * 12u) << 16);
            s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t(s.y >> 16);
            step = uint16_t(uint16_t(r.boxNumber) - last);
            frames = 0, moving = 1, last = uint16_t(r.boxNumber);
        }
        if (moving) {
            if (++frames >= 8) moving = 0;
            else if (frames % 2) {
                s.x = int32_t(uint32_t(s.x) + (step * 3u << 16));
                s.y = int32_t(uint32_t(s.y) - (step * 3u << 16));
            }
        }
        const unsigned coin = s.bytes48[0];
        s.cell = screen.word(0x020B12C4 + 20 * coin + (coin == unsigned(r.boxNumber) ? 4 * (frames >> 1) : 0));
        return true;
    }
    // A hint to use the box.
    case 0x02096C44: s.words[0] = 0, hide(s); return true;
    case 0x02096BE8:
        if (!(r.pen & Screen::box)) s.words[0] = 1, hide(s);
        else if (s.words[0]) s.words[0] = 0, play(s, 0x020ADCB8);
        return true;
    case 0x02096D38:  // the button back
        s.field38 = r.placing;
        s.words = {uint16_t(s.x >> 16), uint16_t(s.y >> 16), 0, 0};
        s.cell = 0x020ADD2C;
        return true;
    // The mark on a ware.
    case 0x02096EDC: s.words[0] = uint16_t(r.placing), s.cell = 0; return true;
    case 0x02096D78: {
        const auto& tile = r.tiles[unsigned(int16_t(r.scroll / 48 / 4 * 5 + int16_t(s.words[0])) % 65)];
        s.cell = 0;
        if (tile.id && tile.mark) {
            s.x = (tile.index % 5 * 48 + 24) * 65536;
            s.y = int16_t(tile.index / 5 * 48 + 24 - int16_t(r.scroll - r.scrollStart)) * 65536;
            s.cell = 0x020ADD48;
        }
        return true;
    }
    // The boxes light up under the dragged ware.
    case 0x02096FA8: s.field38 = r.placing, s.cell = 0, s.words[0] = 0; return true;
    case 0x02096F48:
        if ((r.pen & 3) == 3 && r.boxNumber == int32_t(s.field38)) open(s, screen.entry(0x020B1324, s.field38));
        else close(s);
        return true;
    case 0x0209762C: s.cell = 0, s.words[0] = 0; return true;
    case 0x020975BC:
        if ((r.pen & 3) == 3) open(s, 0x020AE0F4), s.x = r.drop[0] * 65536, s.y = r.drop[1] * 65536;
        else close(s);
        return true;
    // Rings on the chosen ware: while it is held, and after two seconds of it.
    case 0x02097084: case 0x020A1F48: hide(s); return true;
    case 0x02096FC4:
        if (r.busy()) return true;
        if (r.pen & Screen::held) play(s, 0x020ADF70);
        else hide(s);
        follow(s, r);
        return true;
    case 0x020A1E74:
        if (r.busy()) return true;
        if (r.pen & Screen::held) {
            if (host.pen & 4) play(s, 0x020AECE4);
        } else if (host.pen & 8) hide(s);
        s.x = r.x * 65536, s.y = int16_t(r.y - int16_t(r.scroll - r.scrollStart)) * 65536;
        return true;
    case 0x02097864: s.words[0] = 0, s.wait = 0, hide(s); return true;
    case 0x02097750:
        if (r.busy()) return true;
        if (!(r.pen & Screen::held)) s.words[0] = s.words[2] = 0, hide(s);
        else if (s.words[0] == 0) {
            if (++s.words[2] >= 119) s.words[0] = 1;
        } else if (s.words[0] == 1) play(s, 0x020AE230), s.words[0] = 2;
        follow(s, r, 0, -22);
        return true;
    // Its name, above it.
    case 0x020971E8:
        s.buffer = screen.buffer(256, 0x020B1360);
        s.words[0] = uint16_t(ware.id), s.cell = 0;
        return true;
    case 0x0209709C:
        if (r.busy()) return true;
        if (r.pen & Screen::held) {
            s.cell = 0x020ADFA8;
            label(s.buffer, ware.name, screen.word(0x02089E5C) + 17920, 8, 256, host);
            s.words[0] = uint16_t(ware.id);
        } else if (host.pen & 8) s.cell = 0;
        follow(s, r, -32, 22);
        return true;
    case 0x020974EC:
        s.buffer = screen.buffer(34, 0x020B1394);
        screen.copy(s.buffer, 0x020ADFD4, 34);
        s.words[0] = uint16_t(ware.id), s.cell = 0;
        return true;
    case 0x02097434:
        if (r.message) return true;
        if (r.pen & Screen::held) s.cell = s.buffer, s.words[0] = uint16_t(ware.id);
        else if (host.pen & 8) s.cell = 0;
        follow(s, r);
        return true;
    // Its name on the upper screen.
    case 0x0209734C: s.buffer = screen.buffer(512, 0x020B1374), s.words[1] = 0, s.cell = 0x020ADFB8; return true;
    case 0x02097248:
        if (!r.busy()) label(s.buffer, r.chosen ? ware.title : 0, screen.word(0x02089E40) + 1536, 16, 512, host);
        return true;
    // The cursor of a question, on yes (1) or no (0).
    case 0x020976C8: s.words[0] = uint16_t(r.placing), s.words[1] = 0, hide(s); return true;
    case 0x020976F0: s.words[0] = uint16_t(r.placing), s.words[1] = s.words[2] = 1, hide(s); return true;
    case 0x0209763C:
        if (r.step != s.words[0] || r.yes != s.words[1]) hide(s), s.words[2] = 1;
        else if (s.words[2]) play(s, 0x020AE17C), s.words[2] = 0;
        return true;
    case 0x02097744: s.cell = 0; return true;  // the frame of a message
    case 0x02097720: s.cell = r.message ? 0x020AE1BC : 0; return true;
    // The number of a mineral, on its icon: tens and ones.
    case 0x020A1E1C:
        s.bytes48[0] = uint8_t(r.placing), s.bytes48[1] = 0;
        if (s.bytes48[0] < 2) s.words[0] = s.bytes48[0] ? 30 : 25, s.words[1] = uint16_t(-14);
        s.cell = 0;
        return true;
    case 0x020A1CA8:
        if (r.busy()) return true;
        if (!(r.pen & Screen::held)) s.cell = 0;
        else if (host.pen & 4) s.cell = screen.entry(0x020B1CE4, s.bytes48[0] ? ware.count % 10u : ware.count % 100u / 10);
        s.x = int32_t(uint32_t(r.x + s.words[0]) << 16);
        s.y = int32_t(uint32_t(r.y + s.words[1] - int16_t(r.scroll - r.scrollStart)) << 16);
        return true;
    // The pages of the equipment.
    case 0x0209EBF8: case 0x0209EC14: s.cell = screen.entry(0x020B1B7C, r.page); return true;
    // The ends of the three bars, each for one page. `placing` is the address of the value now.
    case 0x0209E88C: case 0x0209E8BC: case 0x0209E8F0:
        s.field38 = r.placing;
        s.words[0] = uint16_t(s.x >> 16);
        s.words[1] = callback == 0x0209E88C ? 0 : callback == 0x0209E8BC ? 1 : 3;
        s.words[2] = callback == 0x0209E88C ? 30 : callback == 0x0209E8BC ? 15 : 100;
        s.cell = 0;
        return true;
    case 0x0209E810:
        if (r.chosen && r.page == s.words[1]) {
            const auto now = int16_t(screen.half(s.field38) + s.words[2]);
            const auto then = int16_t(r.shown[0].trait(r.page) + s.words[2]);
            barEnd(s, screen.word(0x020B1B08 + 8 * s.words[1] + (now < then ? 0 : 4)), now, then);
        } else s.cell = 0;
        return true;
    default: return false;
    }
}

inline bool runWindow(uint32_t callback, Window& w, const Screen& r, const ShopHost& host) {
    using namespace pictures;
    const auto& screen = host.screen;

    // Questions and refusals. The frame callback takes the text away again.
    struct Question { uint32_t setup; uint16_t text, yes, no; };
    static constexpr Question questions[] = {
        {0x02097FDC, 0x4F9, 0, 0}, {0x020980A0, 0x4F6, 0x4F7, 0x4F8}, {0x02098274, 0x4F5, 0, 0}, {0x02098338, 0x4F2, 0x4F3, 0x4F4},
        {0x0209850C, 0x4F1, 0, 0}, {0x020985D0, 0x4F0, 0, 0}, {0x02098690, 0x4ED, 0x4EE, 0x4EF}};
    for (const auto& q : questions) {
        if (callback != q.setup) continue;
        w.field2C = screen.buffer(5120, 0x020B145C);
        w.field3C = 0;
        screen.message(w.field2C, q.text, {0, 29, 5, 16, 0});
        if (q.yes) {
            screen.message(w.field2C, q.yes, {0, 29, 5, uint16_t(60 - host.messageWidth(q.yes) / 2), 28});
            screen.message(w.field2C, q.no, {0, 29, 5, uint16_t(180 - host.messageWidth(q.no) / 2), 28});
        }
        showText(w, 5120, host);
        return true;
    }

    // The grid's 20 icons and the two of the chosen ware on the upper screen.
    struct Icons { uint32_t gridSetup, grid, shownSetup, shown; ShopHost::Icons icons; };
    static constexpr Icons icons[] = {
        {0x0209A4E0, 0x0209A42C, 0x0209A68C, 0x0209A624, ShopHost::items},
        {0x0209C324, 0x0209C284, 0x0209C4F4, 0x0209C48C, ShopHost::items},
        {0x0209F4F8, 0x0209F458, 0x0209F6C8, 0x0209F660, ShopHost::equipment},
        {0, 0, 0x020A2538, 0x020A24D0, ShopHost::minerals}};
    for (const auto& entry : icons) {
        if (callback == entry.shownSetup) {
            w.field3C = uint16_t(r.placing), w.field3E = uint16_t(r.shown[w.field3C].id);
            w.size = 0;
            host.icon(entry.icons, w.field3E, w.layer, w.row);
            return true;
        }
        if (callback == entry.shown) {
            const auto id = uint16_t(r.shown[w.field3C].id);
            if (w.field3E != id) host.icon(entry.icons, id, w.layer, w.row), w.field3E = id;
            return true;
        }
        if (!callback || (callback != entry.gridSetup && callback != entry.grid)) continue;
        const bool setup = callback == entry.gridSetup;
        if (setup) {
            w.field3C = uint16_t(r.placing), w.size = 0;
            w.field34 = gridCell(r.placing);
        }
        // Only the items do not scroll after the setup. The palette is always that of the first rows.
        const auto id = uint16_t(callback == 0x0209A42C ? r.tiles[w.field3C].id : gridTile(r, w.field3C).id);
        if (!setup && w.field3E == id) return true;
        w.field3E = id;
        picture(w, entry.icons, id, host);
        if (id) host.palette(20, w.field34, r.tiles[w.field3C].palette);
        return true;
    }

    // The descriptions of the wares with `field3C` for an empty one.
    const uint32_t text = r.shown[0].description;
    const auto description = [&] {
        if (r.chosen && w.field3C == 1) {
            // A place for equipment can be empty. The text before stays then.
            if (callback == 0x0209C0E4 || text) describe(w, text, 4480, host), showText(w, 4480, host);
            else host.erase(w.field2C, 4480);
            w.field3C = 0;
        } else if (!r.chosen && w.field3C == 0) {
            showNone(w, 4480, host);
            w.field3C = 1;
        }
    };
    switch (callback) {
    case 0x0209C0E4: case 0x0209EEB8: description(); return true;
    case 0x0209C200: case 0x0209EFDC:
        w.field2C = screen.buffer(4480, callback == 0x0209C200 ? 0x020B1A0C : 0x020B1B98);
        showNone(w, 4480, host);
        w.field3C = 1;
        return true;
    case 0x0209A3EC: w.field2C = screen.buffer(4608, 0x020B1950); return true;
    case 0x020A1FDC: w.field2C = screen.buffer(4480, 0x020B1D18); return true;
    case 0x0209A2F0:
        if (r.pen & Screen::held) describe(w, text, 4608, host), showText(w, 4608, host);
        else if (!r.chosen) showNone(w, 4608, host);
        return true;
    case 0x020A1F60:
        if (!r.chosen) showNone(w, 4480, host);
        else if (text) describe(w, text, 4480, host), showText(w, 4480, host);
        else host.erase(w.field2C, 4480);
        return true;

    case 0x02097F60:
        if (r.message || w.field3C) return true;
        host.erase(w.field2C, 5120), showText(w, 5120, host);
        w.field3C = 1, w.wait = 1, w.script = 0x020AE2D0;
        return true;

    // The price: always, or only for a chosen ware. `field34` is the address of the value.
    case 0x02097AEC: w.field34 = r.placing, w.field38 = 0, w.field3C = 0, money(w, 0, host); return true;
    case 0x02097A4C: {
        const uint32_t value = screen.word(w.field34);
        if (value != w.field38) money(w, int32_t(value), host), w.field38 = value;
        return true;
    }
    case 0x02097A88:
        if (r.chosen) {
            if (!w.field3C) money(w, int32_t(screen.word(w.field34)), host);
            w.field3C = 1;
        } else {
            if (w.field3C == 1) money(w, 0, host);
            w.field3C = 0;
        }
        return true;

    // The equipment's traits now, what the chosen piece changes, and the difference as a bar. A bar is one
    // pixel for 12 points.
    case 0x0209F198: case 0x0209F444: w.field34 = w.field38 = 0, w.field3C = 0; return true;
    case 0x0209F238: w.field34 = r.placing, w.field38 = 0, w.field3C = 0; return true;
    case 0x0209F3BC: w.field34 = r.placing, w.field3C = 30; return true;
    case 0x0209F3D4: w.field34 = r.placing, w.field3C = 15; return true;
    case 0x0209F3EC: w.field34 = r.placing, w.field3C = 100; return true;
    case 0x0209F180: trait<3>(int16_t(screen.half(w.data)), w.row, host); return true;
    case 0x0209F1AC: {
        const int value = r.chosen ? r.shown[0].trait(r.page) : 0;
        trait<3>(value, w.row, host), sign(value, w.row, host);
        return true;
    }
    case 0x0209F404: bar(w, int16_t(int16_t(screen.half(w.data)) / 12), host); return true;
    case 0x0209F314:
        if (r.chosen) {
            const int change = (int16_t(screen.half(w.field34)) - r.shown[0].trait(r.page)) / 12;
            bar(w, int16_t(change < 0 ? -change : change), host);
        } else host.blank(host.tiles(w.layer, w.row), 320);
        return true;

    // What a mineral gives.
    case 0x020A2380: return true;
    case 0x020A2300: {
        for (unsigned i = 0; i < 3; ++i)
            mineralTrait(r.chosen ? r.shown[0].traits[2 - i] : 0, uint16_t(w.row + 32 * i), host);
        return true;
    }
    // The minerals' grid has a list of its own, {id, palette, place}, that follows the scrolling (0209F76C).
    case 0x020A2408:
        w.field3C = screen.half(w.data), w.size = 0;
        w.field34 = gridCell(screen.half(w.data + 2) >> 8);
        picture(w, ShopHost::minerals, w.field3C, host);
        return true;
    case 0x020A2384:
        if (const uint16_t id = screen.half(w.data); w.field3C != id) {
            picture(w, ShopHost::minerals, id, host);
            w.field3C = id;
        }
        return true;
    default: return false;
    }
}

} // namespace spectrobes::shops
