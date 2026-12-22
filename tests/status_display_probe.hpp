// The status display of a battle (overlay 4).
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/battle/status_display.hpp"

namespace status_display_test {
using spectrobes::battle::StatusDisplay;

struct Host {
    std::vector<int> events;
    std::vector<uint8_t> own = std::vector<uint8_t>(1024);
    std::array<uint16_t, 1024> screen{};
    uint8_t* memory = own.data();
    uint16_t* tiles = screen.data();
    uint32_t base = 0, next = 0;
    std::function<uint32_t(unsigned)> bar = [](unsigned index) { return index; };
    void add(std::initializer_list<int> e) { events.insert(events.end(), e); }
    uint32_t buffer(unsigned bytes, uint32_t tag) {
        add({1, int(bytes), int(tag)});
        std::memset(memory + (next - base), 0, bytes);
        return next;
    }
    void put(uint32_t buffer, unsigned index, uint16_t tile) { std::memcpy(memory + (buffer - base) + 2 * index, &tile, 2); }
    uint32_t barTiles(unsigned index) { return bar(index); }
    void ink(int color) { add({4, color}); }
    void nothing(uint32_t, int columns) { add({20, columns}); }
    void message(uint32_t, int number, int columns) { add({21, number, columns}); }
    void nameOf(uint32_t, int columns, int kind) { add({22, kind, columns}); }
    void station(uint32_t, int columns, int which) { add({23, which, columns}); }
    void copy(uint32_t, uint32_t target, int bytes) { add({24, int(target), bytes}); }
    void species(int number, uint32_t layer, int row) { add({25, number, int(layer), row}); }
    void enemy(int number, uint32_t layer, int row) { add({26, number, int(layer), row}); }
    unsigned element(int number) { return unsigned(number) & 7; }
    void enemyColors(int number, unsigned palette) { add({27, number, int(palette)}); }
    void clear(uint32_t layer, int row) { add({28, int(layer), row}); }
    uint16_t* map() { return tiles; }
};

inline void testStatusDisplay() {
    using D = StatusDisplay;
    D display;
    Host host;
    D::Tiles t;
    D::Fighter fighter{D::Fighter::spectrobe, 122, 200, 105};
    const auto tile = [&](unsigned i) { return uint16_t(host.memory[2 * i] | host.memory[2 * i + 1] << 8); };
    display.run(0x02099ACC, t, &fighter, host);
    assert(tile(0) == D::smallDigits[1] && tile(1) == D::smallDigits[0] && tile(2) == D::smallDigits[5]);
    fighter.health = 5;
    display.run(0x02099A90, t, &fighter, host);
    assert(tile(0) == 0 && tile(1) == D::smallDigits[5] && tile(2) == D::smallDigits[5]);  // Half of 100 less
    for (int i = 0; i < 9; ++i) display.run(0x02099A90, t, &fighter, host);
    assert(tile(0) == 0 && tile(1) == 0 && tile(2) == D::smallDigits[5]);
    display.mode = D::course, display.layer = 24, display.clock = {5, 42, 13};
    display.run(0x0209A4F0, t, nullptr, host);
    assert(tile(0) == D::countDigits + 2 && tile(1) == D::countDigits + 5);
    display.run(0x0209933C, t, nullptr, host);
    assert(t.update == 0x02099328 && tile(3) == D::clockTop[4] && tile(9) == D::clockTop[3] + D::below);
    fighter.health = 0;
    display.run(0x0209A490, t, &fighter, host), display.run(0x0209A42C, t, &fighter, host);
    assert(t.script == D::fallenScript && t.work[12] == 1);
}
} // namespace status_display_test

#ifdef REFERENCE_TEST
extern "C" {
int statusLayout(int* out) {
    using D = spectrobes::battle::StatusDisplay;
    int* p = out;
    const auto add = [&](const D::Placement& w) {
        for (int v : {int(w.what), int(w.layer), int(w.x), int(w.y), int(w.place)}) *p++ = v;
    };
    for (const auto& w : D::layout) add(w);
    for (const auto& w : D::lastCorners) add(w);
    return int(p - out);
}
// `next`: where the original's next buffer goes; `limit`: whether the time is unlimited
int statusDisplay(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, uint32_t map, uint32_t next, int limit, int* events) {
    using D = spectrobes::battle::StatusDisplay;
    const auto read = [&](uint32_t from, auto& value) { std::memcpy(&value, ram + (from - 0x02000000), sizeof value); };
    D d;
    read(save + 0x10AA, d.mode), read(save + 0x10B2, d.encounter), read(save + 0x10D1, d.clock), read(save + 0x1B71, d.layer);
    read(save + 0x164A, d.station), read(save + 0x167B, d.wins), read(save + 0x167D, d.round);
    d.unlimited = limit;
    for (unsigned i = 0; i < 2; ++i) {
        uint16_t which = 0;
        read(save + 0x10A8 + 36 + 2 * i, which);
        const uint32_t side = save + 0x990 + 888 * which;
        read(side + 0x314, d.sides[i].elements);
        for (unsigned j = 0; j < 4; ++j) read(side + 112 * (3 + j) + 44, d.sides[i].reserve[j].kind), read(side + 112 * (3 + j) + 48, d.sides[i].reserve[j].health);
    }
    uint32_t data = 0;
    read(at + 0x30, data);
    D::Fighter who;
    if (data) read(data + 0x58, who.kind), read(data + 0x5A, who.number), read(data + 0x5E, who.most), read(data + 0x64, who.health);
    status_display_test::Host host;
    host.memory = ram, host.base = 0x02000000, host.next = next;
    host.tiles = reinterpret_cast<uint16_t*>(ram + (map - 0x02000000));
    host.bar = [&](unsigned index) {
        uint32_t tiles = 0;
        read(D::bars + 4 * index, tiles);
        return tiles;
    };
    D::Tiles tiles;
    D::Name name;
    static_assert(sizeof tiles == 0x44 && sizeof name == 0x44);
    read(at, tiles), read(at, name);
    if (d.run(address, tiles, data ? &who : nullptr, host)) std::memcpy(ram + (at - 0x02000000), &tiles, sizeof tiles);
    else if (d.run(address, name, data ? &who : nullptr, host)) std::memcpy(ram + (at - 0x02000000), &name, sizeof name);
    else return -1;
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
}
#endif
