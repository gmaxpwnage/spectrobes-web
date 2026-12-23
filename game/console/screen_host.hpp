// What the pictures of a screen need from the engine: buffers on its heap,
// the text library, transfers to video memory and the tables of the overlay.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>

#include "../graphics/sprite_list.hpp"

namespace spectrobes::screens {

using sprites::Sprite;
using sprites::Window;

constexpr int32_t offScreen = 300 << 16;

// One record that a routine adds when a screen starts: a sprite (0201CFF4 on work+0x11B7C, on the
// upper screen 0x07000000 or the lower one 0x07000400), tiles (0201BF34 on +0x11B88) or a window
// (0201C868 on +0x11B94) on a layer. The template names its setup, its frame callback and its
// picture; `placing` is the index the screen's data holds for the setup. It can also name a value
// that the record follows, by its offset in the data. `data` is where the record's own data starts.
struct Placement {
    enum Kind : uint8_t { sprite, tiles, window } kind;
    uint32_t layer;
    int16_t x, y;
    uint32_t record;
    uint32_t placing = 0;
    uint32_t data = 0;
};
constexpr uint32_t upper = 0x07000000, lower = 0x07000400;

struct ScreenHost {
    // 02007020 or 02007114 on the heap at 020844F4 with the tag set by 02006E08,
    // then cleared. The record frees it when it is removed.
    std::function<uint32_t(unsigned bytes, uint32_t tag)> buffer;
    std::function<void(uint32_t buffer, const uint16_t* values, unsigned count)> write;
    std::function<void(uint32_t buffer, uint32_t from, unsigned bytes)> copy;  // 02042538

    // The text library.
    std::function<void(unsigned font)> font;                  // 020215E4
    std::function<void(unsigned ink, unsigned paper)> ink;    // 020215D0
    struct Text {
        unsigned mode = 0, columns = 0, rows = 1;
        int x = 0, y = 0;
    };
    std::function<void(uint32_t buffer, uint32_t text, const Text&)> text;        // 02020E98
    std::function<void(uint32_t buffer, unsigned message, const Text&)> message;  // 02020E08
    // The text that a message puts in for its placeholder (0208A7B8): a text at `field` of an
    // item's row (02023674), or digits as the font's 16 to 25.
    std::function<void(uint16_t item, unsigned field)> insertItem;
    std::function<void(const uint16_t* digits, unsigned count)> insertNumber;

    std::function<void()> wait;                                                   // 02040290
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> upload;       // 020420C4, at once
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> queue;        // 02006424, at the next blank
    std::function<void(unsigned bank, unsigned sound)> sound;                     // 0202752C and 020275C8

    // The overlay's data and the files it has loaded.
    std::function<uint16_t(uint32_t address)> half;
    std::function<uint32_t(uint32_t address)> word;

    void store(uint32_t buffer, const uint16_t* values, unsigned count) const { write(buffer, values, count); }
    template <std::size_t N>
    void store(uint32_t buffer, const std::array<uint16_t, N>& values) const { write(buffer, values.data(), N); }
    uint32_t entry(uint32_t table, unsigned index) const { return word(table + 4 * index); }
};

// Tiles from the overlay's data, shown by a window's record.
inline void showTiles(Window& w, uint32_t from, unsigned count, const ScreenHost& host) {
    for (unsigned i = 0; i < count; ++i) {
        const uint16_t tile = host.half(from + 2 * i);
        host.write(w.field2C + 2 * i, &tile, 1);
    }
    w.cell = w.field2C;
}
template <std::size_t N>
void showTiles(Window& w, const std::array<uint16_t, N>& tiles, const ScreenHost& host) {
    host.store(w.field2C, tiles);
    w.cell = w.field2C;
}

// `Count` decimal digits with 10 for the leading zeros except in the last place (020A3464,
// 020A96D0, 020A9828, 020A9944, 020A9A34 and their copies). Larger numbers show as nines.
template <std::size_t Count>
std::array<uint16_t, Count> digits(uint32_t value) {
    uint32_t limit = 1;
    for (std::size_t i = 0; i < Count; ++i) limit *= 10;
    if (value >= limit) value = limit - 1;
    std::array<uint16_t, Count> out{};
    for (std::size_t i = Count; i-- > 0; value /= 10) out[i] = uint16_t(value % 10);
    for (std::size_t i = 0; i + 1 < Count && !out[i]; ++i) out[i] = 10;
    return out;
}

// A sprite's picture put together from parts: attributes 0 and 1 and the tile.
struct Part {
    uint16_t y = 0, x = 0, tile = 0;
};
template <std::size_t N>
struct Parts {
    std::array<uint16_t, 1 + 3 * N> data{};
    void add(Part part) {
        const unsigned at = 1 + 3 * data[0]++;
        data[at] = part.y, data[at + 1] = part.x, data[at + 2] = part.tile;
    }
    void draw(const Sprite& s, const ScreenHost& host) const { host.write(s.buffer, data.data(), 1u + 3u * data[0]); }
    void show(Sprite& s, const ScreenHost& host) const {
        draw(s, host);
        s.cell = s.buffer;
    }
};

} // namespace spectrobes::screens
