#pragma once

#include <cassert>
#include <cstring>
#include <type_traits>
#include "../game/graphics/display_lists.hpp"

namespace display_test {
using namespace spectrobes::sprites;

inline void testDisplay() {
    DisplayLists lists;
    lists.transfers.resize(1);
    lists.tiles.resize(1);
    auto& transfer = lists.transfers[0];
    auto& tile = lists.tiles[0];
    transfer.source = 10;
    tile.source = 20;
    transfer.target = tile.target = 30;
    transfer.count = tile.width = tile.height = 1;
    DisplayHost host;
    const TileLayer layer{};
    host.tiles.layer = [&](uint32_t) -> const TileLayer& { return layer; };
    host.read = [](uint32_t a, unsigned) { return uint16_t(a); };
    uint16_t last = 0;
    host.write = [&](uint32_t a, unsigned size, uint16_t value) {
        assert(a == 30 && size == 2);
        last = value;
    };
    uint32_t upper = 0, lower = 0;
    for (auto order : {TileOrder::afterTransfers, TileOrder::beforeWindows}) {
        tile.active = transfer.active = 1;
        tile.wait = transfer.wait = 2;
        tile.flags = transfer.flags = 2;
        displayFrame(lists, order, upper, lower, host);
        assert(last == (order == TileOrder::afterTransfers ? 20 : 10));
        assert(!tile.active && !transfer.active);
    }
}
} // namespace display_test

#ifdef REFERENCE_TEST
extern "C" int displayRun(int op, uint8_t* records, uint32_t* args, uint8_t* source, uint32_t* events) {
    using namespace spectrobes::sprites;
    DisplayLists lists;
    auto copy = [&](auto& list, int offset, bool load) {
        using T = typename std::decay_t<decltype(list)>::value_type;
        static_assert(std::is_trivially_copyable_v<T>);
        if (load) {
            list.resize(1);
            std::memcpy(list.data(), records + offset, sizeof(T));
        } else std::memcpy(records + offset, list.data(), sizeof(T));
    };
    static_assert(sizeof(Sprite) == 76 && sizeof(Window) == 68 && sizeof(Transfer) == 64 && sizeof(TileRect) == 68);
    auto sync = [&](bool load) {
        copy(lists.sprites, 0, load);
        copy(lists.windows, 76, load);
        copy(lists.transfers, 144, load);
        copy(lists.tiles, 208, load);
    };
    sync(true);
    lists.scrollX = int16_t(args[0]);
    lists.scrollY = int16_t(args[1]);
    uint16_t counter = uint16_t(args[2]);
    int n = 0;
    if (op == 0) initializeSprites(lists.sprites, lists.scrollX, lists.scrollY, counter);
    else if (op == 1) initializeWindows(lists.windows, counter);
    else {
        DisplayHost host;
        const TileLayer layer{0, 2, 0, 0, 0, 0, 32, 32};
        host.tiles.layer = [&](uint32_t) -> const TileLayer& { return layer; };
        auto callback = [&](uint32_t a, auto&) { events[n++] = a; };
        host.sprites.callback = callback;
        host.sprites.windowCallback = callback;
        host.transfers.update = callback;
        host.tiles.callback = callback;
        host.read = [&](uint32_t a, unsigned) {
            const auto p = source + (a - args[5]);
            return uint16_t(p[0] | (p[1] << 8));
        };
        host.write = [&](uint32_t a, unsigned, uint16_t v) {
            events[n++] = a;
            events[n++] = v;
        };
        displayFrame(lists, op == 2 ? TileOrder::afterTransfers : TileOrder::beforeWindows,
                     args[3], args[4], host);
    }
    args[0] = uint16_t(lists.scrollX);
    args[1] = uint16_t(lists.scrollY);
    args[2] = counter;
    sync(false);
    return n;
}
#endif
