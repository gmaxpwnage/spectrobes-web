#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include "../core/resources.hpp"

namespace spectrobes::font {

struct Bank {
    // A sheet holds 20 x 20 glyphs. The last page can have shorter metrics.
    const uint8_t *sheet = nullptr, *leading = nullptr, *advance = nullptr;
    unsigned count = 400;
};

struct Canvas {
    uint8_t* tiles;
    unsigned columns, rows, width, height;
};

struct Renderer {
    std::array<std::array<Bank, 4>, 4> fonts{};
    std::array<uint16_t, 4> spacing{};
    std::array<uint16_t, 20> numbers{};
    std::array<const uint16_t*, 21> names{};
    uint8_t ink = 2, previous = 2;

    // 02021BF8
    static uint16_t lines(const uint16_t* text) {
        uint16_t count = 1;
        while (*text != 0xffff) count += *text++ == 0xfffe;
        return count;
    }

    // 02021B98 starts a fresh substitution sequence after the last break.
    uint16_t lastLineWidth(const uint16_t* text, unsigned font) const {
        auto start = text;
        for (; *text != 0xffff; ++text)
            if (*text == 0xfffe) start = text + 1;
        return measure(start, font);
    }

    // 02021C3C
    uint16_t measure(const uint16_t* text, unsigned font) const {
        return width(text, font, 0);
    }

    // 02020E98
    // One character without its spacing
    void put(Canvas canvas, unsigned font, uint8_t color, unsigned code, unsigned x, unsigned y) {
        const auto saved = ink;
        ink = color, glyph(canvas, font, code, x, y), ink = saved;
    }
    void draw(Canvas canvas, const uint16_t* text, unsigned font, uint16_t x, uint16_t y) {
        render(canvas, text, font, x, y, 0);
    }

private:
    static constexpr unsigned widths[] = {12, 6, 6, 12}, heights[] = {12, 8, 8, 12};
    static constexpr unsigned maxDepth = 16; // guard against cyclic host substitutions

    static unsigned offset(unsigned columns, unsigned x, unsigned y) {
        return ((y / 8) * columns + x / 8) * 32 + (y % 8) * 4 + (x % 8) / 2;
    }

    // 02021A30, 02021840 and 02021484. Read directly from the source tiles
    // instead of copying a glyph to a global scratch buffer before blitting.
    void glyph(Canvas dst, unsigned font, unsigned code, unsigned x, unsigned y) const {
        const auto sheet = fonts[font][code / 400].sheet;
        if (!sheet || !dst.tiles) return;
        const auto w = widths[font], h = heights[font];
        const auto left = (code % 20) * w, top = (code % 400 / 20) * h;
        const uint8_t base = font == 2 ? 2 * ink - 2 : ink;
        for (unsigned j = 0; j < h && y+j < dst.height && y+j < dst.rows*8; ++j) {
            for (unsigned i = 0; i < w && x+i < dst.width && x+i < dst.columns*8; ++i) {
                auto pair = sheet[offset(20*w/8, left+i, top+j)];
                auto pixel = (pair >> (((left+i) & 1) * 4)) & 15;
                if (pixel < 2) continue;
                uint8_t color = base + pixel - 2;
                auto& out = dst.tiles[offset(dst.columns, x+i, y+j)];
                unsigned shift = ((x+i) & 1) * 4;
                // Only the previous pixel is masked. Ink can spill into the next nibble.
                out = uint8_t((out & ~(15 << shift)) | (color << shift));
            }
        }
    }

    static const uint16_t* decimal(uint16_t (&digits)[6], unsigned value) {
        unsigned i = 5;
        digits[i] = 0xffff;
        do {
            digits[--i] = uint16_t(16 + value % 10);
            value /= 10;
        } while (value);
        return digits + i;
    }

    uint16_t width(const uint16_t* text, unsigned font, unsigned depth) const {
        if (!text || font >= fonts.size() || depth >= maxDepth) return 0;
        uint16_t longest = 0, line = 0;
        unsigned name = 0, number = 0;
        for (; *text != 0xffff; ++text) {
            auto code = *text;
            if (code == 0xfffe) {
                longest = std::max(line, longest);
                line = 0;
            } else if (code == 0xfffd && name < names.size()) {
                line += width(names[name++], font, depth+1);
            } else if (code == 0xfffa && number < numbers.size()) {
                uint16_t digits[6];
                line += width(decimal(digits, numbers[number++]), font, depth+1);
            } else if (code < 1600) {
                auto& bank = fonts[font][code / 400];
                if (bank.leading && bank.advance && code % 400 < bank.count)
                    line += bank.leading[code % 400] + bank.advance[code % 400] + (font != 2);
            }
        }
        return std::max(line, longest);
    }

