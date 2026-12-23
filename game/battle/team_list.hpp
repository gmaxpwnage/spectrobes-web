// The team list of Seq_TeamSelMB (overlay 7): the sprite callback at
// 020D40DC that lets the pen pick one of the team's places, show its
// Spectrobe and drag it onto another place to swap the two.
#pragma once

#include <array>
#include <cstdint>
#include <functional>

namespace spectrobes::team_list {

// 020E11A8: where each place sits (its centre less 16 is the corner of a
// box of width by height) and the mark the cursor takes over it. Places 0
// to 5 are the team; place 6 stands alone on the second page.
struct Place {
    int16_t x, y, width, height, mark;
};
constexpr std::array<Place, 7> places{{{24, 25, 32, 32, 0},
                                       {64, 25, 32, 32, 0},
                                       {104, 44, 32, 32, 1},
                                       {144, 44, 32, 32, 1},
                                       {184, 44, 32, 32, 1},
                                       {224, 44, 32, 32, 1},
                                       {72, 44, 32, 32, 2}}};

// A stored Spectrobe of 64 bytes; the halfwords at +0 and +2 choose its
// icon and the one at +28 is its number.
using Record = std::array<uint8_t, 64>;
inline uint16_t halfword(const Record& r, unsigned at) { return uint16_t(r[at] | r[at + 1] << 8); }

// The list's data (the sprite's +0x34, work+0x11BA4). Records are kept by
// their index in the host's pool instead of by address.
struct List {
    int16_t flags = 0;        // +0: 1 picked, 2 over another place, 0x100 and 0x600 stop the list
    int16_t page = 0;         // +2: 2 hands the sprite to 020D432C
    int16_t next = 0;         // +4, the page the switch shows
    int16_t field6 = 0;       // +6
    int16_t touchX = 0, touchY = 0; // +20, +22, where the pen picked
    int16_t picked = 0;       // +24
    int16_t pickedMark = 0;   // +26
    int16_t field28 = 0;      // +28
    int16_t overX = 0, overY = 0; // +32, +34, the place the pen is over
    int16_t over = 0;         // +36
    int16_t overMark = 0;     // +38
    int16_t field40 = 0;      // +40
    int16_t cursor = 0, cursorShown = 0; // +44, +46
    int16_t row = 0;          // +48, the row a page's arrow points at
    int32_t fade = 0;         // +0x34, the brightness of the page switch in 1/65536
    std::array<int8_t, 4> bonuses{}; // +0x38, four signed modifiers for the status chart
    std::array<unsigned, 7> entries{}; // +0x3C, a record for each place
    unsigned shown = 0;       // +0x58, the record on show
    std::array<unsigned, 256> stored{}; // +0x5C, the stored Spectrobes
    uint32_t icons = 0;       // +0x468
    uint32_t placing = 0;     // +0x46C, which place a page's builder is putting
};

// The fields of the list's sprite that it uses.
struct Sprite {
    uint32_t callback = 0;    // +4
    int32_t field10 = 0;      // +0x10
    int32_t x = 0, y = 0;     // +0x14, +0x18, in 1/65536 pixels
    int32_t field30 = 0;      // +0x30, the icon's sprite
    uint16_t shownNumber = 0; // +66
};

// The pen at 02089BD4: +2 bit 2 a tap, bit 3 a release; +40 and +42 the place.
struct Pen {
    uint16_t flags;
    int16_t x, y;
};

struct Host {
    std::function<void(unsigned)> sound;   // 0202752C(1, 0, sound)
    // 020D0848(icon sprite, record +0, record +2, list +0x468, 11): the icon of the Spectrobe on show.
    std::function<void(int32_t, uint16_t, uint16_t, uint32_t)> icon;
    std::function<void(unsigned)> highlight; // 020D4A80, the frame of the page buttons
    // 020D49D4(switch, page), 020D4A80, 020D4B6C and 020D46F4 (the sprites of a page), by page.
    std::function<void(int)> buildPage;
    std::function<void()> window;            // 0201C868(work+0x11B94, 8, 800, 020E8FFC, list)
};

// The sprite that switches pages: +4 its callback, +0x48 a frame counter
// and +0x49 the page.
struct Switch {
    uint32_t callback = 0;
    uint8_t counter = 0;
    uint8_t page = 0;
};

// 020D0B6C. A page starts with nothing picked and the cursor on its first
// place (place 6 on the second page).
inline void reset(List& list) {
    list.flags = 0;
    list.field6 = 0;
    list.cursor = list.cursorShown = list.next ? 6 : 0;
    list.touchX = list.touchY = list.picked = 0;
    list.pickedMark = 4;
    list.field28 = list.overX = list.overY = list.over = 0;
    list.overMark = 4;
    list.field40 = 0;
}

// 020D4498 (page 0) and 020D440C (page 1): the page button lights (frame
// 2 or 3) while a place is picked or flag 8 is set, and goes back (0 or 1)
// after. Page 2 starts the switch (020D4524).
inline void button(List& list, Switch& sprite, int which, const Host& host) {
    const int16_t flags = list.flags;
    if (flags & 0x100) return;
    if (list.page == 2) {
        sprite.callback = 0x020D4524;
        return;
    }
    if (flags & 9) {
        list.flags = int16_t(flags | 128);
        if (list.flags & 64) return;
        host.highlight(2 + which);
        list.flags = int16_t(list.flags | 64);
    } else {
        list.flags = int16_t(flags & ~64);
        if (!(list.flags & 128)) return;
        host.highlight(unsigned(which));
        list.flags = int16_t(list.flags & ~128);
    }
}

// 020D4524. The screen darkens over 20 frames (02089C10+0x80 from the
// list's +0x34); then the other page is built and 020D45EC brightens it.
inline void fadeOut(List& list, Switch& sprite, uint16_t& brightness, const Host& host) {
    if (++sprite.counter < 20) {
        list.fade = int32_t(uint32_t(list.fade) + 0xCCCCC);
        brightness = uint16_t(uint32_t(list.fade) >> 16);
        return;
    }
    sprite.counter = 0;
    sprite.page = uint8_t(1 - sprite.page);
    list.fade = 0x01000000;
    brightness = 256;
    sprite.callback = 0x020D45EC;
    list.next = sprite.page;
    reset(list);
    host.buildPage(list.next);
}

// 020D45EC. Back to full brightness over 20 frames; then the sprite becomes
// the page's button and the list shows the new page, opening a window
// while flag 0x200 or 0x400 is set.
inline void fadeIn(List& list, Switch& sprite, uint16_t& brightness, const Host& host) {
    if (++sprite.counter < 20) {
        list.fade = int32_t(uint32_t(list.fade) - 0xCCCCC);
        brightness = uint16_t(uint32_t(list.fade) >> 16);
        return;
    }
    sprite.counter = 0;
    list.fade = 0;
    brightness = 0;
    sprite.callback = sprite.page ? 0x020D440C : 0x020D4498;
    list.page = list.next;
    if (list.flags & 0x600) host.window();
}

// 020D46BC. The switch starts dark on page 0.
inline void startSwitch(List& list, Switch& sprite) {
    sprite.counter = 0;
    sprite.page = 0;
    list.fade = 0x01000000;
}

// 020D0BC8: inside a box, edges included.
inline bool within(int x, int y, int left, int top, int width, int height) {
    return x >= left && x <= left + width && y >= top && y <= top + height;
}

// 020D3950: the place under the pen; the first page holds places 0 to 5,
// the others place 6 alone. -1 for none.
inline int placeAt(int x, int y, int page) {
    auto hit = [&](const Place& p) {
        return within(x, y, int16_t(p.x - 16), int16_t(p.y - 16), p.width, p.height);
    };
    if (page == 0) {
        for (int i = 0; i < 6; ++i)
            if (hit(places[i])) return i;
        return -1;
    }
    return hit(places[6]) ? 6 : -1;
}

// 020D40DC, one frame of the list.
template <class Records>  // the seven places and whatever else can be on show
inline void frame(List& list, Sprite& sprite, const Pen& pen, Records& pool, const Host& host) {
    if (list.flags & 0x600) return;
    if (list.flags & 0x100) return;
    if (list.page == 2) {
        sprite.callback = 0x020D432C;
        sprite.field10 = 0;
        return;
    }
    if (list.flags & 1) {
        if (pen.flags & 8) {
            // Let go: over another place, the two records swap (020D3A30, 020D3A54).
            list.pickedMark = 4;
            sprite.field10 = 0;
            if (list.flags & 2) {
                host.sound(2);
                if (list.page < 2) std::swap(pool[list.entries[list.picked]], pool[list.entries[list.over]]);
            }
            list.flags = int16_t(list.flags & ~1);
            list.flags = int16_t(list.flags & ~2);
        } else {
            sprite.x = int32_t(uint32_t(uint16_t(pen.x)) << 16);
            sprite.y = int32_t(uint32_t(uint16_t(pen.y)) << 16);
            const int at = placeAt(pen.x, pen.y, list.page);
            if (at != -1 && at != list.picked) {
                list.overX = places[at].x;
                list.overY = places[at].y;
                list.over = int16_t(at);
                list.overMark = places[at].mark;
                list.cursorShown = int16_t(at);
                list.flags = int16_t(list.flags | 2);
            } else {
                list.overMark = 4;
                list.flags = int16_t(list.flags & ~2);
            }
        }
    }
    if (pen.flags & 4) {
        const int at = placeAt(pen.x, pen.y, list.page);
        if (at != -1) {
            host.sound(1);
            list.cursor = int16_t(at);
            list.cursorShown = list.cursor;
            list.shown = list.entries[at];
            list.touchX = pen.x;
            list.touchY = pen.y;
            list.picked = int16_t(at);
            list.pickedMark = places[at].mark;
            // 020D43F0: the sprite goes to the pen and takes the icon's frame.
            sprite.x = int32_t(uint32_t(uint16_t(pen.x)) << 16);
            sprite.y = int32_t(uint32_t(uint16_t(pen.y)) << 16);
            sprite.field10 = sprite.field30;
            list.flags = int16_t(list.flags | 1);
        }
    }
    const Record& shown = pool[list.shown];
    const uint16_t number = halfword(shown, 28);
    if (sprite.shownNumber != number) host.icon(sprite.field30, halfword(shown, 0), halfword(shown, 2), list.icons);
    sprite.shownNumber = number;
}

} // namespace spectrobes::team_list
