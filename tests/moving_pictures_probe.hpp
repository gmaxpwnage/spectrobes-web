// The sprites and windows of the screen that moves Spectrobes (overlay 2).
#pragma once

#include <cassert>

#include "../game/incubator/moving_pictures.hpp"
#include "screen_probe.hpp"

namespace moving_pictures_test {
using namespace spectrobes;

inline void testMovingPictures() {
    using namespace incubator;
    assert(movingSprites().size() == 72 && movingWindows().size() == 35);
    assert(pictures::movingBar(2418) == 166 && pictures::stepped(2400, 1, 2418) == 2418);
    // The icons go around: with one row scrolled away the first five show the fifth row.
    MovingScreen r;
    r.scroll = 48;
    assert(r.icon(0) == 16 && r.icon(15) == 11);
    // The mark of a friend that is not in view stays away, and is looked up once.
    MovingHost host;
    sprites::Sprite mark;
    mark.words[0] = 1;
    r.pen = MovingScreen::dragging;
    r.shown[10].friendNumber = 7, r.numbers[12] = 7;
    r.scroll = 0;
    runMovingSprite(0x020B2388, mark, r, host);
    assert(mark.wait == 1 && mark.x >> 16 == 128 && mark.y >> 16 == 216 && !mark.words[0]);
}
} // namespace moving_pictures_test

#ifdef REFERENCE_TEST
extern "C" int movingPictureRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                                uint8_t* buffers, uint32_t* out) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    incubator::MovingScreen r;
    const auto fields = [&](bool save) {
        const screen_test::Codec c{bytes, save};
        c(0, r.placing), c(4, r.step), c(6, r.pen), c(44, r.chosenPlace), c(46, r.toPlace), c(48, r.scroll);
        c(3161, r.message), c(3162, r.answer), c(2304, r.table);
        unsigned at = 8;
        for (auto* spot : {&r.chosen, &r.from, &r.to}) {
            c(at, spot->x), c(at + 2, spot->y), c(at + 4, spot->shown), c(at + 6, spot->entry), c(at + 8, spot->frame);
            at += 12;
        }
    };
    fields(false);
    const auto pointer = [&](unsigned at) {
        uint32_t value;
        std::memcpy(&value, bytes + at, 4);
        return value;
    };
    for (unsigned i = 0; i < r.shown.size(); ++i) {
        const uint32_t at = pointer(2176 + 4 * i);
        auto& s = r.shown[i];
        s = {engine.read<uint16_t>(at), engine.read<uint16_t>(at + 2), engine.read<uint8_t>(at + 16), engine.read<uint8_t>(at + 17),
             engine.read<uint8_t>(at + 18), engine.read<uint16_t>(at + 28), engine.read<uint16_t>(at + 30), at + 32};
    }
    for (unsigned i = 0; i < r.numbers.size(); ++i) r.numbers[i] = engine.read<uint16_t>(pointer(1120 + 4 * i) + 28);
    incubator::MovingHost host;
    host.screen = engine.host();
    host.erase = [&](uint32_t at, unsigned n) { engine.log(20, at, n); };
    host.move = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(21, from, to, n); };
    host.show = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(22, from, to, n); };
    host.clear = [&](uint32_t at, unsigned n) { engine.log(23, at, n); };
    host.icon = [&](uint16_t species, uint32_t layer, unsigned tile) { engine.log(24, species, layer, tile); };
    host.refill = [&](int scroll) { engine.log(25, scroll); };
    host.row = [](uint16_t species) { return species % 64u; };
    host.width = [](unsigned message) { return int(message * 7 % 61); };
    host.input = {engine.read<uint16_t>(0x02089BD6), engine.read<int16_t>(0x02089BFC), engine.read<int16_t>(0x02089BFE),
                  engine.read<uint16_t>(0x02084602), (engine.read<uint16_t>(0x02089B7E) & 0xFFF) != 0};
    const bool known =
        kind ? screen_test::with<sprites::Window>(item, [&](auto& w) { return incubator::runMovingWindow(callback, w, r, host); })
             : screen_test::with<sprites::Sprite>(item, [&](auto& s) { return incubator::runMovingSprite(callback, s, r, host); });
    fields(true);
    return known ? engine.count : -1;
}

extern "C" int movingPlacementRun(int which, int* out) {
    using namespace spectrobes::incubator;
    return screen_test::copyPlacements(which ? movingWindows() : movingSprites(), out);
}
#endif
