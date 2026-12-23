// What the pictures of the list screens (ASUE, overlay 7: items, Spectrobes, equipment and trades) share: sprites that change their
// look, the arrows of the scroll bar, the list on two layers, and texts that are drawn into tiles.
#pragma once

#include <algorithm>
#include <cstdint>

#include "list_screen.hpp"
#include "../console/screen_host.hpp"

namespace spectrobes::list_screen {

using sprites::Sprite;

// A template names its script at +8.
template <class Word> void restart(Sprite& s, Word&& word) { s.script = word(s.active + 8), s.wait = 1; }
template <class Word> void show(Sprite& s, uint32_t look, Word&& word) {
    if (s.active == look) return;
    s.active = look;
    restart(s, word);
}
inline void hide(Sprite& s) { s.flags |= 1; }
inline void move(Sprite& s, int x, int y) { s.x = int32_t(uint32_t(x) << 16), s.y = int32_t(uint32_t(y) << 16); }

// Digit `place` of a number without leading zeros. `looks` has a template for each digit.
template <class Word> void showDigit(Sprite& s, int value, int place, uint32_t looks, Word&& word) {
    for (int i = 0; i < place; ++i) value /= 10;
    if (value % 10 || value / 10 || !place) show(s, word(looks + 4 * uint32_t(value % 10)), word);
    else hide(s);
}

// 02097130 and 02097248, 0209DAAC and 0209DBB8. An arrow moves the list by a row and stays lit for a while.
struct Arrow {
    uint32_t normal, lit;
    bool up;
    uint8_t frames = 20;
};
template <class Word, class Event> void updateArrow(Sprite& s, const Arrow& arrow, bool touched, int& scroll, int limit, Word&& word, Event&& event) {
    if (touched) {
        if (!arrow.up) scroll = std::min(scroll + 48, limit - 1);
        else scroll = scroll % 48 ? scroll / 48 * 48 : std::max(scroll - 48, 0);
        if (s.active != arrow.lit) show(s, arrow.lit, word), s.bytes27[0] = arrow.frames;
        event.scrolled();
        event.sound(1);
    }
    if (s.active == arrow.lit && !--s.bytes27[0]) show(s, arrow.normal, word);
}

// 020973A0, 0209DD08 and 020A376C. The scroll bar follows the pen. `follows` is off while other parts are held.
struct Bar {
    int x, top, size;
    uint32_t normal, lit;
};
template <class Word, class Event>
void updateBar(Sprite& s, const Bar& bar, bool held, int penY, bool follows, int& at, int& scroll, int limit, Word&& word, Event&& event) {
    s.x = bar.x << 16;
    if (held) {
        const int y = std::clamp(penY - 12, bar.top, bar.top + bar.size - 1);
        s.y = y << 16;
        at = y - bar.top;
        scroll = limit * at / bar.size;
        event.scrolled();
    } else if (follows) {
        s.y = (scroll * bar.size / limit + bar.top) << 16;
    }
    show(s, held ? bar.lit : bar.normal, word);
}

// 02096CB4, 0209D900 and 020A3150. The tab in front stands 16 pixels lower than the others.
constexpr int32_t tabPlace(bool front) { return front ? 0 : -16 * 65536; }
inline void slideTab(Sprite& s, bool front, int delay) {
    s.field20 = uint32_t(tabPlace(front));
    s.y += (tabPlace(front) - s.y) / delay;
}

// 0209A37C, 020A0590 and 020A536C. The list: a paper that repeats after 24 lines and frames that repeat after six, on the
// layers 20 and 21, which are rings of 32 lines. The selected entry has a frame of its own, 6 by 6 tiles.
struct Patterns {
    uint32_t papers, frames, selected;
};
template <class Word, class Half, class Put>
void drawList(const Patterns& from, int scroll, int selected, Word&& word, Half&& half, Put&& put) {
    for (int i = 0; i < 25; ++i) {
        const int line = scroll / 8 + i;
        const uint32_t paper = word(from.papers + 4 * uint32_t(line % 24)), frame = word(from.frames + 4 * uint32_t(line % 6));
        for (int column = 0; column < 32; ++column) {
            put(20, line % 32, column, half(paper + 2 * uint32_t(column)));
            put(21, line % 32, column, half(frame + 2 * uint32_t(column)));
        }
    }
    if (selected < 0) return;
    for (int i = 0; i < 36; ++i) put(21, (selected / 5 * 6 + i / 6) % 32, selected % 5 * 6 + i % 6, half(from.selected + 2 * uint32_t(i)));
}
// The 20 entries that can be in view keep the same tiles of layer 10 while the list scrolls.
struct Icon {
    int entry, tile, line, column;
};
constexpr Icon icon(int scroll, int i) {
    const int entry = scroll / 48 * 5 + i;
    return {entry, 160 + entry % 20 * 16, entry / 5 * 6 % 32, i % 5 * 6};
}

// Texts are drawn into a buffer of `lines` by `columns` tiles, which is copied line by line (32 tiles apart).
struct Panel {
    uint8_t layer;
    uint16_t tile;
    uint8_t lines, columns, paper, mode, x, y;
    constexpr int size() const { return 32 * lines * columns; }
};
constexpr int centered(int middle, int width) { return middle - width / 2; }

} // namespace spectrobes::list_screen
