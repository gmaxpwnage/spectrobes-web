// Flat animated pictures in the 3D scene.
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/map/billboards.hpp"

namespace billboards_test {
using namespace spectrobes::billboards;
inline void testBillboards() {
    // A frame, a shift with a second frame, the end, then a picture of one part
    const std::vector<uint16_t> data{1, 0, 2, 0, 7, 10, 20, 0, 1, 0, 1, 0, 0, 0, 0, 0, 3, 0x00F8, 0x51F8, 0x2400, 0xFFFF};
    auto half = [&](uint32_t at) { return data[at / 2]; };
    auto picture = [](unsigned) { return 32u; };
    Billboard b;
    b.texture = 3, b.pixels = 0x100;
    assert(Billboard{}.polygon == 0x1FC0 && polygonAttributes(Billboard{}) == 0x1F00C0);
    Sequence once{0, 0, 0};
    auto all = draw(b, once, half, picture, 0);
    assert(all.size() == 1 && all[0].corners[0].x == -512 && all[0].corners[0].y == 512 && all[0].corners[2].x == 512);
    assert(all[0].corners[0].s == 256 && all[0].corners[2].s == 0 && all[0].z == -32 && all[0].palette == 4);
    assert(!b.advance(once, half) && !b.advance(once, half) && b.advance(once, half) && b.step == 2);
    assert(draw(b, once, half, picture, 2)[0].corners[0].x == 128);
    assert(b.advance(once, half) && b.step == 0 && b.stopped && !b.advance(once, half));
}
} // namespace billboards_test

#ifdef REFERENCE_TEST
// A new record of the game, with its lists behind it
extern "C" int billboardCreate(const uint8_t* ram, uint32_t at, uint32_t set, uint32_t streamed, uint32_t pixels, uint32_t colors, int play, uint8_t* out) {
    using namespace billboards_test;
    auto half = [&](uint32_t from) { uint16_t v; std::memcpy(&v, ram + (from - 0x02000000), 2); return v; };
    uint32_t files[2];
    std::memcpy(&files[0], ram + (set + 0x18 - 0x02000000), 4), std::memcpy(&files[1], ram + (set + 0x20 - 0x02000000), 4);
    const auto pictures = pictureAddresses(files[0], half);
    const auto sequences = readSequences(files[1], half);
    Billboard b;
    b.pixels = pixels, b.colors = colors;
    if (play >= 0) b.play(play);
    auto put = [&](int to, const auto& value) { std::memcpy(out + to, &value, sizeof value); };
    const int listAt = 0x74 + 4 * int(pictures.size()), size = listAt + 8 * int(sequences.size());
    put(0, uint16_t(b.visible)), put(2, b.angles), put(8, b.position), put(0x14, b.scale), put(0x44, b.diffuse), put(0x46, b.ambient);
    put(0x48, b.polygon), put(0x4C, b.texture), put(0x50, b.pixels), put(0x54, b.colors), put(0x58, uint16_t(pictures.size()));
    put(0x5A, uint16_t(sequences.size())), put(0x5C, b.sequence), put(0x5E, b.time), put(0x60, b.step), put(0x62, uint16_t(b.stopped));
    put(0x64, streamed), put(0x68, at + 0x74), put(0x6C, at + listAt), put(0x70, set);
    for (size_t i = 0; i < pictures.size(); ++i) put(0x74 + 4 * int(i), pictures[i]);
    for (size_t i = 0; i < sequences.size(); ++i) put(listAt + 8 * int(i), sequences[i]);
    return size;
}
// Works on the 116 bytes of the game's record. `out` gets pairs of register and value; returns their number.
extern "C" int billboardDraw(uint8_t* record, const uint8_t* ram, uint32_t* out, uint32_t* transfers, int* sent) {
    using namespace billboards_test;
    auto word = [&](uint32_t at) { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; };
    auto half = [&](uint32_t at) { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; };
    auto get = [&](auto& to, int at) { std::memcpy(&to, record + at, sizeof to); };
    Billboard b;
    uint16_t visible, stopped;
    uint32_t streamed, pictures, sequences, file;
    get(visible, 0), get(b.angles, 2), get(b.position, 8), get(b.scale, 0x14), get(b.diffuse, 0x44), get(b.ambient, 0x46), get(b.polygon, 0x48);
    get(b.texture, 0x4C), get(b.pixels, 0x50), get(b.colors, 0x54), get(b.sequence, 0x5C), get(b.time, 0x5E), get(b.step, 0x60), get(stopped, 0x62);
    get(streamed, 0x64), get(pictures, 0x68), get(sequences, 0x6C), get(file, 0x70);
    b.visible = visible, b.stopped = stopped, b.streamed = streamed == 1;
    *sent = 0;
    if (!b.visible) return 0;
    const uint32_t entry = sequences + 8 * b.sequence;
    const Sequence s{half(entry), half(entry + 2), word(entry + 4)};
    auto picture = [&](unsigned number) { return word(pictures + 4 * number); };
    const unsigned before = b.step;
    if (b.advance(s, half) && b.streamed)
        uploadPicture(b, picture(half(s.steps + 8 * b.step + 2)), half, [&](unsigned tile, uint32_t to, unsigned bytes) {
            transfers[3 * *sent] = to, transfers[3 * *sent + 1] = word(file + 12) + 32 * tile, transfers[3 * (*sent)++ + 2] = bytes;
        });
    stopped = b.stopped;
    std::memcpy(record + 0x5E, &b.time, 2), std::memcpy(record + 0x60, &b.step, 2), std::memcpy(record + 0x62, &stopped, 2);
    int n = 0;
    auto put = [&](uint32_t reg, uint32_t value) { out[n++] = reg, out[n++] = value; };
    put(0x4A4, polygonAttributes(b)), put(0x444, 0);
    for (auto v : b.position) put(0x470, v);
    for (int i = 0; i < 3; ++i) put(i, b.angles[i] >> 4);
    for (auto v : b.scale) put(0x46C, v);
    for (const auto& r : draw(b, s, half, picture, before)) {
        put(0x4AC, r.palette), put(0x4A8, r.texture), put(0x500, 1), put(0x4C0, b.diffuse | b.ambient << 16 | 0x8000);
        for (const auto& c : r.corners)
            put(0x488, uint16_t(c.s) | uint32_t(uint16_t(c.t)) << 16), put(0x48C, uint16_t(c.x) | uint32_t(uint16_t(c.y)) << 16), put(0x48C, uint16_t(r.z));
        put(0x504, 0);
    }
    put(0x448, 1);
    return n;
}
#endif
