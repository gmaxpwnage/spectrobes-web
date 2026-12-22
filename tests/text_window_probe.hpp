// The window that the field's texts are written into.
#pragma once

#include <cassert>
#include <vector>

#include "../game/map/text_window.hpp"

namespace text_window_test {
inline void testTextWindow() {
    std::vector<uint8_t> tiles(32 * 32 * 9, 0x77);
    spectrobes::TextWindow window{0, 32, tiles.data()};
    int drawn = 0;
    auto glyph = [&](unsigned, uint8_t ink, uint16_t code, int, int) { drawn = ink * 1000 + code; };
    window.put(0xFFD5, 0, 0, glyph);
    window.put(0xFFFE, 0, 0, glyph);
    assert(!drawn);
    window.put(12, 0, 0, glyph);
    assert(drawn == 5012);
    window.clear(2, 50, 5, 51);
    assert(tiles[6 * 32 * 32 + 8 + 1] == 0 && tiles[6 * 32 * 32 + 8 + 2] == 0x70 && tiles[6 * 32 * 32 + 8] == 0x77);
}
} // namespace text_window_test

#ifdef REFERENCE_TEST
extern "C" void textWindowClear(uint8_t* tiles, unsigned columns, int left, int top, int right, int bottom) {
    spectrobes::TextWindow{0, columns, tiles}.clear(left, top, right, bottom);
}
extern "C" int textWindowPut(int font, int* ink, int code, int x, int y, int* out) {
    spectrobes::TextWindow window{unsigned(font), 32, nullptr, uint8_t(*ink)};
    int drawn = 0;
    window.put(uint16_t(code), x, y, [&](unsigned f, uint8_t i, uint16_t c, int px, int py) { out[0] = f, out[1] = i, out[2] = c, out[3] = px, out[4] = py, drawn = 1; });
    *ink = window.ink;
    return drawn;
}
#endif
