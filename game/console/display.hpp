// Draws one screen of the DS on the processor, for tests of renderer.hpp, which the app uses. Not here yet: 3D,
// windows and mosaic, which the scenes that run so far do not use.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "../graphics/display_registers.hpp"
#include "memory.hpp"

namespace app {

struct Display {
    static constexpr int width = 256, height = 192;
    using Pixels = std::array<uint32_t, width * height>;  // 0xAABBGGRR

    static void draw(Memory& m, bool lower, const spectrobes::ScreenRegisters& r, Pixels& out) {
        const uint8_t* palette = m.at(lower ? 0x05000400 : 0x05000000, 0x400);
        const uint8_t* tiles = m.at(lower ? 0x06200000 : 0x06000000, 0x20000);
        const uint8_t* objects = m.at(lower ? 0x06600000 : 0x06400000, 0x20000);
        const uint8_t* table = m.at(lower ? 0x07000400 : 0x07000000, 0x400);
        const auto half = [](const uint8_t* p) { return unsigned(p[0] | p[1] << 8); };
        const auto color = [&](unsigned index) { return half(palette + 2 * index) & 0x7FFF; };

        for (int y = 0; y < height; ++y) {
            // The two topmost pixels of each column. The key sorts by priority, then sprites before layers.
            struct Pixel { uint8_t key = 0xFF, layer = 5; uint16_t color = 0; bool translucent = false; };
            std::array<Pixel, width> top, below;
            top.fill({0xFF, 5, uint16_t(color(0)), false}), below = top;
            const auto put = [&](int x, Pixel p) {
                if (p.key < top[x].key) below[x] = top[x], top[x] = p;
                else if (p.key < below[x].key) below[x] = p;
            };

            for (unsigned layer = 0; layer < 4; ++layer) {
                if (!(r.control >> (8 + layer) & 1)) continue;
                const unsigned c = r.layers[layer];
                if (layer == 3 && (r.control & 7) >= 3) {  // a picture of 16-bit colors, never turned or moved
                    for (int x = 0; x < width && (c & 0x84) == 0x84; ++x) {
                        const unsigned v = half(tiles + (((c >> 8 & 7) * 0x4000 + 2 * (y * width + x)) & 0x1FFFF));
                        if (v & 0x8000) put(x, {uint8_t((c & 3) * 8 + 4), 3, uint16_t(v & 0x7FFF), false});
                    }
                    continue;
                }
                const unsigned base = (c >> 2 & 15) * 0x4000, map = (c >> 8 & 31) * 0x800;
                if (layer + (r.control & 7) >= 4 && (r.control & 7) != 3) {  // a turned layer: tiles of 256 colors and a map of bytes
                    const auto& turn = r.turns[layer - 2];
                    const int size = 128 << (c >> 14);
                    for (int x = 0; x < width; ++x) {
                        int u = (turn.x + turn.xx * x + turn.xy * y) >> 8, v = (turn.y + turn.yx * x + turn.yy * y) >> 8;
                        if (c & 0x2000) u &= size - 1, v &= size - 1;
                        if (u < 0 || v < 0 || u >= size || v >= size) continue;
                        const unsigned tile = tiles[(map + unsigned(v / 8 * (size / 8) + u / 8)) & 0x1FFFF];
                        const unsigned index = tiles[(base + 64 * tile + unsigned(v % 8 * 8 + u % 8)) & 0x1FFFF];
                        if (index) put(x, {uint8_t((c & 3) * 8 + 1 + layer), uint8_t(layer), uint16_t(color(index)), false});
                    }
                    continue;
                }
                const bool wide = c & 0x4000, tall = c & 0x8000, bytes = c & 0x80;
                const unsigned v = (y + r.offsets[2 * layer + 1]) & (tall ? 511 : 255);
                for (int x = 0; x < width; ++x) {
                    const unsigned u = (x + r.offsets[2 * layer]) & (wide ? 511 : 255);
                    const unsigned block = (u >> 8) + (v >> 8) * (wide ? 2 : 1);
                    const unsigned entry = half(tiles + ((map + 0x800 * block + 2 * ((v >> 3 & 31) * 32 + (u >> 3 & 31))) & 0x1FFFF));
                    const unsigned tx = entry & 0x400 ? 7 - (u & 7) : u & 7, ty = entry & 0x800 ? 7 - (v & 7) : v & 7;
                    const unsigned tile = entry & 0x3FF;
                    unsigned index;
                    if (bytes) index = tiles[(base + 64 * tile + 8 * ty + tx) & 0x1FFFF];
                    else index = tiles[(base + 32 * tile + 4 * ty + tx / 2) & 0x1FFFF] >> (tx & 1) * 4 & 15;
                    if (index) put(x, {uint8_t((c & 3) * 8 + 1 + layer), uint8_t(layer), uint16_t(color(bytes ? index : (entry >> 12) * 16 + index)), false});
                }
            }

            // The first sprite in the table wins, and its priority counts against the layers only.
            if (r.control >> 12 & 1) {
                std::array<Pixel, width> line{};
                for (unsigned i = 0; i < 128; ++i) {
                    const unsigned a0 = half(table + 8 * i), a1 = half(table + 8 * i + 2), a2 = half(table + 8 * i + 4);
                    const bool turned = a0 & 0x100, doubled = a0 & 0x200;
                    if (doubled && !turned) continue;  // hidden
                    constexpr uint8_t widths[3][4] = {{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
                    constexpr uint8_t heights[3][4] = {{8, 16, 32, 64}, {8, 8, 16, 32}, {16, 32, 32, 64}};
                    const unsigned shape = a0 >> 14, size = a1 >> 14, mode = a0 >> 10 & 3;
                    if (shape == 3 || mode > 1) continue;
                    const int w = widths[shape][size], h = heights[shape][size];
                    // A turned sprite can have a frame of twice its size.
                    const int frameW = doubled ? 2 * w : w, frameH = doubled ? 2 * h : h;
                    const int dy = (y - int(a0 & 255)) & 255;
                    if (dy >= frameH) continue;
                    std::array<int, 4> matrix{};
                    for (unsigned k = 0; turned && k < 4; ++k) matrix[k] = int16_t(half(table + 32 * (a1 >> 9 & 31) + 8 * k + 6));
                    const int left = int(a1 & 511) - (a1 & 256 ? 512 : 0);
                    const bool bytes = a0 & 0x2000, inRow = r.control >> 4 & 1;
                    const unsigned unit = bytes ? 2 : 1, first = inRow ? (a2 & 1023) << (r.control >> 20 & 3) : a2 & 1023;
                    for (int dx = 0; dx < frameW; ++dx) {
                        const int x = left + dx;
                        if (x < 0 || x >= width) continue;
                        int sx = dx, row = dy;
                        if (turned) {
                            const int fromX = dx - frameW / 2, fromY = dy - frameH / 2;
                            sx = ((matrix[0] * fromX + matrix[1] * fromY) >> 8) + w / 2, row = ((matrix[2] * fromX + matrix[3] * fromY) >> 8) + h / 2;
                            if (sx < 0 || sx >= w || row < 0 || row >= h) continue;
                        } else {
                            if (a1 & 0x1000) sx = w - 1 - dx;
                            if (a1 & 0x2000) row = h - 1 - dy;
                        }
                        const unsigned tile = first + (row >> 3) * (inRow ? w / 8 * unit : 32) + (sx >> 3) * unit;
                        const unsigned at = (32 * tile + (row & 7) * 4 * unit + (sx & 7) * unit / 2) & 0x1FFFF;
                        const unsigned index = bytes ? objects[at] : objects[at] >> (sx & 1) * 4 & 15;
                        if (!index || line[x].key != 0xFF) continue;
                        line[x] = {uint8_t((a2 >> 10 & 3) * 8), 4, uint16_t(color(256 + (bytes ? index : (a2 >> 12) * 16 + index))), mode == 1};
                    }
                }
                for (int x = 0; x < width; ++x) if (line[x].key != 0xFF) put(x, line[x]);
            }

            for (int x = 0; x < width; ++x) {
                const auto& a = top[x];
                const auto& b = below[x];
                std::array<int, 3> rgb;
                const auto part = [](unsigned c, int i) { return int(c >> 5 * i & 31); };
                const unsigned effect = r.blend >> 6 & 3;
                const bool second = r.blend >> (8 + b.layer) & 1;
                const bool mixes = second && (a.translucent || (effect == 1 && (r.blend >> a.layer & 1)));
                const int fade = r.brightness >> 14, light = std::min(r.brightness & 31, 16);
                for (int i = 0; i < 3; ++i) {
                    int c = part(a.color, i);
                    if (mixes) c = std::min(31, (c * std::min(r.blendAlpha & 31, 16) + part(b.color, i) * std::min(r.blendAlpha >> 8 & 31, 16)) / 16);
                    else if (effect > 1 && !(second && a.translucent) && (r.blend >> a.layer & 1))
                        c += (effect == 2 ? 31 - c : -c) * std::min(r.blendLight & 31, 16) / 16;
                    if (fade == 1) c += (31 - c) * light / 16;
                    if (fade == 2) c -= c * light / 16;
                    rgb[i] = c << 3 | c >> 2;
                }
                out[y * width + x] = 0xFF000000u | uint32_t(rgb[2]) << 16 | uint32_t(rgb[1]) << 8 | uint32_t(rgb[0]);
            }
        }
    }
};

} // namespace app
