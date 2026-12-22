// The box of the field dialogue (overlay 1).
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/map/dialogue_box.hpp"

namespace dialogue_box_test {
using namespace spectrobes;

inline void testDialogueBox() {
    using map::BoxFrame;
    const auto inner = [](unsigned i) { return uint8_t(i); };
    BoxFrame frame;
    frame.open(14, 4, BoxFrame::wave, inner);
    // Both waves are half of the frame apart.
    assert(frame.half() == 16 && frame.gap == 11 && frame.cells[0][0] == 5 && frame.cells[1][0] == 0);
    for (int i = 0; i < 3; ++i) frame.update(inner);
    assert(frame.tick == 0);
    frame.update(inner);
    assert(frame.tick == 1);
    // The tail of a box without speakers stays away.
    map::DialogueBox box;
    box.width = 18, box.kind = 3;
    map::DialogueBox::Map tiles{};
    box.draw(frame, tiles, [](uint8_t color) { return color; });
    assert(tiles[4 * 32 + 3] == 0 && (tiles[0] & 0xFFF) == 99 && (tiles[17] & 0xFFF) == 105);
    std::vector<int> sent;
    map::sendRows(30, 10, [&](int to, int from, int rows) { sent.insert(sent.end(), {to, from, rows}); });
    assert((sent == std::vector<int>{30, 0, 2, 0, 2, 8}));
}
} // namespace dialogue_box_test

#ifdef REFERENCE_TEST
// `mode`: 0 opens a frame, 1 updates it, 2 draws the box, 3 the name plate. `bytes` is the dialogue.
extern "C" void dialogueBoxRun(int mode, const int* in, uint8_t* bytes, const uint8_t* inner, const uint8_t* palette) {
    using namespace spectrobes;
    constexpr unsigned at = 0xBF8;
    map::BoxFrame f;
    uint8_t* b = bytes + at;
    const auto innerAt = [&](unsigned i) { return inner[i]; };
    if (mode == 3) {
        std::array<uint16_t, 4 * 32> tiles;
        std::memcpy(tiles.data(), bytes + 1636, sizeof tiles);
        map::drawNamePlate(tiles, in[0], in[1]);
        std::memcpy(bytes + 1636, tiles.data(), sizeof tiles);
        return;
    }
    if (mode) {
        f.tick = b[0], f.columns = b[1], f.rows = b[2], f.outline = b[3], f.period = b[4], f.left = b[5], f.gap = b[6], f.phase = b[8];
        for (unsigned y = 0; y < 8; ++y)
            for (unsigned x = 0; x < 24; ++x) f.cells[y][x] = b[10 + 48 * y + 2 * x];
        std::memcpy(f.palettes.data(), b + 393, 3), f.style = b[396];
    }
    if (mode == 2) {
        map::DialogueBox box;
        box.size = in[0], box.side = in[1], box.kind = in[2], box.centered = in[3], box.width = in[4], box.x = in[5], box.y = in[6];
        map::DialogueBox::Map tiles{};
        constexpr unsigned bytesOfMap = 11 * 64;
        std::memcpy(tiles.data(), bytes + 868, bytesOfMap);
        box.draw(f, tiles, [&](uint8_t color) { return palette[color]; });
        std::memcpy(bytes + 868, tiles.data(), bytesOfMap);
        return;
    }
    if (mode) f.update(innerAt);
    else {
        f.gap = b[6];
        const auto gap = f.gap;
        f.open(in[0], in[1], map::BoxFrame::Style(in[2]), innerAt);
        if (in[2]) f.gap = gap;  // only the wave sets it
        std::memset(b + 9, 0, 384), b[7] = 0, b[397] = 0;  // the style is a halfword
    }
    b[0] = f.tick, b[1] = f.columns, b[2] = f.rows, b[3] = f.outline, b[4] = f.period, b[5] = f.left, b[6] = f.gap, b[8] = f.phase;
    for (unsigned y = 0; y < 8; ++y)
        for (unsigned x = 0; x < 24; ++x) b[10 + 48 * y + 2 * x] = f.cells[y][x];
    std::memcpy(b + 393, f.palettes.data(), 3), b[396] = f.style;
}
#endif
