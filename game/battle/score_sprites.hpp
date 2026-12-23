// The pictures of the score after a course of battles (Seq_BtlScore in overlay 8). What they show
// is counted in course_score.hpp.
#pragma once

#include <algorithm>

#include "../console/screen_host.hpp"

namespace spectrobes::battle {

// Its data at work+0x11BA4.
struct ScoreScreen {
    // Which parts show: the panel, a bit for each line of the score, and the total.
    enum Flags : uint16_t { panel = 1, layers = 2, time = 4, dealt = 8, completion = 16, taken = 32, fallen = 64,
                            defeat = 128, total = 256 };
    uint16_t flags = 0;                       // +0
    uint16_t column = 0;                      // +2, how many markers stand
    uint8_t course = 0;                       // +10
    uint8_t reached = 0, size = 0;            // +11, +12, the layer the figure is at and the last
    uint16_t bestLayers = 0;                  // +14
    uint32_t bestScore = 0;                   // +16
    uint16_t x = 0, y = 0;                    // +20
    uint16_t climbed = 0;                     // +24, of 80 steps
    uint8_t layersWon = 0, minutes = 0, seconds = 0;   // +30, +32, +34
    uint32_t damageDealt = 0, damageTaken = 0;         // +36, +44
    uint8_t fallenCount = 0;                  // +52
    uint16_t layerPoints = 0, timePoints = 0;          // +56, +60
    uint32_t dealtPoints = 0, takenPoints = 0;         // +64, +72
    uint16_t fallenPoints = 0, defeatPoints = 0, completionPoints = 0;  // +80, +84, +88
    uint32_t sum = 0;                         // +92
    uint32_t placing = 0;                     // +100
};

struct ScoreHost {
    screens::ScreenHost screen;
    // The reward for a course: whether it was taken before (02013AC0's flag at save+0x1554), then
    // the item 61 with its flag, up to 99 (02022D04, save+0x1504 and +0x1544).
    std::function<bool(uint16_t item)> rewarded;
    std::function<void(uint16_t item)> reward;
    std::function<void()> consolation;
    // 0201E184: the names of the courses, a picture of the localized pack.
    std::function<uint32_t()> titles;
};

namespace score {
using screens::Parts;
using screens::Placement;
using screens::ScreenHost;
using screens::Sprite;
using screens::Window;
using screens::digits;
using screens::lower;
using screens::upper;

// 020A8A4C
inline constexpr Placement placements[] = {
    {Placement::sprite, upper, 192, 32, 0x020B2C08}, {Placement::sprite, upper, 176, 56, 0x020B2C20},
    {Placement::sprite, upper, 52, 88, 0x020B2C44}, {Placement::sprite, upper, 8, 177, 0x020B2C50},
    {Placement::window, 4, 0, 800, 0x020B2CF8}, {Placement::sprite, lower, 0, 144, 0x020B2C14},
    {Placement::sprite, lower, 168, 164, 0x020B2C38}, {Placement::tiles, 19, 17, 4, 0x020B2C68},
    {Placement::tiles, 19, 16, 6, 0x020B2C80}, {Placement::tiles, 19, 15, 8, 0x020B2C98},
    {Placement::tiles, 19, 24, 10, 0x020B2CD4}, {Placement::tiles, 19, 16, 13, 0x020B2CEC},
    {Placement::tiles, 19, 19, 15, 0x020B2BFC}, {Placement::tiles, 19, 23, 17, 0x020B2C5C},
};

// A line of the score: two rows of tiles, whose lower one holds only the feet of the units.
template <std::size_t N>
struct Line {
    std::array<uint16_t, N> tiles{};
    uint16_t base;  // 0xA300 for what counts, 0xB300 for what is taken off

