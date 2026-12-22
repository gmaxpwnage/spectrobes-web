#pragma once

#include "sprite_list.hpp"
#include "tile_list.hpp"
#include "transfer_list.hpp"

namespace spectrobes::sprites {

struct DisplayLists {
    std::vector<Sprite> sprites;
    std::vector<Window> windows;
    std::vector<Transfer> transfers;
    std::vector<TileRect> tiles;
    int16_t scrollX = 0, scrollY = 0;
};

struct DisplayHost {
    Host sprites;
    TileHost tiles;
    TransferHost transfers;
    std::function<uint16_t(uint32_t, unsigned)> read;
    std::function<void(uint32_t, unsigned, uint16_t)> write;
};

enum class TileOrder { afterTransfers, beforeWindows };

// Overlay 7 at 020989FC, 0209EF4C and 020A41F0 processes tiles last.
// 020CE1BC, 020CE318 and overlay 8 process tiles just after sprites.
// Neither path performs the separate DMA window copy in this block.
inline void displayFrame(DisplayLists& lists, TileOrder order, uint32_t& upper, uint32_t& lower,
                         const DisplayHost& host) {
    const bool early = order == TileOrder::beforeWindows;
    runList(lists.sprites, host.sprites);
    if (early) runTiles(lists.tiles, host.tiles);
    runWindows(lists.windows, host.sprites);
    runTransfers(lists.transfers, host.transfers);
    if (!early) runTiles(lists.tiles, host.tiles);

    auto half = [&](uint32_t a) { return host.read(a, 2); };
    auto write = [&](uint32_t a, uint16_t v) { host.write(a, 2, v); };
    drawList(lists.sprites, lists.scrollX, lists.scrollY, upper, lower, half, write);
    if (early) drawTiles(lists.tiles, host.tiles, host.read, host.write);
    drawTransfers(lists.transfers, half, write);
    if (!early) drawTiles(lists.tiles, host.tiles, host.read, host.write);

    settle(lists.sprites);
    if (early) settleTiles(lists.tiles);
    settleWindows(lists.windows);
    settleTransfers(lists.transfers);
    if (!early) settleTiles(lists.tiles);
}

} // namespace spectrobes::sprites
