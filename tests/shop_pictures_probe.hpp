// The sprites and windows of the four shops (overlay 3).
#pragma once

#include <cassert>

#include "../game/shop/shop_pictures.hpp"
#include "screen_probe.hpp"

namespace shop_pictures_test {
using namespace spectrobes;

inline void testShopPictures() {
    shops::ShopHost host;
    shops::Screen r;
    std::vector<std::array<uint32_t, 3>> moves;
    host.screen.word = [](uint32_t) { return 0u; };
    host.blank = [](uint32_t, unsigned) {};
    host.move = [&](uint32_t from, uint32_t to, unsigned bytes) { moves.push_back({from / 32, to / 32, bytes}); };
    sprites::Window w;
    w.row = 1;
    shops::pictures::money(w, 1200, host);
    // The last digit is always there; then four digits of two tiles from the fourth place on.
    assert(moves.size() == 10 && moves[2][0] == 81 && moves[2][1] == 4 && moves[3][0] == 113 && moves[3][1] == 36);
    moves.clear();
    shops::pictures::mineralTrait(-7, 156, host);
    assert(moves.size() == 3 && moves[1][0] == 23 && moves[1][1] == 158 && moves[2][0] == 27);

    // The coins slide for each step of the box.
    sprites::Sprite coin;
    coin.x = 100 << 16, coin.y = 100 << 16;
    shops::runSprite(0x02096BA4, coin, r, host);
    r.boxNumber = 2;
    for (int i = 0; i < 10; ++i) shops::runSprite(0x02096A6C, coin, r, host);
    assert(coin.x >> 16 == 124 && coin.y >> 16 == 76 && !coin.words[3]);
}
} // namespace shop_pictures_test

#ifdef REFERENCE_TEST
extern "C" int shopPictureRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                              uint8_t* buffers, uint32_t* out) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    const screen_test::Codec c{bytes, false};
    shops::Screen r;
    c(0, r.placing), c(4, r.step), c(6, r.message), c(8, r.locked), c(10, r.chosen), c(12, r.pen), c(16, r.boxNumber);
    c(18, r.page), c(20, r.yes), c(8780, r.x), c(8782, r.y), c(8804, r.drop), c(8816, r.scroll), c(8820, r.scrollStart);
    const auto tile = [](const uint8_t* at) {
        shops::Tile t;
        const screen_test::Codec f{const_cast<uint8_t*>(at), false};
        f(0, t.id), f(2, t.count), f(4, t.price), f(8, t.traits), f(16, t.index), f(17, t.mark), f(19, t.palette);
        f(20, t.name), f(24, t.title), f(28, t.description);
        return t;
    };
    const unsigned page = 44 + 2184 * r.page;
    for (unsigned i = 0; i < 68; ++i) r.tiles[i] = tile(bytes + page + 8 + 32 * i);
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t at;
        c(page + 4 * i, at);
        r.shown[i] = tile(ram + (at - screen_test::ramBase));
    }
    shops::ShopHost host;
    host.screen = engine.host();
    host.pen = engine.read<uint16_t>(0x02089BD6);
    host.blank = [&](uint32_t to, unsigned n) { engine.log(20, to, n); };
    host.move = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(21, from, to, n); };
    host.show = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(22, from, to, n); };
    host.erase = [&](uint32_t at, unsigned n) { engine.log(23, at, n); };
    host.width = [](uint32_t text, unsigned font) { return int(text / 8 % 97 + font); };
    host.messageWidth = [](unsigned message) { return int((0x02280000 + 8 * message) / 8 % 97); };
    host.icon = [&](shops::ShopHost::Icons icons, uint16_t id, uint32_t layer, unsigned at) { engine.log(24, icons, id, layer, at); };
    host.palette = [&](unsigned layer, unsigned at, unsigned palette) { engine.log(25, layer, at, palette); };
    const bool known =
        kind ? screen_test::with<sprites::Window>(item, [&](auto& w) { return shops::runWindow(callback, w, r, host); })
             : screen_test::with<sprites::Sprite>(item, [&](auto& s) { return shops::runSprite(callback, s, r, host); });
    return known ? engine.count : -1;
}

extern "C" int shopPlacementRun(int which, int* out) {
    using namespace spectrobes::shops;
    using screen_test::copyPlacements;
    switch (which) {
    case 0: return copyPlacements(itemSprites, out);
    case 1: return copyPlacements(itemWindows, out);
    case 2: return copyPlacements(toolSprites, out);
    case 3: return copyPlacements(toolWindows, out);
    case 4: return copyPlacements(equipmentSprites, out);
    case 5: return copyPlacements(equipmentWindows, out);
    case 6: return copyPlacements(mineralSprites, out);
    default: return copyPlacements(mineralWindows, out);
    }
}
#endif