    explicit Line(uint16_t base) : base(base) {}
    template <std::size_t Count>
    void number(unsigned at, uint32_t value) {
        for (auto digit : digits<Count>(value)) tiles[at++] = digit == 10 ? 0 : uint16_t(base + 1 + digit);
    }
    // A unit and its foot half the rectangle further on.
    void unit(unsigned at, uint16_t tile) {
        tiles[at] = uint16_t(base + tile);
        tiles[at + N / 2] = uint16_t(base + tile + 0x20);
    }
    void minus(unsigned at) { tiles[at] = uint16_t(base + 0x0D); }
};

inline void layerLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<26> line(0xA300);
    if (r.flags & ScoreScreen::layers) {
        line.number<2>(0, r.layersWon);
        for (unsigned i = 0; i < 3; ++i) line.unit(2 + i, uint16_t(0x23 + i));
        line.number<4>(8, r.layerPoints);
        line.unit(12, 0x20);
    }
    screens::showTiles(w, line.tiles, host);
}
inline void timeLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<28> line(0xA300);
    if (r.flags & ScoreScreen::time) {
        line.number<2>(0, r.minutes), line.unit(2, 0x21);
        line.number<2>(3, r.seconds), line.unit(5, 0x22);
        line.number<5>(8, r.timePoints), line.unit(13, 0x20);
    }
    screens::showTiles(w, line.tiles, host);
}
inline void dealtLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<30> line(0xA300);
    if (r.flags & ScoreScreen::dealt) {
        line.number<6>(0, r.damageDealt), line.unit(6, 0x20);
        line.number<5>(9, r.dealtPoints), line.unit(14, 0x20);
    }
    screens::showTiles(w, line.tiles, host);
}
inline void completionLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<12> line(0xA300);
    if (r.flags & ScoreScreen::completion) line.number<5>(0, r.completionPoints), line.unit(5, 0x20);
    screens::showTiles(w, line.tiles, host);
}
inline void takenLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<28> line(0xB300);
    if (r.flags & ScoreScreen::taken) {
        line.number<5>(0, r.damageTaken), line.unit(5, 0x20);
        line.minus(7), line.number<5>(8, r.takenPoints), line.unit(13, 0x20);
    }
    screens::showTiles(w, line.tiles, host);
}
inline void fallenLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<22> line(0xB300);
    if (r.flags & ScoreScreen::fallen) {
        line.number<1>(1, r.fallenCount);
        line.minus(4), line.number<4>(6, r.fallenPoints), line.unit(10, 0x20);
    }
    screens::showTiles(w, line.tiles, host);
}
inline void defeatLine(Window& w, const ScoreScreen& r, const ScreenHost& host) {
    Line<14> line(0xB300);
    if (r.flags & ScoreScreen::defeat) {
        line.minus(0), line.number<5>(1, r.defeatPoints), line.unit(6, 0x20);
    }
    screens::showTiles(w, line.tiles, host);
}

// A number made of sprites. A blank digit is the empty tile 0x1F.
template <std::size_t Count>
void number(Sprite& s, uint32_t value, uint16_t first, unsigned step, bool hidden, const ScreenHost& host) {
    Parts<Count> parts;
    unsigned x = 0;
    for (auto digit : digits<Count>(value)) {
        if (hidden || digit == 10) parts.add({0, uint16_t(x), 0x1F});
        else parts.add({0x8000, uint16_t(x), uint16_t(first + digit)});
        x += step;
    }
    parts.draw(s, host);
}

// 020A748C: two digits of 16 by 32.
inline void size(Sprite& s, const ScoreScreen& r, const ScreenHost& host) {
    Parts<2> parts;
    uint16_t x = 0;
    for (auto digit : digits<2>(r.size)) {
        if (digit == 10) parts.add({0, x, 0x1F});
        else parts.add({0x8000, uint16_t(0x8000 | x), uint16_t(0x400 + 2 * digit)});
        x = 16;
    }
    parts.draw(s, host);
}

// 020A7348 and 020A7320: the layer reached over the last one, along the course.
inline void layers(Sprite& s, const ScoreScreen& r, const ScreenHost& host) {
    constexpr uint16_t tiles[] = {0x124, 0x125, 0x126, 0x127, 0x128, 0x144, 0x145, 0x146, 0x147, 0x148, 0x1F};
    const auto reached = digits<2>(r.reached), last = digits<2>(r.size);
    Parts<4> parts;
    parts.add({0, 0, tiles[reached[0]]}), parts.add({0, 4, tiles[reached[1]]});
    parts.add({0, 15, tiles[last[0]]}), parts.add({0, 19, tiles[last[1]]});
    parts.draw(s, host);
    s.x = (std::min<int>(r.column, 9) * 24 + 8) << 16;
}

