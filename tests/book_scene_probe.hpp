// The picture book as the app runs it, from the cartridge to the video memory, and the app's display.
#pragma once

#include <cassert>
#include <memory>

#include "../game/console/display.hpp"
#ifdef REFERENCE_TEST
#include "../app/main.cpp"
#else
#include "../game/engine.hpp"
#endif

namespace book_scene_test {
inline void testBookScene() {
    app::Memory m;
    // A store of ten bytes at an odd halfword reaches the words around it.
    m.fillWords(0xFFFFFFFF, 0x06000002, 10);
    assert(m.half(0x06000000) == 0xFFFF && m.half(0x0600000A) == 0xFFFF && !m.half(0x0600000C));
    m.reset();

    // One tile of color 1 on layer 0, a sprite of color 2 over its left half, and what is behind both.
    const auto pixels = std::make_unique<app::Display::Pixels>();
    spectrobes::ScreenRegisters r;
    r.control = 0x1100, r.layers = {0x1001, 0, 0, 0};
    m.writeHalf(0x05000000, 0x7C00), m.writeHalf(0x05000002, 0x001F), m.writeHalf(0x05000204, 0x03E0);
    m.fillWords(0x11111111, 0x06000020, 32), m.writeHalf(0x06008000, 1);
    m.fillWords(0x00002222, 0x06400000, 32);
    for (unsigned i = 0; i < 128; ++i) m.writeHalf(0x07000000 + 8 * i, 0x200);
    m.writeHalf(0x07000000, 0);
    const auto at = [&](int x) { return (*pixels)[x]; };
    app::Display::draw(m, false, r, *pixels);
    assert(at(0) == 0xFF00FF00 && at(4) == 0xFF0000FF && at(8) == 0xFFFF0000);
    m.writeHalf(0x07000004, 0x800);  // behind the layer
    app::Display::draw(m, false, r, *pixels);
    assert(at(0) == 0xFF0000FF);
    r.blend = 0x2041, r.blendAlpha = 0x0808;  // half of the layer and half of the color behind it
    app::Display::draw(m, false, r, *pixels);
    assert(at(4) == 0xFF7B007B);
    r.brightness = 0x401F;
    app::Display::draw(m, false, r, *pixels);
    assert(at(0) == 0xFFFFFFFF && at(200) == 0xFFFFFFFF);
}
} // namespace book_scene_test
