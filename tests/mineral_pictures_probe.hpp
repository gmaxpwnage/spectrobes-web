// The sprites and windows of the mineral tray (overlay 2).
#pragma once

#include <cassert>

#include "../game/incubator/mineral_pictures.hpp"
#include "screen_probe.hpp"

namespace mineral_pictures_test {
using namespace spectrobes;

inline void testMineralPictures() {
    using namespace incubator;
    // An arrow first completes a tile that is partly in view.
    assert(pictures::stepped(60, 1, 350) == 96 && pictures::stepped(60, -1, 350) == 48 && pictures::stepped(48, -1, 350) == 0);
    assert(pictures::mineralBar(350) == 164);
}
} // namespace mineral_pictures_test

#ifdef REFERENCE_TEST
extern "C" int mineralPictureRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                                 uint8_t* buffers, uint32_t* out, uint8_t* display) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    incubator::MineralScreen r;
    const auto fields = [&](bool save) {
        const screen_test::Codec c{bytes, save};
        c(0, r.placing), c(4, r.pen), c(12, r.x), c(14, r.y), c(18, r.chosen), c(52, r.scroll), c(54, r.drawn);
        c(60, r.changed), c(80, r.mode), c(82, r.place), c(84, r.flags), c(86, r.timer), c(88, r.buffer), c(92, r.table);
        c(96, r.count), c(100, r.tray), c(120, r.message);
    };
    fields(false);
    uint32_t cells, icons;
    std::memcpy(&cells, bytes + 72, 4), std::memcpy(&icons, bytes + 76, 4);
    for (unsigned i = 0; i < r.cells.size(); ++i) r.cells[i] = {engine.read<uint16_t>(cells + 4 * i), engine.read<uint16_t>(cells + 4 * i + 2)};
    for (unsigned i = 0; i < r.icons.size(); ++i) r.icons[i] = engine.read<uint16_t>(icons + 4 * i);
    incubator::MineralHost host;
    host.screen = engine.host();
    host.erase = [&](uint32_t at, unsigned n) { engine.log(20, at, n); };
    host.show = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(22, from, to, n); };
    host.icon = [&](uint16_t mineral, uint32_t layer, unsigned tile) { engine.log(24, mineral, layer, tile); };
    host.kind = [](uint16_t mineral) { return mineral % 5u; };
    host.insert = [&](uint32_t text) { engine.log(12, (text - 0x02270000) / 256, (text - 0x02270000) % 256); };
    host.fadeOut = [&] { engine.log(23); };
    host.display = [&](uint16_t value) { std::memcpy(display, &value, 2); };
    host.input = {engine.read<uint16_t>(0x02089BD6), engine.read<int16_t>(0x02089BFC), engine.read<int16_t>(0x02089BFE),
                  engine.read<uint16_t>(0x02084602), engine.read<uint16_t>(0x02089B7E) != 0};
    const bool known =
        kind ? screen_test::with<sprites::Window>(item, [&](auto& w) { return incubator::runMineralWindow(callback, w, r, host); })
             : screen_test::with<sprites::Sprite>(item, [&](auto& s) { return incubator::runMineralSprite(callback, s, r, host); });
    fields(true);
    return known ? engine.count : -1;
}

extern "C" int mineralPlacementRun(int which, int* out) {
    using namespace spectrobes::incubator;
    return which ? screen_test::copyPlacements(mineralWindows, out) : screen_test::copyPlacements(mineralSprites, out);
}
#endif
