#pragma once

#include <cstdint>

// The tiles that the field's texts are written into, one character at a time (resident code, 020206B0 to 0202044C).
// The characters themselves are drawn by font.hpp.
namespace spectrobes {

struct TextWindow {
    unsigned font = 0;
    unsigned columns = 32;    // 0206EE40
    uint8_t* tiles = nullptr; // Four bits for each pixel
    uint8_t ink = 2;          // 0208A798

    // 0202044C. Codes FFD0 to FFDF choose the ink. The other codes from FF00 are left to the caller.
    // `glyph(font, ink, code, x, y)` draws a character.
    template <class Glyph>
    void put(uint16_t code, int x, int y, Glyph&& glyph) {
        if ((code & 0xFF00) != 0xFF00) glyph(font, ink, code, x, y);
        else if ((code & 0xF0) == 0xD0) ink = code & 15;
    }

    // 020202B8 clears a rectangle; `right` and `bottom` are left out. It takes the side of a pixel in its byte from the
    // distance to `left`, so `left` has to be even. The game clears lines 50 to 65 this way.
    void clear(int left, int top, int right, int bottom) {
        for (int y = top; y < bottom; ++y)
            for (int x = left; x < right; ++x) {
                auto& pair = tiles[(y / 8 * columns + x / 8) * 32 + (y & 7) * 4 + (x & 7) / 2];
                pair &= (x - left) & 1 ? 0x0F : 0xF0;
            }
    }
};

} // namespace spectrobes