// Where the path ends: 24 pixels a marker, and a third of them for each part of eight steps.
inline uint16_t pathEnd(const ScoreScreen& r) {
    const unsigned step = r.climbed % 8, part = step < 3 ? 0 : step < 5 ? 1 : 2;
    return std::min<uint16_t>(uint16_t(r.column * 24 + 8 + 8 * part), 240);
}

// 020A7040: the path rises by a tile for each marker, up to ten. Its colors run up it.
inline void path(Sprite& s, const ScoreScreen& r, const ScreenHost& host) {
    auto& shift = s.bytes48[1];
    auto& frames = s.bytes48[2];
    Parts<10> parts;
    for (unsigned i = 0; i < 10; ++i) {
        const bool stands = i < uint16_t(r.column + 1);
        parts.add({uint16_t(72 - 8 * i), 0, uint16_t(stands ? 0x10E0 + (shift + i) % 8 : 0x1F)});
    }
    parts.draw(s, host);
    if (++frames >= 4) {
        frames = 0;
        if (++shift >= 8) shift = 0;
    }
    s.x = pathEnd(r) << 16;
}

// 020A6EF4: the end of the path, in the picture that rises with it.
inline void pathTop(Sprite& s, const ScoreScreen& r) {
    s.x = pathEnd(r) << 16;
    s.y = std::max<uint16_t>(uint16_t(160 - 8 * r.column), 88) << 16;
}
} // namespace score

inline bool runScoreSprite(uint32_t callback, sprites::Sprite& s, const ScoreScreen& r, const ScoreHost& host) {
    using namespace score;
    const auto& screen = host.screen;
    const auto place = [&] { s.bytes48[0] = uint8_t(r.placing); };
    const auto create = [&](unsigned bytes, uint32_t tag) {
        place();
        s.cell = s.buffer = screen.buffer(bytes, tag);
    };
    const auto best = [&] { number<2>(s, r.bestLayers, 0x480, 8, false, screen); };
    const auto bestScore = [&] { number<6>(s, r.bestScore, 0x480, 8, false, screen); };
    const auto total = [&] { number<6>(s, r.sum, 0x400, 8, !(r.flags & ScoreScreen::total), screen); };
    const auto figure = [&] { s.x = (r.x - 3) * 65536, s.y = (r.y - 3) * 65536; };
    const auto flag = [&] { s.x = (std::min<int>(r.column, 9) * 24 + 4) << 16; };
    switch (callback) {
    case 0x020A7674: create(14, 0x020B31F0), best(); return true;
    case 0x020A765C: best(); return true;
    case 0x020A7554: create(38, 0x020B31E0), bestScore(); return true;
    case 0x020A753C: bestScore(); return true;
    case 0x020A6A24: create(38, 0x020B3188), total(); return true;
    case 0x020A6A08: total(); return true;
    case 0x020A7418: create(14, 0x020B31D0), size(s, r, screen); return true;
    case 0x020A7414: case 0x020A7500: return true;
    case 0x020A729C: create(26, 0x020B31C0), layers(s, r, screen); return true;
    case 0x020A7268: layers(s, r, screen); return true;
    // The panel of the score.
    case 0x020A6BB0: s.cell = r.flags & ScoreScreen::panel ? 0x020B1AAC : 0; return true;
    case 0x020A6BD4: s.cell = 0; return true;
    // The markers. The last one fills up in eight steps.
    case 0x020A722C: place(), s.cell = screen.entry(0x020B2D48, 0); return true;
    case 0x020A71E8:
        s.cell = screen.entry(0x020B2D48, r.climbed >= (s.bytes48[0] + 1) * 8 ? 8 : r.climbed % 8);
        return true;
    case 0x020A6FAC:
        create(62, 0x020B31B0);
        s.bytes48[1] = s.bytes48[2] = 0;
        path(s, r, screen);
        return true;
    case 0x020A6F8C: path(s, r, screen); return true;
    case 0x020A6EB8: place(), pathTop(s, r); return true;
    case 0x020A6E9C: pathTop(s, r); return true;
    case 0x020A6E30: place(), flag(), s.cell = 0x020B1658; return true;
    case 0x020A6E18: flag(); return true;
    case 0x020A6DC0: place(), figure(); return true;
    case 0x020A6DA4: figure(); return true;
    // The stamp of a new best result.
    case 0x020A7504: place(), screen.sound(0, 47); return true;
    default: return false;
    }
}

