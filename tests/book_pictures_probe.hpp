// The sprites and windows of the picture book (overlay 3).
#pragma once

#include <cassert>

#include "../game/book/book_pictures.hpp"
#include "screen_probe.hpp"

namespace book_pictures_test {
using namespace spectrobes;

inline void testBookPictures() {
    assert(book::spritePlacements(true).size() == 232 && book::windowPlacements().size() == 60);
    book::BookHost host;
    std::vector<unsigned> strips;
    host.title = [&](unsigned from, uint32_t, unsigned) { strips.push_back(from); };
    book::Screen r;
    sprites::Window w;
    r.selected = 9;
    book::runWindow(0x020A7C00, w, r, host);
    assert((strips == std::vector<unsigned>{33, 41, 49, 57}));
    // The hint waits for a second.
    sprites::Sprite hint;
    r.pen = book::Screen::openable;
    for (int i = 0; i < 59; ++i) book::runSprite(0x020A7018, hint, r, host);
    assert(!hint.wait);
    book::runSprite(0x020A7018, hint, r, host);
    assert(hint.wait == 1 && hint.words[0] == 2);
}
} // namespace book_pictures_test

#ifdef REFERENCE_TEST
extern "C" int bookPictureRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                              uint8_t* buffers, uint32_t* out) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    const screen_test::Codec c{bytes, false};
    book::BookHost host;
    host.screen = engine.host();
    host.pen = engine.read<uint16_t>(0x02089BD6);
    host.penX = engine.read<int16_t>(0x02089BFC), host.penY = engine.read<int16_t>(0x02089BFE);
    host.fill = [&](uint32_t value, uint32_t to, unsigned n) { engine.log(20, value, to, n); };
    host.move = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(21, from, to, n); };
    host.tint = [&](uint32_t cell, unsigned palette) { engine.log(26, cell, palette); };
    host.name = [&](uint16_t form, uint32_t at) { engine.log(27, form, at); };
    host.icon = [&](book::BookHost::Icons icons, uint16_t id, uint32_t at) { engine.log(28, icons, id, at); };
    host.title = [&](unsigned from, uint32_t layer, unsigned tile) { engine.log(29, from, layer, tile); };
    if (callback == 0x020AC798) {
        book::TextWindow t;
        c(0, t.text), c(4, t.mode), c(6, t.width), c(7, t.height), c(8, t.x), c(10, t.y);
        screen_test::with<sprites::Window>(item, [&](auto& w) { return book::openText(w, t, host), true; });
        return engine.count;
    }
    book::Screen r;
    c(0, r.placing), c(12, r.pen), c(13, r.page), c(14, r.wanted), c(664, r.names), c(672, r.speed), c(712, r.list);
    c(716, r.listStart), c(760, r.x), c(762, r.y), c(764, r.selected);
    for (unsigned i = 0; i < 32; ++i) {
        const unsigned at = 24 + 20 * i;
        c(at, r.rows[i].species), c(at + 8, r.rows[i].known), c(at + 12, r.rows[i].palettes), c(at + 16, r.rows[i].text);
    }
    const bool known =
        kind ? screen_test::with<sprites::Window>(item, [&](auto& w) { return book::runWindow(callback, w, r, host); })
             : screen_test::with<sprites::Sprite>(item, [&](auto& s) { return book::runSprite(callback, s, r, host); });
    return known ? engine.count : -1;
}

extern "C" int bookPlacementRun(int which, int* out) {
    using namespace spectrobes;
    return screen_test::copyPlacements(which == 2 ? book::windowPlacements() : book::spritePlacements(which == 1), out);
}
#endif