    void render(Canvas dst, const uint16_t* text, unsigned font, uint16_t start, uint16_t y, unsigned depth) {
        if (!text || font >= fonts.size() || depth >= maxDepth) return;
        const auto saved = ink;
        uint16_t x = start;
        unsigned name = 0, number = 0;
        auto insert = [&](const uint16_t* part) {
            render(dst, part, font, x, y, depth+1);
            x += width(part, font, depth+1);
        };
        for (; *text != 0xffff; ++text) {
            auto code = *text;
            if (code == 0xfffe) {
                x = start;
                y += spacing[font] + heights[font];
            } else if (code == 0xfffa && number < numbers.size()) {
                uint16_t digits[6];
                insert(decimal(digits, numbers[number++]));
            } else if ((code == 0xfffc || code == 0xfffd) && name < names.size()) {
                auto part = names[name++];
                if (code == 0xfffc && part) {
                    // This control consumes a name only during drawing.
                    constexpr uint16_t a[] = {65, 0, 0xffff}, an[] = {65, 78, 0, 0xffff};
                    constexpr std::array<uint16_t, 10> vowels{33, 41, 53, 37, 47, 65, 73, 85, 69, 79};
                    const auto current = ink;
                    ink = previous;
                    insert(std::find(vowels.begin(), vowels.end(), *part) == vowels.end() ? a : an);
                    ink = current;
                }
                insert(part);
            } else if (code == 0xfffb) {
                ink = previous;
            } else if ((code & 0xfff0) == 0xffd0) {
                previous = ink;
                ink = code & 15;
            } else if (code < 1600) {
                auto& bank = fonts[font][code / 400];
                if (!bank.leading || !bank.advance || code % 400 >= bank.count) continue;
                x += bank.leading[code % 400];
                glyph(dst, font, code, x, y);
                x += bank.advance[code % 400] + (font != 2);
            }
        }
        ink = saved;
    }
};

// Resource tables at 0206EEB4, 0206EEF4 and 0206EF34. As on the cartridge,
// only the first two pages are populated in the US version.
struct Resources {
    struct Page {
        std::vector<uint8_t> sheet;
        Bytes leading, advance;
    };
    std::array<std::array<Page, 2>, 4> pages{};

    // Keep the main pack alive while using the borrowed metric tables.
    static std::optional<Resources> load(Pack pack) {
        struct Entry { unsigned font, page, sheet, advance, leading; };
        constexpr Entry table[] = {
            {0, 0, 0x22, 0x7a5, 0x7b4}, {0, 1, 0x24, 0x7a7, 0x7b6},
            {1, 0, 0x13, 0x7b0, 0x7ba}, {1, 1, 0x14, 0x7b2, 0x7bc},
            {2, 0, 0x15, 0x7ac, 0x7bf}, {2, 1, 0x16, 0x7ae, 0x7c1},
            {3, 0, 0x28, 0x7ab, 0x7be}};
        Resources result;
        for (auto entry : table) {
            auto& page = result.pages[entry.font][entry.page];
            auto data = pack.entry(entry.sheet);
            const unsigned size = entry.font == 0 || entry.font == 3 ? 28800 : 9600;
            if (data.word(0) >> 8 != size) return {};
            auto sheet = unpackLz10(data);
            if (!sheet) return {};
            page.sheet = std::move(*sheet);
            page.advance = pack.entry(entry.advance);
            page.leading = pack.entry(entry.leading);
            if (!page.advance.size || page.advance.size > 400 || page.advance.size != page.leading.size)
                return {};
        }
        return result;
    }

    // A renderer borrows the decompressed sheets from this object.
    Renderer renderer() const & {
        Renderer r;
        for (unsigned font = 0; font < pages.size(); ++font) {
            for (unsigned i = 0; i < pages[font].size(); ++i) {
                auto& page = pages[font][i];
                r.fonts[font][i] = {page.sheet.data(), page.leading.data, page.advance.data,
                                    unsigned(page.advance.size)};
            }
        }
        return r;
    }
    Renderer renderer() const && = delete;
};

} // namespace spectrobes::font
