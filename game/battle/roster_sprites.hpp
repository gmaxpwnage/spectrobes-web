// The sprites, number tiles and text windows of Seq_TeamSel (overlay 8): the
// placements of 02096C14 (the upper screen's status display), 02097264 (the
// roster on the lower screen) and 020971B8 (the two tabs), and the callbacks
// of the templates they place. TeamSelection holds the rules of the screen;
// this is how its state reaches the sprites. The status display is a sister
// of the one of Seq_TeamSelMB (page_sprites.hpp and status_windows.hpp).
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "../graphics/sprite_list.hpp"
#include "status_windows.hpp"

namespace spectrobes::team_list {

// The callbacks' data (work+0x11BA4). Records are kept by their index in the
// host's pool instead of by address.
struct Roster {
    static constexpr int16_t noPlace = 300;
    static constexpr unsigned chosen = 7, onShow = 8, firstCell = 9, columns = 5, rows = 4, cells = columns * rows;

    int16_t flags = 0;         // +0: 1 dragging, 2 over a target, 4 scrolling, 8 a message, 16 a question
    int16_t page = 0;          // +2, 2 while the page turns
    int16_t next = 0;          // +4, the page the switch shows: 0 grown, 1 children
    int16_t wait = 0;          // +6
    int16_t scroll = 0, scrolled = 0, step = 0;    // +8, +10, +12: now, in the last frame and between the two
    int16_t frameX = 0, frameY = 0;                // +14, +16, the frame around the chosen Spectrobe
    int16_t cell = 0, entry = 0;                   // +18, +20, the chosen cell and list entry
    int16_t touchX = 0, touchY = 0;                // +26, +28, where the pen picked
    int16_t fromCell = 0, fromEntry = 0, fromMark = 0;           // +30, +32, +34
    int16_t overX = 0, overY = 0;                                // +38, +40, the target under the pen
    int16_t overCell = 0, overEntry = 0, overMark = 0;           // +42, +44, +46
    int16_t place = 0, fromPlace = 0;              // +50, +52, a place of the team or `noPlace`
    int16_t choice = 0;        // +54, the answer under the cursor
    int16_t rowY = 0;          // +56, the line between the rows
    int32_t fade = 0;          // +0x3C, the brightness of the page switch in 1/65536
    std::array<int8_t, 4> bonuses{};                             // +0x40
    std::array<unsigned, firstCell + cells> entries{};           // +0x44: the team, the chosen one, the one on show, the cells
    std::array<unsigned, 256> stored{};                          // +0x8D8
    uint32_t species = 0;      // +0xCE8, the species table
    std::array<uint32_t, firstCell + cells> icons{};             // +0xCF0, the tiles of each cell's icon
    uint32_t placing = 0;      // +0xD64
};

struct RosterHost {
    PageHost page;             // Sounds, icon pictures, the species table and drawing.
    StatusHost status;         // The windows.
    std::function<bool(int16_t x, int16_t y)> hover;   // 0209B6DC, aims at a cell of the list and scrolls at its edges
    std::function<void(int16_t x, int16_t y)> select;  // 0209BB00 and 0209BA40
    std::function<void()> drop;                        // 0209BFDC
    std::function<void()> scrollUp, scrollDown;        // 0209E6C4 and 0209E4E8
    std::function<void()> refresh;                     // 0209BA40 for the current scroll and page
    std::function<void()> scrollMap;                   // 0209BDDC and 0209BCCC, the list's background
    std::function<void(int16_t page)> buildPage;       // 0209DBD0, 0209DC7C and 0209DD68
    std::function<void(unsigned)> highlight;           // 0209DC7C, the tiles of the page buttons
    std::function<void()> resetPage;                   // 0209B550 and 0209B608
    std::function<void(uint32_t sprite)> window;       // 0201C868(work+0x11B94, 8, 0, 480, sprite)
    std::function<void()> finish;                      // 02010A88, ends the task
    std::function<void(uint16_t)> brightness;          // 02089C10+0x80
    std::function<void(uint32_t buffer, const std::array<uint16_t, 10>&)> level;  // 0209FA20
};

struct RosterInput {
    Pen pen{};
    uint16_t pressed = 0, held = 0;
    bool faded = true;         // No fade is running on either screen (the low 5 bits of +108 and +220).
    bool tutorial = false;     // save+0x10F7
    bool childInParty = false; // 0201725C
};

namespace roster {
using sprites::Sprite;
constexpr uint32_t emptyScript = 0x0206EDF4;

// 020AFB68: the places of the team and the mark each one takes.
constexpr std::array<Place, 7> places{{{4, 9, 32, 32, 0},
                                       {44, 9, 32, 32, 0},
                                       {84, 28, 32, 32, 1},
                                       {124, 28, 32, 32, 1},
                                       {164, 28, 32, 32, 1},
                                       {204, 28, 32, 32, 1},
                                       {52, 24, 32, 32, 2}}};
constexpr int16_t listMark = 3, noMark = 5;

// 020B2008, 020B201C and 020B2030: the marks of the picked place, of the
// place a drag began at and of the target, by the kind of place.
constexpr std::array<uint32_t, 5> pickedMarks{0x020AE988, 0x020AE9C0, 0x020AE9DC, 0x020AE3B8, 0x020AEB48};
constexpr std::array<uint32_t, 5> fromMarks{0x020AEBF0, 0x020AEC18, 0x020AEC40, 0x020AE3F8, 0x020AEB48};
constexpr std::array<uint32_t, 5> targetMarks{0x020AF810, 0x020AF850, 0x020AF890, 0x020AE834, 0x020AF0E0};
constexpr std::array<uint32_t, 6> iconPalettes{0x020AE8C4, 0x020AE8E0, 0x020AE8FC, 0x020AE918, 0x020AE934, 0x020AE950};
constexpr std::array<uint32_t, 2> statusPalettes{0x020AEAA0, 0x020AEABC};  // 020AE3D0
// 020B20B8 and 020B2044: the pictures of the elements and of the categories.
// Elements above 9 read on into the table of the level's digits.
constexpr std::array<uint32_t, 16> elements{0x020AE5C4, 0x020AE5F4, 0x020AE784, 0x020AE604, 0x020AE614, 0x020AE624,
                                            0x020AE7A4, 0x020AE6C4, 0x020AE7B4, 0x020AE5D4, 0x020AE410, 0x020AE3E0,
                                            0x020AE3D8, 0x020AE400, 0x020AE4B0, 0x020AE418};
constexpr std::array<uint32_t, 8> categories{0x020AE3A0, 0x020AE508, 0x020AE548, 0x020AE560,
                                             0x020AE460, 0x020AE4A8, 0x020AE4E8, 0x020AE3B0};
// 020B2108: the four pictures of the shine on a customized Spectrobe, with a
// row for hidden, one under the frame and one elsewhere. 020B1D34: how long each stays.
constexpr std::array<std::array<uint32_t, 4>, 3> shines{{{},
                                                         {0x020AE438, 0x020AE430, 0x020AE438, 0x020AE478},
                                                         {0x020AE500, 0x020AE558, 0x020AE500, 0x020AE528}}};
constexpr std::array<uint16_t, 4> shineFrames{10, 10, 10, 120};
constexpr std::array<uint32_t, 2> pairLooks{0x020AFC14, 0x020AFC6C};        // 020B1CE4
constexpr std::array<uint32_t, 2> pageButton{0x0209ED58, 0x0209ECA4};       // 020B1CCC
constexpr std::array<uint32_t, 2> pageButtonLooks{0x020AF070, 0x020AF0A8};  // 020B1CC4
constexpr std::array<uint32_t, 2> tabButton{0x0209F074, 0x0209EF10};        // 020B1D3C
constexpr std::array<uint32_t, 2> tabButtonLooks{0x020AFB1C, 0x020AFAD0};   // 020B1CDC
constexpr std::array<uint32_t, 2> pageSwitch{0x0209D964, 0x0209D8D8};       // 020B1D04
constexpr std::array<uint32_t, 2> childIcon{0x0209DF34, 0x0209DED4};        // 020B1CF4
constexpr std::array<uint32_t, 2> teamIcon{0x0209E140, 0x0209E124};         // 020B1CFC
constexpr std::array<uint32_t, 2> downArrow{0x020AE3C8, 0x020AE490};        // 020B1D0C, pressed and released
constexpr std::array<uint32_t, 2> upArrow{0x020AE3C0, 0x020AE408};          // 020B1D14
constexpr std::array<uint32_t, 2> tabLooks{0x020AEFC8, 0x020AF000};         // 020B1CEC
constexpr std::array<uint32_t, 2> tabCells{0x020AE4D8, 0x020AE4E0};         // 020B1CD4

inline bool picked(const Roster& r) { return r.flags & 9; }
inline const Record& record(const Roster& r, const Records& pool, unsigned slot) { return pool[r.entries[slot]]; }
inline uint8_t primarySlot(const Roster& r) { return picked(r) ? Roster::onShow : r.next == 0 ? 0 : 6; }

// 02097E74
inline uint16_t findStored(const Roster& r, const Records& pool, uint16_t number) {
    for (unsigned i = 0; i < 256; ++i) {
        const Record& stored = pool[r.stored[i]];
        if (halfword(stored, 0) && halfword(stored, 28) == number) return uint16_t(i);
    }
    return 0xFFFF;
}

// 0209B990
inline int placeAt(const Pen& pen, int16_t page) {
    for (int i = page ? 6 : 0; i < (page ? 7 : 6); ++i) {
        const Place& p = places[i];
        if (pages::within(pen, p.x, p.y, p.width, p.height)) return i;
    }
    return -1;
}

// 0209B668
inline int16_t entryAt(const Roster& r, const Pen& pen) {
    int16_t row = int16_t((r.scroll + pen.y - 70) / 48), column = int16_t(pen.x / 48);
    if (column > 4) column = 4;
    if (row > 51) row = 51;
    return int16_t(row * 5 + column);
}

// The sprites of the list stay on their part of the screen while the four
// rows of cells behind them take turns.
inline int16_t cellOf(const Roster& r, unsigned slot) {
    return int16_t((int16_t(r.scroll / 48) % 4 * 5 + int(slot)) % 20 + 9);
}

inline int32_t pixels(int value) { return int32_t(uint32_t(value) << 16); }
inline void place(Sprite& s, int x, int y) { s.x = pixels(x), s.y = pixels(y); }
inline void placeInList(Sprite& s, const Roster& r) { place(s, s.words[0], s.words[1] - r.scroll % 48); }
inline void play(Sprite& s, uint32_t script, uint16_t wait = 1) { s.wait = wait, s.script = script; }

// 0209D464: the cell is under the frame, and the frame is in view.
inline bool framed(const Roster& r, int16_t cell) {
    return cell == r.cell && r.frameY + 32 >= 70 && r.frameY - 32 <= 192;
}

// 0209E924: the scroll bar's place.
inline int barAt(int16_t scroll) {
    const unsigned at = uint16_t(scroll) > 2388 ? 2388 : uint16_t(scroll);
    return int(at / 27 > 88 ? 88 : at / 27) + 78;
}

// 0209FA20: "Lv." digits, always three, as one picture of three parts.
inline std::array<uint16_t, 10> levelPicture(uint8_t level) {
    constexpr std::array<uint16_t, 10> digits{0x887A, 0x887B, 0x887C, 0x887D, 0x887E,
                                              0x889A, 0x889B, 0x889C, 0x889D, 0x889E};
    const unsigned n = level > 128 ? 128 : level;
    return {3, 0, 0, digits[n / 100], 0, 4, digits[n / 10 % 10], 0, 8, digits[n % 10]};
}

// Slides from the side, 20 frames each.
inline void startSlide(Sprite& s) {
    s.bytes48[0] = 0;
    s.field38 = uint32_t(s.x);
    s.x = int32_t(uint32_t(s.x) + (160u << 16));
}
inline void slide(Sprite& s, uint32_t then, bool restart) {
    if (++s.bytes48[0] < 20) {
        s.x = int32_t(uint32_t(s.x) - (8u << 16));
        return;
    }
    if (restart) s.bytes48[0] = 0;
    s.x = int32_t(s.field38), s.update = then;
}
inline void slideOut(Sprite& s, const Roster& r, uint32_t then, int16_t hiddenOn) {
    if (++s.bytes48[0] < 20) {
        s.x = int32_t(uint32_t(s.x) - 0xCCCCCu);
        return;
    }
    s.bytes48[0] = 0;
    s.x = int32_t(s.field38 - 0x1000000u), s.update = then;
    s.cell = r.next == hiddenOn ? 0 : s.buffer;
}
inline void slideIn(Sprite& s, const std::array<uint32_t, 2>& next) {
    if (++s.bytes48[0] < 20) {
        s.x = int32_t(uint32_t(s.x) + 0xCCCCCu);
        return;
    }
    s.bytes48[0] = 0, s.x = int32_t(s.field38);
    s.bytes48[1] = uint8_t(1 - s.bytes48[1]);
    s.update = next[s.bytes48[1]];
}

inline void drawIcon(const Sprite& s, const Record& r, const Roster& state, const RosterHost& host) {
    host.page.icon(s.buffer, pages::number(r), halfword(r, 2), state.species);
}

// 0209D498: the pen picks a Spectrobe of the list or the team and drags it.
inline void drag(Sprite& s, Roster& r, const Records& pool, const RosterInput& input, const RosterHost& host) {
    const Pen& pen = input.pen;
    if (r.flags & 0x100) return;
    if (r.page == 2) {
        s.update = 0x0209D7F8, s.cell = 0;
        return;
    }
    if (r.flags & 16) return;
    if (r.flags & 1) {
        if (pen.flags & 8) {
            r.fromMark = noMark;
            s.cell = 0;
            if (r.flags & 2) host.page.sound(2), host.drop();
            r.flags &= ~3;
        } else {
            place(s, pen.x, pen.y);
            if (!host.hover(pen.x, pen.y)) {
                const int at = placeAt(pen, r.page);
                if (at >= 0 && at != r.fromCell) {
                    r.overX = places[at].x, r.overY = places[at].y;
                    r.overCell = int16_t(at), r.overEntry = 257;
                    r.overMark = places[at].mark, r.fromPlace = int16_t(at);
                    r.flags |= 2;
                } else {
                    r.overMark = noMark;
                    r.flags &= ~2;
                }
            }
        }
    }
    const auto lift = [&] {
        r.touchX = pen.x, r.touchY = pen.y;
        place(s, pen.x, pen.y);
        s.cell = s.buffer;
        r.flags |= 1;
    };
    if (pen.flags & 4) {
        if (pages::within(pen, 0, 70, 240, 122)) {
            const int16_t entry = entryAt(r, pen);
            if (entry > 0 && entry < 257) {
                host.page.sound(1);
                host.select(pen.x, pen.y);
                r.place = r.fromPlace = Roster::noPlace;
                r.entries[Roster::onShow] = r.entries[Roster::chosen];
                r.fromCell = r.cell, r.fromEntry = r.entry, r.fromMark = listMark;
                lift();
            }
        } else if (const int at = placeAt(pen, r.page); at >= 0) {
            host.page.sound(1);
            r.place = r.fromPlace = int16_t(at);
            r.entries[Roster::onShow] = r.entries[at];
            r.fromCell = int16_t(at), r.fromEntry = 257, r.fromMark = places[at].mark;
            lift();
        }
    }
    const Record& shown = record(r, pool, Roster::onShow);
    if (s.words[1] != halfword(shown, 28)) drawIcon(s, shown, r, host);
    s.words[1] = halfword(shown, 28);
}

// 0209D8D8 (children) and 0209D964 (grown): the page buttons light up while
// something is dragged.
inline void lightButtons(Sprite& s, Roster& r, unsigned which, const RosterHost& host) {
    if (r.flags & 0x100) return;
    if (r.page == 2) {
        s.update = 0x0209D9F0;
    } else if (picked(r)) {
        r.flags |= 128;
        if (r.flags & 64) return;
        host.highlight(2 + which);
        r.flags |= 64;
    } else {
        r.flags &= ~64;
        if (!(r.flags & 128)) return;
        host.highlight(which);
        r.flags &= ~128;
    }
}

// 0209D014: a customized Spectrobe shines, below or above its frame.
inline void shine(Sprite& s, const Roster& r, const Records& pool) {
    const int16_t cell = cellOf(r, s.bytes48[0]);
    const bool custom = record(r, pool, unsigned(cell))[18] & 6;
    auto& step = s.bytes48[2];
    auto& row = s.bytes48[3];
    const auto look = [&](uint8_t which) {
        row = which;
        s.cell = shines[row][step];
    };
    const bool under = framed(r, cell);
    if (under && r.place == Roster::noPlace) place(s, r.frameX + 20, r.frameY - 27);
    else placeInList(s, r);
    look(custom && s.y >> 16 >= 70 ? under ? 1 : 2 : 0);

    if (++s.words[3] < shineFrames[step]) return;
    s.words[3] = 0;
    if (++step >= 4) step = 0;
    if (s.cell) s.cell = shines[row][step];
}

// 0209F370: the mark under the pen, on the place or cell it would drop at.
inline void targetMark(Sprite& s, Roster& r) {
    if ((r.flags & 3) == 3) {
        if (uint32_t(int32_t(r.overMark)) != s.words[0] && r.overMark != noMark) play(s, targetMarks[r.overMark]);
        if (r.fromPlace == Roster::noPlace && r.overEntry == r.entry)
            place(s, r.frameX, r.frameY - (r.place == Roster::noPlace ? 4 : 8));
        else
            place(s, r.overX, r.overY);
    } else {
        s.cell = 0;
        play(s, emptyScript);
    }
    if (r.scroll != r.scrolled) {
        r.overY = int16_t(r.overY - (r.scroll - r.scrolled));
        s.y = pixels(r.overY);
    }
    s.words[0] = uint16_t(r.overMark);
}

// 0209F4EC: the mark of the place that the drag began at or that is picked.
inline void pickedMark(Sprite& s, Roster& r) {
    if (r.page == 2) {
        s.wait = 1, s.cell = 0;
        return;
    }
    if (r.flags & 16) return;
    if (r.flags & 1) {
        if (r.fromMark != noMark) s.wait = 1, s.cell = fromMarks[r.fromMark];
        if (r.fromCell <= 6) place(s, places[r.fromCell].x, places[r.fromCell].y);
        else place(s, r.frameX, r.frameY - 4);
    } else if (r.place == Roster::noPlace) {
        s.wait = 1, s.cell = 0;
    } else {
        const Place& p = places[r.place];
        place(s, p.x, p.y);
        s.wait = 1, s.cell = pickedMarks[p.mark];
    }
    if (r.place != Roster::noPlace || !r.step) return;
    r.touchY = int16_t(r.touchY - r.step);
    s.y = pixels(r.touchY);
}

// 0209FB34: the hand by the chosen Spectrobe. It waits for 120 frames
// without a drag and starts over when the frame moves.
inline void hand(Sprite& s, const Roster& r) {
    auto& rest = s.bytes27[0];
    if (r.place != Roster::noPlace) {
        s.cell = 0;
        return;
    }
    if (r.flags & 1) {
        rest = 120, s.cell = 0;
    } else if (rest) {
        s.cell = 0;
        if (!--rest) play(s, 0x020AF038, 4);
    } else {
        s.cell = 0x020AE3A8;
    }
    if (uint32_t(pixels(r.frameY)) != s.field3C || uint32_t(pixels(r.frameX)) != s.field38) {
        s.wait = 4, rest = 120;
        place(s, r.frameX - 24, r.frameY);
        s.words[0] = uint16_t(r.frameY);
        s.cell = 0;
    }
    s.field38 = uint32_t(pixels(r.frameX)), s.field3C = uint32_t(pixels(r.frameY));
}
} // namespace roster

// The sprite callbacks of the roster on the lower screen, by their address.
inline bool runRosterSprite(uint32_t callback, sprites::Sprite& s, Roster& r, Records& pool,
                            const RosterInput& input, const RosterHost& host) {
    using namespace roster;
    const Pen& pen = input.pen;
    const bool tapped = pen.flags & 4, lifted = pen.flags & 8;
    auto& counter = s.bytes48[0];
    auto& side = s.bytes48[1];
    const auto of = [&](unsigned slot) -> const Record& { return record(r, pool, slot); };
    const auto newIcon = [&](uint32_t tag, uint32_t palette, unsigned slot) {
        s.buffer = host.page.newIcon(tag, palette);
        drawIcon(s, of(slot), r, host);
    };
    // 0209E3A0 and 0209E57C: an arrow of the scroll bar at `top`.
    const auto arrow = [&](const std::array<uint32_t, 2>& looks, uint32_t turning, int top, const auto& scroll) {
        if (r.page == 2) {
            s.update = turning, s.cell = looks[1];
            return;
        }
        if (r.flags & 16) return;
        if (counter == 1) {
            s.cell = looks[0];
            if (lifted) counter = 0;
        } else {
            s.cell = looks[1];
        }
        if (!tapped || !pages::within(pen, 243, top, 13, 10)) return;
        host.page.sound(1);
        scroll();
        counter = 1;
    };
    // 0209E8C4
    const auto dragBar = [&] {
        const int y = (pen.y < 86 ? 86 : pen.y > 174 ? 174 : pen.y) - 8;
        s.y = pixels(y);
        r.scroll = int16_t((y - 78) * 28 > 2388 ? 2388 : (y - 78) * 28);
        host.refresh();
        host.scrollMap();
    };
    // 0209ED58 and 0209ECA4
    const auto turnPage = [&] {
        if (r.flags & 0x110) return;
        if (r.page != 2) {
            if (!tapped || !pages::within(pen, 181, 0, 16, 16)) return;
            host.page.sound(2);
            r.page = 2;
        }
        s.update = 0x0209EC4C;
    };
    // 0209F074 and 0209EF10: the tab of the other page.
    const auto turnTab = [&](unsigned look, int left) {
        if (r.page != 2) {
            if (!tapped || !pages::within(pen, left, 0, 44, 16)) return;
            host.page.sound(2);
            r.page = 2;
        }
        play(s, tabButtonLooks[look]);
        s.update = 0x0209EEDC;
        r.flags = 0;
    };
    // 0209E9D0: leaving takes one of the first two Spectrobes (0209B5DC).
    const auto leave = [&] {
        if (pages::number(of(0)) || pages::number(of(1))) {
            host.page.sound(3);
            r.flags |= 0x100;
        } else {
            host.window(0x020B1E4C);
        }
    };

    switch (callback) {
    // The line between the rows, at 74 and moving with the list.
    case 0x0209C908:
        if (r.step) r.rowY = int16_t(r.rowY - r.step);
        s.y = pixels(r.rowY);
        return true;
    case 0x0209C930: case 0x0209FD04: s.cell = 0x020AE448; return true;

    // The partner's mark: on the cell of the Spectrobe on show's partner.
    case 0x0209C958: {
        const Record& shown = of(Roster::onShow);
        if (!picked(r) || !pages::number(shown)) {
            s.x = pages::offScreen;
            return true;
        }
        const int16_t cell = cellOf(r, counter);
        const uint16_t partner = halfword(of(unsigned(cell)), 30);
        if (partner == 0xFFFF || halfword(shown, 28) != partner) s.x = pages::offScreen;
        else if (cell == r.cell) place(s, r.frameX + 15, r.frameY - 11);
        else placeInList(s, r);
        return true;
    }
    case 0x0209C98C:
        counter = uint8_t(r.placing);
        s.words[0] = uint16_t(counter % 5 * 48 + 32), s.words[1] = uint16_t(counter / 5 * 48 + 100);
        s.x = pages::offScreen, s.y = pixels(s.words[1]);
        return true;

    // The question: its cursor and its picture.
    case 0x0209CB5C:
        if (!(r.flags & 16)) s.x = pages::offScreen;
        else if (r.flags & 32) s.x = pixels(r.choice * 72 + 56);
        return true;
    case 0x0209CB9C: case 0x0209F2B0: return true;
    case 0x0209CBC0: s.cell = r.flags & 16 ? 0x020AFD1C : 0; return true;
    case 0x0209CBE4: case 0x0209F654: s.cell = 0; return true;

    // The two titles over the places of the team (grown) and the one of the child.
    case 0x0209CC08:
        if (r.page != 1) s.update = 0x0209CC3C, s.cell = 0, s.script = emptyScript;
        return true;
    case 0x0209CC3C:
        if (r.page != 1) return true;
        s.wait = 10, s.update = 0x0209CC08;
        s.x = int32_t(s.field38), s.y = int32_t(s.field3C);
        s.script = tabLooks[counter], s.cell = tabCells[counter];
        return true;
    case 0x0209CC9C: case 0x0209CD5C:
        if (callback == 0x0209CC9C) counter = uint8_t(r.placing), s.words[0] = uint16_t(s.x >> 16);
        else s.words[0] = uint16_t(s.y >> 16);
        s.field38 = uint32_t(s.x), s.field3C = uint32_t(s.y);
        s.wait = 10, s.cell = 0;
        return true;
    case 0x0209CCF4:
        if (r.page != 0) s.update = 0x0209CD18, s.cell = 0;
        return true;
    case 0x0209CD18:
        if (r.page != 0) return true;
        s.wait = 10, s.update = 0x0209CCF4, s.cell = 0x020AE488;
        s.x = int32_t(s.field38), s.y = int32_t(s.field3C);
        return true;

    // The mark of a new Spectrobe. Dragging it makes it an old one.
    case 0x0209CDA4: {
        const int16_t cell = cellOf(r, counter);
        uint8_t& flags = pool[r.entries[unsigned(cell)]][18];
        if (picked(r) && r.cell == cell) flags &= uint8_t(~1);
        s.x = flags & 1 ? pixels(s.words[0]) : pages::offScreen;
        s.y = pixels(s.words[1] - r.scroll % 48);
        return true;
    }
    case 0x0209CEC8:
        counter = uint8_t(r.placing);
        s.words[0] = uint16_t(counter % 5 * 48), s.words[1] = uint16_t(counter / 5 * 48 + 106);
        s.y = pixels(s.words[1]);
        s.x = of(unsigned(cellOf(r, counter)))[18] & 1 ? pixels(s.words[0]) : pages::offScreen;
        return true;
    case 0x0209D014: shine(s, r, pool); return true;
    case 0x0209D2E0: {
        counter = uint8_t(r.placing);
        s.words[0] = uint16_t(counter % 5 * 48 + 36), s.words[1] = uint16_t(counter / 5 * 48 + 74), s.words[3] = 0;
        s.bytes48[2] = 0, s.bytes48[3] = 2;
        place(s, s.words[0], s.words[1]);
        const int16_t cell = cellOf(r, counter);
        if (framed(r, cell)) {
            s.cell = shines[1][3];
            place(s, r.frameX + 20, r.frameY - 27);
        } else {
            s.cell = of(unsigned(cell))[18] & 6 ? shines[2][3] : 0;
        }
        return true;
    }

    // The dragged Spectrobe.
    case 0x0209D498: drag(s, r, pool, input, host); return true;
    case 0x0209D7F8:
        if (r.page != 2) s.update = 0x0209D498;
        return true;
    case 0x0209D814:
        newIcon(0x020B2350, 0x020AEB10, Roster::onShow);
        s.cell = 0, s.words[1] = halfword(of(Roster::onShow), 28);
        return true;

    // The page switch, whose sprite is never seen.
    case 0x0209D8D8: lightButtons(s, r, 1, host); return true;
    case 0x0209D964: lightButtons(s, r, 0, host); return true;
    case 0x0209D9F0:
        if (++counter < 20) {
            r.fade = int32_t(uint32_t(r.fade) + 0xCCCCCu);
            host.brightness(uint16_t(uint32_t(r.fade) >> 16));
            return true;
        }
        counter = 0, side = uint8_t(1 - side);
        r.fade = 0x1000000;
        host.brightness(256);
        s.update = 0x0209DAD8;
        r.next = side;
        host.resetPage();
        host.scrollMap();
        host.buildPage(r.next);
        return true;
    case 0x0209DAD8:
        if (++counter < 20) {
            r.fade = int32_t(uint32_t(r.fade) - 0xCCCCCu);
            host.brightness(uint16_t(uint32_t(r.fade) >> 16));
            return true;
        }
        counter = 0, r.fade = 0;
        host.brightness(0);
        s.update = pageSwitch[side];
        r.page = r.next;
        return true;
    case 0x0209DB54:
        if (input.faded) s.update = 0x0209DAD8;
        return true;
    case 0x0209DB94: counter = side = 0, r.fade = 0x1000000, s.cell = 0; return true;

    // The chosen Spectrobe, larger and in its frame.
    case 0x0209DDAC: {
        const Record& chosen = of(Roster::chosen);
        if (s.words[1] != pages::number(chosen)) drawIcon(s, chosen, r, host);
        s.words[1] = pages::number(chosen);
        s.cell = r.place == Roster::noPlace ? s.buffer : 0;
        place(s, r.frameX, r.frameY - 4);
        return true;
    }
    case 0x0209DE2C:
        newIcon(0x020B2358, 0x020AE9F8, Roster::chosen);
        s.cell = s.buffer, s.words[1] = pages::number(of(Roster::chosen));
        return true;

    // The child in its place.
    case 0x0209DED4:
        if (s.words[1] != pages::number(of(6))) drawIcon(s, of(6), r, host);
        s.words[1] = pages::number(of(6));
        [[fallthrough]];
    case 0x0209DF34:
        if (r.page == 2) s.update = 0x0209DF50;
        return true;
    case 0x0209DF50: slideOut(s, r, 0x0209DFBC, 0); return true;
    case 0x0209DFBC: slideIn(s, childIcon); return true;
    case 0x0209E01C:
        if (input.faded) s.update = 0x0209DFBC;
        return true;
    case 0x0209E05C:
        newIcon(0x020B2364, 0x020AE96C, 6);
        counter = 0, side = 1;
        s.field38 = uint32_t(s.x), s.x = int32_t(uint32_t(s.x) - 0x1000000u);
        s.cell = 0, s.words[1] = pages::number(of(6));
        return true;

    // The grown ones in their places.
    case 0x0209E140: {
        const Record& own = of(s.bytes48[2]);
        if (s.words[1] != halfword(own, 28)) drawIcon(s, own, r, host);
        s.words[1] = halfword(own, 28);
        [[fallthrough]];
    }
    case 0x0209E124:
        if (r.page == 2) s.update = 0x0209E1A8;
        return true;
    case 0x0209E1A8: slideOut(s, r, 0x0209E214, 1); return true;
    case 0x0209E214: slideIn(s, teamIcon); return true;
    case 0x0209E274:
        if (input.faded) s.update = 0x0209E214;
        return true;
    case 0x0209E2B4:
        s.bytes48[2] = uint8_t(r.placing);
        newIcon(0x020B2370, iconPalettes[s.bytes48[2]], s.bytes48[2]);
        counter = 0, side = 1;
        s.field38 = uint32_t(s.x), s.x = int32_t(uint32_t(s.x) - 0x1000000u);
        s.cell = s.buffer, s.words[1] = halfword(of(s.bytes48[2]), 28);
        return true;

    // The scroll bar and its arrows.
    case 0x0209E3A0: arrow(downArrow, 0x0209E498, 183, host.scrollDown); return true;
    case 0x0209E57C: arrow(upArrow, 0x0209E674, 67, host.scrollUp); return true;
    case 0x0209E498: case 0x0209E674:
        if (r.page != 2) s.update = callback == 0x0209E498 ? 0x0209E3A0 : 0x0209E57C;
        return true;
    case 0x0209E4B4: counter = 0, s.cell = downArrow[1]; return true;
    case 0x0209E690: counter = 0, s.cell = upArrow[1]; return true;
    case 0x0209E748:
        if (r.page == 2) {
            s.update = 0x0209E848;
            return true;
        }
        if (r.flags & 16) return true;
        s.cell = r.flags & 4 ? 0x020AE684 : 0x020AE5E4;
        if (r.flags & 4) {
            if (lifted) r.flags &= ~4;
            else dragBar();
        }
        if (tapped && pages::within(pen, 243, 78, 13, 104)) {
            r.flags |= 4;
            dragBar();
        }
        if (r.scroll != r.scrolled) s.y = pixels(barAt(r.scroll));
        r.step = int16_t(r.scroll - r.scrolled);
        r.scrolled = r.scroll;
        return true;
    case 0x0209E848:
        if (r.page != 2) s.y = pixels(barAt(0)), s.update = 0x0209E748;
        return true;
    case 0x0209E880:
        s.cell = 0x020AE5E4;
        host.scrollMap();
        return true;

    // The done button.
    case 0x0209E9D0:
        if (r.flags & 0x100) {
            if (side) return true;
            play(s, 0x020AFBBC);
            r.wait = 40, side = 1;
            host.finish();
            return true;
        }
        if (r.flags & 16 || r.page >= 2) return true;
        if (tapped && pages::within(pen, 208, 0, 48, 24)) leave();
        if (input.pressed & 2 && !(r.flags & 8)) leave();
        return true;
    case 0x0209EAFC: slide(s, 0x0209E9D0, false); return true;
    case 0x0209EB34:
        if (input.faded) s.update = 0x0209EAFC;
        return true;
    case 0x0209EB74: startSlide(s), side = 0, s.cell = 0x020AE88C; return true;

    // The page button.
    case 0x0209EC4C:
        if (r.page == 2) return true;
        counter = 0, side = uint8_t(1 - side);
        s.update = pageButton[side];
        play(s, pageButtonLooks[side]);
        return true;
    case 0x0209ECA4: case 0x0209ED58: turnPage(); return true;
    case 0x0209EE0C: slide(s, 0x0209ED58, true); return true;
    case 0x0209EE50:
        if (input.faded) s.update = 0x0209EE0C;
        return true;
    case 0x0209EE90: startSlide(s), side = 0, s.script = pageButtonLooks[0]; return true;

    // The tabs.
    case 0x0209EEDC:
        if (r.page == 2) return true;
        side = uint8_t(1 - side), s.update = tabButton[side];
        return true;
    case 0x0209EF10:
        if (r.flags & 0x110) return true;
        if (input.tutorial && !input.childInParty && !(r.flags & 0x200)) host.window(0x020B1E7C);
        turnTab(0, 92);
        return true;
    case 0x0209F074:
        if (!(r.flags & 0x110)) turnTab(1, 136);
        return true;
    case 0x0209F16C:
        slide(s, 0x0209F074, false);
        if (counter >= 20 && input.tutorial && !input.childInParty) host.window(0x020B1E64);
        return true;
    case 0x0209F228:
        if (input.faded) s.update = 0x0209F16C;
        return true;
    case 0x0209F268: startSlide(s), side = 0, s.cell = 0x020AECE8; return true;
    case 0x0209F2B4: slide(s, 0x0209F2B0, false); return true;
    case 0x0209F2EC:
        if (input.faded) s.update = 0x0209F2B4;
        return true;
    case 0x0209F32C: startSlide(s), s.cell = 0x020AEBC8; return true;

    // The marks.
    case 0x0209F370: targetMark(s, r); return true;
    case 0x0209F484: s.cell = 0, s.words[0] = 0; return true;
    case 0x0209F4EC: pickedMark(s, r); return true;

    // The name and the level in the frame.
    case 0x0209F6AC: case 0x0209F7DC: {
        const Record& chosen = of(Roster::chosen);
        const auto serial = halfword(chosen, 28);
        const bool initial = callback == 0x0209F7DC;
        if (initial) {
            s.buffer = host.page.graphics.allocate(192, 0x020B237C);
            host.page.graphics.clear(s.buffer, 192, false);
            host.page.graphics.font(2);
        }
        if (initial || s.words[2] != serial) {
            if (!initial || !pages::number(chosen)) host.page.graphics.clear(s.buffer, 192, true);
            if (pages::number(chosen)) host.status.label(s.buffer, StatusHost::Source::record, r.entries[Roster::chosen], 6);
            host.page.graphics.upload(s.buffer, 0x06603C00, 192, false);
        }
        s.words[2] = serial;
        s.cell = 0x020AE634;
        if (initial) {
            s.words[0] = 24, s.words[1] = 17;
        } else {
            if (r.place != Roster::noPlace) s.cell = 0;
            place(s, r.frameX - s.words[0], r.frameY + s.words[1]);
        }
        return true;
    }
    case 0x0209F8F8: case 0x0209F994: {
        const Record& chosen = of(Roster::chosen);
        const bool initial = callback == 0x0209F994;
        if (initial) {
            s.buffer = host.page.graphics.allocate(20, 0x020B238C);
            host.page.graphics.clear(s.buffer, 20, false);
        }
        const bool changed = s.words[0] != halfword(chosen, 28);
        s.words[0] = halfword(chosen, 28);
        if (initial || r.place == Roster::noPlace || (changed && pages::number(chosen))) {
            host.level(s.buffer, levelPicture(chosen[17]));
            s.cell = s.buffer;
        }
        if (initial) {
            place(s, 53, 46);
        } else {
            if (r.place != Roster::noPlace) s.cell = 0;
            place(s, r.frameX - 19, r.frameY - 26);
        }
        return true;
    }
    case 0x0209FB34: hand(s, r); return true;
    case 0x0209FC34:
        s.bytes27[0] = 120, s.wait = 4, s.cell = 0x020AE3A8;
        s.words[0] = uint16_t(s.y >> 16);
        s.field38 = uint32_t(pixels(r.frameX)), s.field3C = uint32_t(pixels(r.frameY));
        place(s, r.frameX - 24, r.frameY);
        return true;
    case 0x0209FCB4:  // The frame itself, which moves with the list.
        if (r.step) r.frameY = int16_t(r.frameY - r.step);
        s.cell = r.place == Roster::noPlace ? 0x020AE448 : 0;
        place(s, r.frameX, r.frameY);
        return true;
    default: return false;
    }
}

namespace roster {
// 0209A664, 0209A424, 0209A1C4 and 02099F4C, by the kind of label.
inline void drawLabel(Label type, uint32_t buffer, unsigned slot, const Roster& r, const Records& pool,
                      const StatusHost& host) {
    using Source = StatusHost::Source;
    const Record& own = record(r, pool, slot);
    const uint16_t id = pages::number(own);
    if (!id) return;
    switch (type) {
    case Label::part: host.label(buffer, Source::part, firstPart(id) + ((own[18] & 7) >> 1) + 1, 8); break;
    case Label::species: host.label(buffer, Source::species, speciesTableRow(id), 8); break;
    case Label::partner: {
        const auto at = findStored(r, pool, halfword(own, 30));
        if (at != 0xFFFF) host.label(buffer, Source::record, r.stored[at], 6);
        break;
    }
    case Label::name: host.label(buffer, Source::record, r.entries[slot], 6); break;
    }
}

// Unlike in Seq_TeamSelMB both columns draw again while the screen is dark
// between two pages, the first one after clearing its strip.
inline void label(sprites::Window& w, Label type, bool initial, const Roster& r, const Records& pool,
                  const RosterHost& host) {
    constexpr uint32_t tags[] = {0x020B227C, 0x020B228C, 0x020B229C, 0x020B22B0};
    const auto& g = host.status.graphics;
    auto& column = w.bytes40[0];
    auto& slot = w.bytes40[1];
    const bool wide = type == Label::part || type == Label::species;
    const unsigned bytes = wide ? 256 : 192;
    const bool dark = r.fade == 0x1000000;
    const auto draw = [&](bool clear) {
        if (clear && wide) host.status.fill(w.field2C, bytes, 0x11);
        else if (clear) g.clear(w.field2C, bytes, !initial);
        if (initial) g.font(2);
        drawLabel(type, w.field2C, slot, r, pool, host.status);
        if (initial) g.wait();
        g.upload(w.field2C, w.target, bytes, initial);
    };
    if (initial) {
        column = slot = uint8_t(r.placing);
        w.size = 0;
    } else if (!column) {
        slot = primarySlot(r);
        if (!picked(r) && dark) draw(true);
    } else {
        if (r.next) return;
        slot = 1;
        if (dark) draw(type == Label::name);
    }
    const Record& own = record(r, pool, slot);
    const uint16_t key = type == Label::species ? pages::number(own) : halfword(own, 28);
    if (initial) w.field2C = g.allocate(bytes, tags[unsigned(type)]);
    if (initial || key != w.field3C) draw(true);
    w.field3C = key;
}

using Digits = std::array<uint16_t, 3>;
constexpr Digits noDigits{0xA00C, 0xA00C, 0xA00C}, coveredDigits{0xA000, 0xA000, 0xA000};

inline void strip(sprites::Window& w, const Digits& digits, const RosterHost& host) {
    host.status.strip(w.field2C, digits);
    w.cell = w.field2C;
}

// 0209AC10: a level of three digits, with a second set of tiles for the child.
inline Digits levelDigits(uint8_t level, bool child) {
    const uint16_t first = child ? 0xA376 : 0xA096;
    return {uint16_t(first + level / 100), uint16_t(first + level / 10 % 10), uint16_t(first + level % 10)};
}

// 0209AA3C and 0209AB4C
inline void level(sprites::Window& w, bool initial, const Roster& r, const Records& pool, const RosterHost& host) {
    auto& column = w.bytes40[0];
    auto& slot = w.bytes40[1];
    const auto draw = [&](bool child) {
        const Record& own = record(r, pool, slot);
        strip(w, pages::number(own) ? levelDigits(own[17], child) : coveredDigits, host);
    };
    if (initial) {
        column = slot = uint8_t(r.placing);
        w.field2C = host.status.graphics.allocate(6, 0x020B22E8);
        host.status.graphics.clear(w.field2C, 6, false);
        const Record& own = record(r, pool, slot);
        w.field3C = own[17], w.field3E = halfword(own, 28);
        draw(false);
        return;
    }
    if (!column) {
        slot = primarySlot(r);
    } else if (r.next == 0) {
        slot = 1;
        if (picked(r)) strip(w, coveredDigits, host);
        else draw(false);
    } else {
        if (r.fade == 0x1000000) strip(w, coveredDigits, host);
        return;
    }
    const uint16_t serial = halfword(record(r, pool, slot), 28);
    if (w.field3E != serial) draw(r.next != 0);
    w.field3E = serial;
}

// 0209AC84 (defense, at +12) and 0209AF2C (attack, at +8) with their setups.
// A drag covers the second column with a word of three tiles.
inline void stat(sprites::Window& w, unsigned offset, bool initial, const Roster& r, const Records& pool,
                 const RosterHost& host) {
    const bool attack = offset == 8;
    auto& column = w.bytes40[0];
    auto& slot = w.bytes40[1];
    const auto draw = [&] {
        const Record& own = record(r, pool, slot);
        strip(w, pages::number(own) ? formatStatus(int16_t(halfword(own, offset))) : noDigits, host);
    };
    const auto cover = [&](bool child) {
        const uint16_t first = attack ? (child ? 0x9041 : 0x905E) : (child ? 0x9059 : 0x907C);
        strip(w, {first, uint16_t(first + 1), uint16_t(first + 2)}, host);
    };
    if (initial) {
        column = slot = uint8_t(r.placing);
        w.field2C = host.status.graphics.allocate(6, attack ? 0x020B2308 : 0x020B22F8);
        host.status.graphics.clear(w.field2C, 6, false);
        const Record& own = record(r, pool, slot);
        w.field3C = halfword(own, offset), w.field3E = halfword(own, 28);
        draw();
        return;
    }
    if (!column) {
        slot = primarySlot(r);
    } else if (r.next == 0) {
        slot = 1;
        if (picked(r)) cover(false);
        else draw();
    } else {
        if (r.fade == 0x1000000) strip(w, coveredDigits, host);
        if (picked(r)) cover(true);
        else strip(w, coveredDigits, host);
        return;
    }
    const uint16_t serial = halfword(record(r, pool, slot), 28);
    if (w.field3E != serial) draw();
    w.field3E = serial;
}

// 0209B1D4 and 0209B310: the health and its limit with a stroke between them.
inline void health(sprites::Window& w, bool initial, const Roster& r, const Records& pool, const RosterHost& host) {
    auto& column = w.bytes40[0];
    auto& slot = w.bytes40[1];
    const auto draw = [&] {
        const Record& own = record(r, pool, slot);
        const bool filled = pages::number(own);
        const Digits now = filled ? formatStatus(int16_t(halfword(own, 2))) : noDigits;
        const Digits most = filled ? formatStatus(int16_t(halfword(own, 4))) : noDigits;
        host.status.health(w.field2C, {now[0], now[1], now[2], 0xA001, most[0], most[1], most[2]});
        w.cell = w.field2C;
    };
    if (initial) {
        column = slot = uint8_t(r.placing);
        w.field2C = host.status.graphics.allocate(14, 0x020B2318);
        host.status.graphics.clear(w.field2C, 14, false);
        const Record& own = record(r, pool, slot);
        w.field3C = halfword(own, 2), w.field3E = halfword(own, 4), w.field34 = halfword(own, 28);
        draw();
        return;
    }
    if (!column) {
        slot = primarySlot(r);
    } else if (r.next == 0) {
        slot = 1;
        if (picked(r)) {
            host.status.health(w.field2C, {0x8BB3, 0x8FB3, 0x8BB3, 0x8FB3, 0x8BB3, 0x8FB3, 0x8BB3});
            w.cell = w.field2C;
        } else {
            draw();
        }
    } else {
        if (r.fade == 0x1000000) {
            host.status.health(w.field2C, {0xA000, 0xA000, 0xA000, 0xA000, 0xA000, 0xA000, 0xA000});
            w.cell = w.field2C;
        }
        return;
    }
    const uint16_t serial = halfword(record(r, pool, slot), 28);
    if (w.field34 != serial) draw();
    w.field34 = serial;
}

// 0209A6C4 and 0209A880 with their setups: one digit of the species table
// about the Spectrobe on show, only while something is dragged.
inline void speciesDigit(sprites::Window& w, unsigned offset, bool initial, const Roster& r, const Records& pool,
                         const RosterHost& host) {
    const uint16_t onShow = pages::number(record(r, pool, Roster::onShow));
    const auto draw = [&](uint16_t tile) {
        host.status.digit(w.field2C, tile);
        w.cell = w.field2C;
    };
    const auto value = [&] {
        const unsigned digit = host.status.speciesByte(speciesTableRow(onShow), offset);
        return statusDigits[digit > 9 ? 9 : digit];
    };
    if (initial) {
        w.field2C = host.status.graphics.allocate(2, offset == 69 ? 0x020B22C0 : 0x020B22D4);
        host.status.graphics.clear(w.field2C, 2, false);
        // The test is of the tile's own place, the number still of the one on show.
        draw(pages::number(record(r, pool, w.bytes40[1])) ? value() : 0xA00C);
    } else {
        draw(!picked(r) ? 0xA000 : onShow ? value() : 0xA00C);
        if (!picked(r)) return;
    }
    w.field3C = onShow;
}

// 020993EC and 020994C8: the four signed bonuses of the species, of the
// dragged Spectrobe or summed over places 2 to 5.
inline void chart(Sprite& s, Roster& r, const Records& pool, const PageGraphics& g, bool initial) {
    const bool one = !initial && picked(r);
    if (initial) {
        s.buffer = g.allocate(50, 0x020B2260);
        g.clear(s.buffer, 50, false);
    } else if (r.next == 1) {
        s.cell = 0;
        return;
    }
    bool refresh = initial || one || s.x == pixels(184);
    for (unsigned i = 0; i < 4; ++i) refresh = refresh || s.words[i] != halfword(record(r, pool, i + 2), 28);
    if (refresh) {
        r.bonuses.fill(0);
        for (unsigned j = 0; j < (one ? 1u : 4u); ++j) {
            const uint16_t id = pages::number(record(r, pool, one ? unsigned(Roster::onShow) : j + 2));
            for (unsigned i = 0; id && i < 4; ++i)
                r.bonuses[i] = int8_t(r.bonuses[i] + g.bonus(speciesTableRow(id), i));
        }
        g.chart(s.buffer, initial, pages::chartParts(r.bonuses, 4));
    }
    if (!one)
        for (unsigned i = 0; i < 4; ++i) s.words[i] = pages::number(record(r, pool, i + 2));
    if (!initial) place(s, one ? 184 : 96, 74);
    s.cell = s.buffer;
}
} // namespace roster

// The sprite callbacks of the status display on the upper screen.
inline bool runRosterStatus(uint32_t callback, sprites::Sprite& s, Roster& r, const Records& pool,
                            const RosterInput& input, const RosterHost& host) {
    using namespace roster;
    const auto& g = host.page.graphics;
    auto& column = s.bytes48[0];
    auto& slot = s.bytes48[1];
    const auto of = [&](unsigned at) -> const Record& { return record(r, pool, at); };
    const auto species = [&](unsigned at) { return pages::number(of(at)); };
    const auto attributes = [&](uint16_t id) { return host.page.attributes(speciesTableRow(id)); };
    const auto category = [&](unsigned at) {
        const uint16_t id = species(at);
        s.cell = categories[id ? attributes(id) & 7 : 4];
    };
    const auto showIfStored = [&](unsigned at) {
        const bool found = species(at) && findStored(r, pool, halfword(of(at), 30)) != 0xFFFF;
        s.x = found ? int32_t(s.field38) : pages::offScreen;
    };
    const bool dragged = picked(r) && species(Roster::onShow);
    switch (callback) {
    // A mark for a place whose partner is stored.
    case 0x020988EC:
        if (column == 0) {
            slot = primarySlot(r);
        } else if (picked(r) || r.next) {
            s.x = pages::offScreen;
            return true;
        } else {
            slot = 1;
        }
        showIfStored(slot);
        return true;
    case 0x02098984:
        column = slot = uint8_t(r.placing);
        s.script = 0x020AF118;
        s.words[0] = halfword(of(column), 28);
        s.field38 = uint32_t(s.x);
        showIfStored(slot);
        return true;
    // The mark of two partners in the first two places.
    case 0x02098A40: {
        const uint16_t partner = halfword(of(slot), 30);
        const bool pair = r.next != 1 && !picked(r) && species(0) && species(1) && partner != 0xFFFF &&
                          partner == halfword(of(uint8_t(1 - slot)), 28);
        s.x = pair ? int32_t(s.field38) : pages::offScreen;
        return true;
    }
    case 0x02098B00:
        column = uint8_t(r.placing), slot = column ? 1 : 0;
        s.script = pairLooks[column], s.field38 = uint32_t(s.x);
        return true;
    case 0x02098B60:
        if (r.next != 1) s.x = dragged ? int32_t(s.field38) : pages::offScreen;
        return true;
    case 0x02098BA8: s.field38 = uint32_t(s.x), s.x = pages::offScreen; return true;
    // The description of the dragged Spectrobe, under L or R.
    case 0x02098BD4:
        if (r.next != 1) s.cell = dragged && input.held & 0x300 ? 0x020AFDD4 : 0;
        return true;
    case 0x02098C40: s.cell = 0, column = 0; return true;
    case 0x02098C68: case 0x02098D70: {
        const bool initial = callback == 0x02098D70;
        if (initial) {
            column = Roster::onShow;
            s.buffer = g.allocate(6144, 0x020B2244);
        } else {
            if (r.next == 1) return true;
            s.cell = dragged && input.held & 0x300 ? 0x020AE844 : 0;
        }
        const uint16_t id = species(column);
        if (initial || s.words[0] != id) {
            g.clear(s.buffer, 6144, !initial);
            if (initial) g.font(2), g.ink(0, 2);
            if (id > 100) {
                const auto text = g.description(speciesTableRow(id));
                g.drawText(s.buffer, text, 24, 8, 0);
                g.releaseText(text);
            }
            if (initial) g.wait();
            for (unsigned i = 0; i < 8; ++i)
                g.upload(s.buffer + 768 * i, 0x06402800 + 1024 * i, 768, initial);
        }
        if (initial) s.cell = 0;
        s.words[0] = id;
        return true;
    }
    // The four places around the child.
    case 0x02098F04: case 0x02098FB8: {
        const bool initial = callback == 0x02098FB8;
        if (initial) {
            s.buffer = g.allocate(26, 0x020B2254);
            g.clear(s.buffer, 26, false);
            slot = 6;
        } else {
            if (!r.next) {
                s.cell = 0;
                return true;
            }
            slot = picked(r) ? Roster::onShow : 6;
            place(s, 200, 40);
        }
        const uint16_t id = species(slot);
        if (initial || s.words[0] != id)
            g.picture(s.buffer, pages::statusPicture(attributes(id) >> 11, {0x30A6, 0x30A2, 0x30A4, 0x30A0}));
        s.words[0] = id, s.cell = s.buffer;
        return true;
    }
    case 0x02099178: s.x = r.next ? int32_t(s.field38) : pages::offScreen; return true;
    case 0x02099198: s.field38 = uint32_t(s.x); return true;
    // The element of the child.
    case 0x020991BC: {
        if (!r.next) {
            s.cell = 0;
            return true;
        }
        slot = picked(r) ? Roster::onShow : 6;
        const uint16_t id = species(slot);
        if (s.words[0] != id) s.words[1] = attributes(id) >> 7 & 15;
        s.words[0] = id, s.cell = elements[s.words[1]];
        return true;
    }
    case 0x02099250: {
        const uint16_t id = species(6);
        s.words[0] = id, s.words[1] = attributes(id) >> 7 & 15;
        s.cell = elements[s.words[1] > 9 ? 0 : s.words[1]];
        slot = 6;
        return true;
    }
    case 0x020992DC: case 0x0209937C: {
        const bool initial = callback == 0x0209937C;
        if (!initial && (r.next == 1 || picked(r))) {
            s.x = pages::offScreen;
            return true;
        }
        bool changed = initial;
        for (unsigned i = 0; i < 4; ++i) changed = changed || s.words[i] != halfword(of(i + 2), 28);
        if (changed) play(s, 0x020AFD78);
        for (unsigned i = 0; i < 4; ++i) s.words[i] = halfword(of(i + 2), 28);
        if (initial) s.field38 = uint32_t(s.x);
        else s.x = int32_t(s.field38);
        return true;
    }
    case 0x020993EC: case 0x020994C8: chart(s, r, pool, g, callback == 0x020994C8); return true;
    // The category and the icon of each column.
    case 0x02099A44:
        column = slot = uint8_t(r.placing);
        category(column);
        s.words[0] = species(column);
        return true;
    case 0x0209997C:
        if (!column) {
            slot = primarySlot(r);
        } else {
            if (!r.next) slot = 1;
            if (r.next || picked(r)) {
                s.cell = 0;
                return true;
            }
            category(column);
        }
        if (s.words[0] != species(slot)) category(slot);
        s.words[0] = species(slot);
        return true;
    case 0x02099B08: case 0x02099C4C: {
        const bool initial = callback == 0x02099C4C;
        if (initial) {
            column = slot = uint8_t(r.placing);
            s.buffer = host.page.newIcon(0x020B2270, statusPalettes[column]);
        } else if (!column) {
            slot = primarySlot(r);
        } else {
            if (!r.next) slot = 1;
            if (r.next || picked(r)) {
                s.cell = 0;
                return true;
            }
            s.cell = species(1) ? s.buffer : 0;
        }
        const uint16_t serial = halfword(of(slot), 28);
        if (initial || s.words[1] != serial) {
            s.cell = 0;
            if (species(slot)) {
                g.iconTiles(species(slot), 288 + 16 * column, initial);
                drawIcon(s, of(slot), r, host);
                s.cell = s.buffer;
            }
        }
        s.words[1] = serial;
        return true;
    }
    default: return false;
    }
}

// The windows and number tiles of both screens.
inline bool runRosterWindow(uint32_t callback, sprites::Window& w, Roster& r, const Records& pool,
                            const RosterHost& host) {
    using namespace roster;
    constexpr uint32_t frames[] = {0x02099D70, 0x02099FE8, 0x0209A240, 0x0209A4B0};
    constexpr uint32_t setups[] = {0x02099E94, 0x0209A10C, 0x0209A36C, 0x0209A56C};
    for (unsigned i = 0; i < 4; ++i) {
        if (callback != frames[i] && callback != setups[i]) continue;
        label(w, Label(i), callback == setups[i], r, pool, host);
        return true;
    }
    switch (callback) {
    case 0x0209A6C4: case 0x0209A760: speciesDigit(w, 69, callback == 0x0209A760, r, pool, host); return true;
    case 0x0209A880: case 0x0209A91C: speciesDigit(w, 68, callback == 0x0209A91C, r, pool, host); return true;
    case 0x0209AA3C: case 0x0209AB4C: level(w, callback == 0x0209AB4C, r, pool, host); return true;
    case 0x0209AC84: case 0x0209ADC4: stat(w, 12, callback == 0x0209ADC4, r, pool, host); return true;
    case 0x0209AF2C: case 0x0209B06C: stat(w, 8, callback == 0x0209B06C, r, pool, host); return true;
    case 0x0209B1D4: case 0x0209B310: health(w, callback == 0x0209B310, r, pool, host); return true;
    // The tiles of an icon in the list, the team or the frame.
    case 0x020A0700: case 0x020A0760: {
        const bool initial = callback == 0x020A0760;
        if (initial) w.field3C = uint16_t(r.placing);
        const uint16_t id = pages::number(record(r, pool, w.field3C));
        if (initial) {
            w.size = 0;
            host.status.placeIcon(id, w.layer, w.row);
        } else if (w.field3E != id) {
            host.status.loadIcon(id, r.icons[w.field3C], w.target);
        }
        w.field3E = id;
        return true;
    }
    default: return false;
    }
}

// 02096C14, 02097264 and 020971B8: what the screen starts with.
inline ScreenPlacements rosterStatusPlacements(uint32_t& placing) {
    ScreenPlacements out;
    constexpr uint32_t upper = 0x07000000;
    const auto add = [&](std::vector<Placement>& list, uint32_t screen, int x, int y, uint32_t sprite) {
        list.push_back({screen, int16_t(x), int16_t(y), sprite, placing});
    };
    const auto sprite = [&](int x, int y, uint32_t at) { add(out.sprites, upper, x, y, at); };
    sprite(16, 132, 0x020B1EF4);   // the description and the panel behind it
    sprite(0, 128, 0x020B1F60);
    sprite(216, 17, 0x020B1F24);
    for (placing = 0; placing < 2; ++placing) {
        sprite(placing ? 212 : 12, 12, 0x020B1F54);  // the icon and the category of each column
        sprite(placing ? 142 : 96, 42, 0x020B1E58);
    }
    placing = 1;
    sprite(96, 74, 0x020B1FA8);    // the bonuses
    sprite(96, 104, 0x020B1FCC);
    sprite(219, 8, 0x020B1D80);    // the child's element
    sprite(200, 40, 0x020B1E88);
    sprite(231, 25, 0x020B1DD4);
    for (placing = 0; placing < 2; ++placing) {
        sprite(128, 157, 0x020B1FB4);                // partners
        sprite(placing ? 208 : 32, 168, 0x020B1DA4);
    }
    for (placing = 0; placing < 2; ++placing) {      // health, attack, defense and level
        const bool right = placing;
        add(out.tiles, 15, right ? 24 : 1, 12, 0x020B1D44);
        add(out.tiles, 15, right ? 26 : 3, 15, 0x020B1D68);
        add(out.tiles, 15, right ? 26 : 3, 18, 0x020B1D8C);
        add(out.tiles, 15, right ? 23 : 8, 4, 0x020B1DBC);
    }
    placing = 1;
    add(out.tiles, 15, 27, 16, 0x020B1DEC);
    add(out.tiles, 15, 27, 19, 0x020B1E34);
    for (placing = 0; placing < 2; ++placing) {      // name, species, partner and part
        const bool right = placing;
        add(out.windows, 5, 0, right ? 41 : 13, 0x020B1EA0);
        add(out.windows, 5, 0, right ? 47 : 19, 0x020B1ED0);
        add(out.windows, 5, 0, right ? 63 : 35, 0x020B1EB8);
        add(out.windows, 5, 0, right ? 55 : 27, 0x020B1F0C);
    }
    placing = 1;
    return out;
}

inline ScreenPlacements rosterPlacements(uint32_t& placing) {
    ScreenPlacements out;
    const auto sprite = [&](int x, int y, uint32_t at) {
        out.sprites.push_back({0x07000400, int16_t(x), int16_t(y), at, placing});
    };
    sprite(0, 0, 0x020B1FC0);      // the page switch
    sprite(56, 176, 0x020B1E10);   // the question
    sprite(0, 144, 0x020B1DF8);
    sprite(120, 103, 0x020B1DC8);  // the dragged Spectrobe
    sprite(48, 102, 0x020B1EAC);   // the hand
    sprite(0, 0, 0x020B1EE8);      // the marks
    sprite(0, 0, 0x020B1F00);
    sprite(4, 74, 0x020B1E70);     // the line between the rows
    sprite(246, 70, 0x020B1F84);   // the scroll bar
    sprite(246, 182, 0x020B1F90);
    sprite(246, 78, 0x020B1F78);
    for (placing = 0; placing < 3; ++placing) sprite(0, 0, 0x020B1FD8);  // the level, name, icon and frame of the chosen one
    placing = 2;
    sprite(120, 103, 0x020B1EDC);
    sprite(120, 103, 0x020B1F30);
    sprite(72, 102, 0x020B1E94);
    for (placing = 0; placing < Roster::cells; ++placing) {
        sprite(0, 0, 0x020B1D5C);  // the shine, the new mark and the partner's mark
        sprite(0, 0, 0x020B1D98);
        sprite(0, 0, 0x020B1E40);
    }
    for (placing = 0; placing < 6; ++placing) {
        constexpr int16_t x[] = {24, 64, 104, 144, 184, 224};
        sprite(x[placing], placing < 2 ? 29 : 48, 0x020B1F9C);
    }
    sprite(72, 44, 0x020B1D50);    // the child
    sprite(189, 8, 0x020B1F48);    // the page button, the tabs, the done button and the panel behind them
    sprite(88, 0, 0x020B1F3C);
    sprite(208, 0, 0x020B1F6C);
    sprite(80, 0, 0x020B1F18);
    for (placing = 0; placing < Roster::firstCell + Roster::cells; ++placing) {
        const bool cell = placing >= Roster::firstCell;
        const unsigned row = cell ? 160 + 16 * (placing - Roster::firstCell) : 512 + 16 * placing;
        out.windows.push_back({cell ? 8u : 13u, 0, int16_t(row), 0x020B1E04, placing});
    }
    --placing;
    return out;
}

inline std::vector<Placement> rosterTabPlacements(uint32_t& placing) {
    std::vector<Placement> out{{0x07000400, 44, 47, 0x020B1DB0, placing}};
    for (placing = 0; placing < 2; ++placing)
        out.push_back({0x07000400, int16_t(placing ? 114 : 34), 44, 0x020B1DE0, placing});
    placing = 1;
    return out;
}
} // namespace spectrobes::team_list