inline bool runScoreWindow(uint32_t callback, sprites::Window& w, ScoreScreen& r, const ScoreHost& host) {
    using namespace score;
    struct Entry {
        uint32_t setup, frame, tag;
        unsigned bytes;
        void (*draw)(Window&, const ScoreScreen&, const ScreenHost&);
    };
    constexpr Entry lines[] = {
        {0x020A686C, 0x020A6850, 0x020B3174, 52, layerLine},  {0x020A6688, 0x020A6668, 0x020B3160, 56, timeLine},
        {0x020A64BC, 0x020A64A0, 0x020B3148, 60, dealtLine},  {0x020A6370, 0x020A6358, 0x020B3134, 24, completionLine},
        {0x020A61B0, 0x020A6194, 0x020B311C, 56, takenLine},  {0x020A604C, 0x020A6030, 0x020B3104, 44, fallenLine},
        {0x020A5EF4, 0x020A5EDC, 0x020B30EC, 28, defeatLine}};
    const auto& screen = host.screen;
    for (const auto& line : lines) {
        if (callback != line.setup && callback != line.frame) continue;
        if (callback == line.setup) {
            w.field2C = screen.buffer(line.bytes, line.tag);
            w.bytes40[0] = uint8_t(r.placing);
        }
        line.draw(w, r, screen);
        return true;
    }
    switch (callback) {
    case 0x020A6CB8: case 0x020A6BF8: case 0x020A5CA4: case 0x020A5B54: case 0x020A5BFC: return true;
    // The name of the course, three rows of 14 tiles from the picture of all names.
    case 0x020A6CBC: {
        constexpr uint16_t names[] = {0x1C0, 0, 0xDC0, 0xC00, 0x1800, 0x19C0, 0x2400};
        w.bytes40[0] = uint8_t(r.placing);
        w.size = 0;
        w.field2C = host.titles();
        screen.wait();
        for (unsigned row = 0; row < 3; ++row)
            screen.upload(w.field2C + names[r.course] + 1024 * row, w.target + 1024 * row, 448);
        return true;
    }
    // The labels along the course, five words of the table 020B2E1C each: the frame, the place and the tiles.
    case 0x020A6BFC:
        w.field2C = screen.buffer(6, 0x020B319C);
        w.bytes40[0] = uint8_t(r.placing);
        screens::showTiles(w, 0x020B2E1C + 12 * w.bytes40[0] + 6, 3, screen);
        return true;
    // The two titles of the total.
    case 0x020A5B58:
        w.field2C = screen.buffer(6, 0x020B30B0);
        screens::showTiles(w, 0x020B1620, 3, screen);
        return true;
    case 0x020A5C00:
        w.field2C = screen.buffer(36, 0x020B30C4);
        screens::showTiles(w, 0x020B19E8, 18, screen);
        return true;
    // The reward for all layers of a course after the first: its own item once, then a mineral.
    case 0x020A5CA8: {
        w.size = 0;
        w.field2C = screen.buffer(6144, 0x020B30D8);
        screen.font(2), screen.ink(0, 2);
        const auto item = uint16_t(r.course + 55);
        if (r.course && !host.rewarded(item)) {
            screen.insertItem(item, 2);
            screen.message(w.field2C, 0x404, {0, 32, 6, 0, 4});
            host.reward(item);
        } else {
            screen.message(w.field2C, 0x405, {0, 32, 6, 0, 4});
            host.consolation();
        }
        screen.queue(w.field2C, w.target, 6144);
        r.flags |= ScoreScreen::panel;
        screen.sound(0, 49);
        return true;
    }
    default: return false;
    }
}

} // namespace spectrobes::battle
