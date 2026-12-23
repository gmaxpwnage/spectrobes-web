#pragma once

#include <cassert>
#include "../game/graphics/font.hpp"

namespace font_test {
using spectrobes::font::Renderer;

inline void testFont() {
    assert(!spectrobes::font::Resources::load({}));
    Renderer r;
    uint8_t sheet[4800]{}, leading[400]{}, advances[400]{}, dst[32]{};
    r.fonts[1][0] = {sheet, leading, advances};
    sheet[0] = 0x32;
    sheet[1] = 0x10;
    dst[1] = 0xab;
    advances[0] = 4;
    const uint16_t text[] = {0xffd5, 0, 0xfffe, 0, 0, 0xffff};
    assert(r.lines(text) == 2 && r.measure(text, 1) == 10);
    const uint16_t trailingBreak[] = {0, 0xfffe, 0xffff};
    assert(r.lastLineWidth(trailingBreak, 1) == 0);
    r.draw({dst, 1, 1, 8, 8}, text, 1, 0, 0);
    assert(dst[0] == 0x65 && dst[1] == 0xab && r.ink == 2 && r.previous == 2);
    const uint16_t cyclic[] = {0xfffd, 0xffff};
    r.names[0] = cyclic;
    assert(r.measure(cyclic, 1) == 0);
}

#ifdef REFERENCE_TEST
extern "C" unsigned renderFontPages(const uint8_t* index, const uint8_t* pack, unsigned size, uint8_t* dst) {
    auto resources = spectrobes::font::Resources::load({{index, 0x7c3*4}, {pack, size}});
    if (!resources) return 0;
    auto renderer = resources->renderer();
    unsigned count = 0;
    for (unsigned f = 0; f < 4; ++f) {
        for (unsigned page = 0; page < 2; ++page) {
            auto n = renderer.fonts[f][page].count;
            for (unsigned i = 0; i < n; ++i) {
                uint16_t text[] = {uint16_t(page*400+i), 0xffff};
                renderer.draw({dst, 3, 2, 24, 16}, text, f, 0, 0);
                dst += 192;
                auto width = renderer.measure(text, f);
                *dst++ = uint8_t(width);
                *dst++ = uint8_t(width >> 8);
                ++count;
            }
        }
    }
    return count;
}

extern "C" void drawFont(uint16_t* args, const uint8_t* banks, const uint16_t* text,
                         const uint16_t* names, uint8_t* dst) {
    Renderer r;
    auto font = args[0];
    for (unsigned i = 0; i < 4; ++i) {
        const auto p = banks + 29600*i;
        r.fonts[font][i] = {p, p+28800, p+29200};
        r.numbers[i] = args[10+i];
        r.names[i] = names+8*i;
    }
    r.ink = uint8_t(args[7]);
    r.previous = uint8_t(args[8]);
    r.spacing[font] = args[9];
    args[14] = r.measure(text, font);
    args[15] = r.lines(text);
    args[16] = r.lastLineWidth(text, font);
    r.draw({dst, args[1], args[2], args[5], args[6]}, text, font, args[3], args[4]);
    args[7] = r.ink;
    args[8] = r.previous;
}
#endif
} // namespace font_test
