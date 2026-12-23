#pragma once

#include <cassert>
#include <cstring>
#include <type_traits>
#include "../game/graphics/tile_list.hpp"

namespace tile_test {
using namespace spectrobes::sprites;
inline void testTiles() {
    TileLayer l{0, 2, 0x1000, 2048, 0, 0, 64, 64};
    TileHost host;
    host.layer = [&](uint32_t) -> const TileLayer& { return l; };
    const uint32_t script[] = {1, 0x0201C330, 16, 0x0201C348, 0x00010002, 0x80000001, 0x2000, 0x0201C3EC};
    host.read = [&](uint32_t a) { return script[(a - 4) / 4]; };
    host.callback = [](uint32_t a, TileRect& t) { assert(a == 1 && t.data == 3); };
    std::vector<TileRect> list(1);
    auto* t = addTiles(list, 0, 35, 33, 4, host, 3);
    assert(t && t->target == 0x2846 && !addTiles(list, 0, 0, 0, 4, host));
    settleTiles(list);
    runTiles(list, host);
    t->paletteTo = 0x9000;
    unsigned n = 0;
    drawTiles(list, host, [](uint32_t a, unsigned) { return uint16_t(a - 0x2000); },
              [&](uint32_t a, unsigned size, uint16_t v) {
                  assert(a == 0x2846 + n * 64 && size == 2 && v == 0x9000 + n * 2);
                  ++n;
              });
    assert(n == 2);
    runTiles(list, host);
    assert(t->flags == 2 && t->active);
    settleTiles(list);
    assert(!t->active);
}
} // namespace tile_test

#ifdef REFERENCE_TEST
extern "C" int tileRun(int op, uint8_t* records, int count, uint32_t* args, uint32_t* words,
                       uint8_t* layers, uint32_t* events) {
    using namespace spectrobes::sprites;
    static_assert(sizeof(TileRect) == 68 && std::is_trivially_copyable_v<TileRect>);
    static_assert(sizeof(TileLayer) == 28);
    TileLayer table[8];
    std::memcpy(table, layers, sizeof(table));
    std::vector<TileRect> list(static_cast<std::size_t>(count));
    if (count) std::memcpy(list.data(), records, count * 68);
    TileHost host;
    const auto base = args[0];
    host.layer = [&](uint32_t i) -> const TileLayer& { return table[i]; };
    host.read = [&](uint32_t a) { return words[(a - base) / 4]; };
    int n = 0;
    host.error = [&] { events[n++] = 0x02041C90; };
    host.callback = [&](uint32_t a, TileRect& t) {
        events[n++] = a;
        events[n++] = uint32_t(&t - list.data());
        events[n++] = t.script;
        events[n++] = t.target;
    };
    host.command = [&](uint32_t a, TileRect& t) {
        host.callback(a, t);
        return (a & 4) != 0;
    };
    if (op == 0) {
        int16_t x = -1, y = -1;
        uint16_t counter = 1;
        initializeTiles(list, x, y, counter);
        args[1] = uint16_t(x) | (uint32_t(uint16_t(y)) << 16);
        args[2] = counter;
    } else if (op == 1) runTiles(list, host);
    else if (op == 2) {
        drawTiles(list, host, [&](uint32_t a, unsigned size) {
            auto p = reinterpret_cast<const uint8_t*>(words) + (a - base);
            return uint16_t(p[0] | (size == 2 ? p[1] << 8 : 0));
        }, [&](uint32_t a, unsigned size, uint16_t v) {
            events[n++] = a;
            events[n++] = size;
            events[n++] = v;
        });
    } else if (op == 3) settleTiles(list);
    else {
        auto* t = addTiles(list, args[1], uint16_t(args[2]), uint16_t(args[3]), base, host,
                           op == 4 ? args[4] : 0);
        args[1] = t ? uint32_t(t - list.data()) : 0xFFFFFFFF;
    }
    if (count) std::memcpy(records, list.data(), count * 68);
    return n;
}
#endif
