// The scaled and mirrored sprites of the field's scenes.
#pragma once

#include <cassert>
#include <cstring>
#include <map>
#include <vector>

#include "../game/map/field_sprites.hpp"

namespace field_sprites_test {
using namespace spectrobes::field_sprites;
inline Fixed readFixed(const uint8_t* p) {
    Fixed s;
    uint32_t scaled;
    auto get = [&](auto& to, int at) { std::memcpy(&to, p + at, sizeof to); };
    get(s.active, 0), get(s.cell, 0x10), get(s.x, 0x14), get(s.y, 0x18), get(scaled, 0x24), get(s.width, 0x28), get(s.block, 0x2A);
    get(s.height, 0x2C), get(s.scaleX, 0x30), get(s.scaleY, 0x34), get(s.palette, 0x38), get(s.tile, 0x3A), get(s.flags, 0x3E);
    s.scaled = scaled;
    return s;
}
inline Streamed readStreamed(const uint8_t* p) {
    Streamed s;
    uint32_t transformed;
    auto get = [&](auto& to, int at) { std::memcpy(&to, p + at, sizeof to); };
    get(s.active, 0), get(s.cell, 0x10), get(s.source, 0x14), get(s.tile, 0x1C), get(transformed, 0x20), get(s.shown, 0x26), get(s.scaleX, 0x28);
    get(s.scaleY, 0x2C), get(s.mirrored, 0x30), get(s.x, 0x34), get(s.y, 0x38), get(s.flags, 0x46), get(s.palette, 0x4B);
    s.transformed = transformed;
    return s;
}
inline void testFieldSprites() {
    const std::vector<uint16_t> picture{1, 0, 64, 0x00F8, 0x41F8, 0}; // one part of 16 by 16 pixels at -8, -8
    auto half = [&](uint32_t at) { return picture[(at - 0x1000) / 2]; };
    std::map<uint32_t, uint16_t> memory;
    auto write = [&](uint32_t at, uint16_t v) { memory[at] = v; };
    Screens screens;
    screens.cursor = {buffers, buffers + 1024};
    screens.nextTile = {10, 20};
    screens.tileUnit = {32, 32};
    std::vector<Streamed> list(2);
    for (auto& s : list) s.active = 1, s.cell = 0x1000, s.x = 100 << 16, s.y = 50 << 16;
    list[1].transform(1, 4096, 4096);
    assert(!list[1].transformed);
    draw(list, 0, {}, screens, half, write);
    assert(memory[buffers] == 42 && memory[buffers + 2] == (0x4000 | 92) && memory[buffers + 10] == (0x5000 | 92));
    assert(list[1].tile == 12 && screens.nextTile[0] == 14 && screens.cursor[0] == buffers + 16);
    list[0].transform(0, 8192, 8192);
    draw(list, 0, {}, screens, half, write);
    assert(memory[buffers + 6] == 128 && memory[buffers + 30] == 128); // half a step in the picture for each pixel
    list[0].flags = 2;
    settle(list);
    assert(!list[0].active && list[1].active);
}
} // namespace field_sprites_test

#ifdef REFERENCE_TEST
// screens: cursors, next tiles, tiles, units (two each). Returns the number of transfers.
extern "C" int fieldSpritesDraw(int kind, int count, uint8_t* records, unsigned first, int scrollX, int scrollY, uint8_t* ram, uint32_t* v, uint32_t* transfers) {
    using namespace field_sprites_test;
    Screens screens;
    for (int i = 0; i < 2; ++i)
        screens.cursor[i] = v[i], screens.nextTile[i] = uint16_t(v[2 + i]), screens.tiles[i] = v[4 + i], screens.tileUnit[i] = int(v[6 + i]);
    auto half = [&](uint32_t at) { uint16_t w; std::memcpy(&w, ram + (at - 0x02000000), 2); return w; };
    auto write = [&](uint32_t at, uint16_t w) { std::memcpy(ram + (at - 0x02000000), &w, 2); };
    const Scroll scroll{int16_t(scrollX), int16_t(scrollY)};
    int moved = 0;
    if (kind == 0) {
        std::vector<Fixed> list;
        for (int i = 0; i < count; ++i) list.push_back(readFixed(records + 92 * i));
        draw(list, first, scroll, screens, half, write);
        settle(list);
        for (int i = 0; i < count; ++i) std::memcpy(records + 92 * i, &list[i].active, 4), records[92 * i + 0x3E] = list[i].flags;
    } else {
        std::vector<Streamed> list;
        for (int i = 0; i < count; ++i) list.push_back(readStreamed(records + 104 * i));
        draw(list, first, scroll, screens, half, write);
        uploadTiles(list, screens, half, [&](uint32_t from, uint32_t to, uint32_t size) {
            transfers[3 * moved] = from, transfers[3 * moved + 1] = to, transfers[3 * moved++ + 2] = size;
        });
        settle(list);
        for (int i = 0; i < count; ++i) {
            uint8_t* p = records + 104 * i;
            std::memcpy(p, &list[i].active, 4), std::memcpy(p + 0x1C, &list[i].tile, 2), std::memcpy(p + 0x26, &list[i].shown, 2);
            p[0x46] = list[i].flags;
        }
    }
    for (int i = 0; i < 2; ++i) v[i] = screens.cursor[i], v[2 + i] = screens.nextTile[i];
    return moved;
}
extern "C" void fieldSpritesTransform(uint32_t mirror, int across, int down, int* out) {
    spectrobes::field_sprites::Streamed s;
    s.transform(mirror, across, down);
    out[0] = s.transformed, out[1] = int(s.mirrored), out[2] = s.scaleX, out[3] = s.scaleY;
}
#endif
