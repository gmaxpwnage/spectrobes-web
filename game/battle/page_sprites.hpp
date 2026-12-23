// The sprites that build the pages of Seq_TeamSelMB (overlay 7): the
// placements of 020D46F4 and the callbacks of the templates it places, which
// the other screens of overlay 7 share. Each template at 020E8F30 to
// 020E9110 is 12 bytes: the callback that sets a sprite up, the one that
// runs it every frame and its picture data.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "../save/species.hpp"
#include "team_list.hpp"

namespace spectrobes::team_list {

// The fields of a sprite (from the library at 0201CFF4) that the callbacks use.
struct PageSprite {
    uint32_t update = 0;              // +4, the callback run every frame
    uint32_t animation = 0;           // +8
    uint32_t cell = 0;                // +0x10, the picture shown (0 hides it)
    int32_t x = 0, y = 0;             // +0x14, +0x18, in 1/65536 pixels
    uint16_t restart = 0;             // +36, 1 restarts the animation
    int32_t savedX = 0;               // +0x38
    uint32_t buffer = 0;              // +0x30, an icon's own picture
    std::array<uint16_t, 4> words{};  // +64 to +70: numbers shown, or a place and where it heads
    uint8_t counter = 0, slot = 0;    // +0x48, +0x49
    uint8_t place = 0;                // +0x4A, the place an icon shows
};

struct PageGraphics {
    std::function<uint32_t(unsigned bytes, uint32_t tag)> allocate;
    std::function<void(uint32_t buffer, unsigned bytes, bool dma)> clear;
    std::function<void(unsigned)> font;
    std::function<void(unsigned, unsigned)> ink;
    std::function<void()> wait;
    std::function<uint32_t(unsigned row)> description; // 02023714 from row +64 and +66
    std::function<void(uint32_t buffer, uint32_t text, unsigned columns, unsigned rows, unsigned x)> drawText;
    std::function<void(uint32_t text)> releaseText;
    std::function<void(uint32_t buffer, uint32_t target, unsigned bytes, bool immediate)> upload;
    std::function<void(uint32_t buffer, const std::array<uint16_t, 13>&)> picture;
    std::function<void(uint16_t species, unsigned tile, bool initial)> iconTiles;
    std::function<int8_t(unsigned row, unsigned axis)> bonus;
    std::function<void(uint32_t buffer, bool initial, const std::array<uint16_t, 24>& parts)> chart;
};

struct PageHost {
    // The halfword at +78 of the species table's row (80-byte rows from the list's +0x468).
    std::function<uint16_t(unsigned row)> attributes;
    std::function<uint16_t(uint16_t)> random;  // 02007A88, below a limit
    std::function<void(unsigned)> sound;       // 0202752C(1, 0, sound)
    std::function<void(uint32_t)> startTask;   // 02010A54(task, work, 0)
    // 02007020 (26 bytes from the heap at 020844F4), 02006E08 with the tag,
    // 02042520 and 02042538 with the palette: a new icon picture.
    std::function<uint32_t(uint32_t tag, uint32_t palette)> newIcon;
    // 020D0848(picture, record +0, record +2, list +0x468, 11): draws a Spectrobe's icon.
    std::function<void(uint32_t, uint16_t, uint16_t, uint32_t)> icon;
    std::function<int32_t()> linkLevel;  // 0204CA74, the link's signal
    PageGraphics graphics{};
};

// The input the buttons read: the pen at 02089BD4, the keys held
// (02089B70+10) and pressed this frame (+14), and the kind of play at
// work+0x12A78 (2 a link).
struct PageInput {
    Pen pen{};
    uint16_t pressed = 0;
    uint16_t held = 0;
    uint32_t play = 0;
};

// The records the list's places, its record on show and its storage refer to.
using Records = std::vector<Record>;

namespace pages {
// 020E91F4: the picture of each element of a Spectrobe. The first ten are
// the table; the last six are the words that follow it, which an element
// above 9 reads in 020D1950.
constexpr std::array<uint32_t, 16> elementCells{0x020E01C4, 0x020E0334, 0x020E0224, 0x020E0254, 0x020E01F4, 0x020E0234,
                                                0x020E0204, 0x020E0244, 0x020E0214, 0x020E0284, 0x078B, 0x0787,
                                                0x0785, 0x078C, 0x0788, 0x0786};
// 020E04C8: where the cursor of page 0 sits for each place (the seventh
// pair is what follows the table).
constexpr std::array<std::array<int16_t, 2>, 7> cursorPlaces{
    {{32, 127}, {86, 128}, {140, 128}, {176, 96}, {212, 128}, {176, 162}, {30, -32768}}};
constexpr std::array<uint32_t, 3> pageOneMarks{0x020E087C, 0x020E11FC, 0x020E0E60};              // 020E8FA8
constexpr std::array<uint32_t, 4> pageZeroMarks{0x020E089C, 0x020E08BC, 0x020E08FC, 0x020E0924}; // 020E9144
// 020E91A4: the palette of each place's icon.
constexpr std::array<uint32_t, 6> iconPalettes{0x020E06B8, 0x020E06D4, 0x020E06F0, 0x020E070C, 0x020E0728, 0x020E0744};
// 020E90D4: the mark of each kind of place under the dragged icon. Kinds 3
// to 5 read on into the template at 020E90E0.
constexpr std::array<uint32_t, 6> dragMarks{0x020E0BDC, 0x020E0C14, 0x020E0C4C, 0x020D3C1C, 0x020D3BF8, 0x020DFFE8};
// 020E90B0 and 020E9128: the pictures of the picked place's mark and of
// the cursor's, by the kind of place.
constexpr std::array<uint32_t, 3> pickedMarks{0x020E1980, 0x020E1A48, 0x020E1B10};
constexpr std::array<uint32_t, 3> cursorMarks{0x020E191C, 0x020E19E4, 0x020E1AAC};
// 020E9154: the signal's picture by its level.
constexpr std::array<uint32_t, 4> signalCells{0x020DFFF8, 0x020E00F8, 0x020E0008, 0x020E00A0};
// 020E8EB4: what the first status sprite plays by the page shown (pages 2
// and 3 read on past the pair).
constexpr std::array<uint32_t, 4> statusLooks{0x020E0D64, 0x020E0DA0, 0x077C, 0x077D};
// 020E8EEC: the two looks of the partner marks; a third or fourth place
// reads on into the template at 020E8EF4.
constexpr std::array<uint32_t, 4> pairLooks{0x020E12AC, 0x020E1304, 0x020D5154, 0x020D511C};
// Pairs of frame callbacks a sprite toggles between, and their animations.
constexpr std::array<uint32_t, 2> seventhIcon{0x020D4C40, 0x020D4BE0};  // 020E8E94
constexpr std::array<uint32_t, 2> teamIcon{0x020D4E0C, 0x020D4DF0};     // 020E8E9C
constexpr std::array<uint32_t, 2> pageButton{0x020D52C0, 0x020D5218};   // 020E8EA4
constexpr std::array<uint32_t, 2> sortButton{0x020D5524, 0x020D5438};   // 020E8ECC
constexpr std::array<uint32_t, 2> pageButtonLooks{0x020E0C84, 0x020E0CBC};  // 020E8EDC
constexpr std::array<uint32_t, 2> sortButtonLooks{0x020E10B8, 0x020E106C};  // 020E8EE4

// 020D0BC8: the pen within a box, its edges included.
inline bool within(const Pen& pen, int left, int top, int16_t width, int16_t height) {
    return pen.x >= left && pen.x <= left + width && pen.y >= top && pen.y <= top + height;
}

inline unsigned entryAt(const List& list, unsigned place) { return place < 7 ? list.entries[place] : list.shown; }

// 020D07D0: the first stored Spectrobe whose number is `number`, or 0xFFFF.
inline uint16_t findStored(const List& list, const Records& pool, uint16_t number) {
    for (unsigned i = 0; i < 256; ++i) {
        const Record& r = pool[list.stored[i]];
        if (halfword(r, 0) && halfword(r, 28) == number) return uint16_t(i);
    }
    return 0xFFFF;
}

constexpr int32_t offScreen = 300 << 16;

// The slide in from 160 pixels to the right, 8 a frame over 20 frames.
inline void startSlide(PageSprite& s) {
    s.counter = 0, s.savedX = s.x;
    s.x = int32_t(uint32_t(s.x) + (160u << 16));
}

inline bool slide(PageSprite& s, uint32_t then) {
    if (++s.counter < 20) {
        s.x = int32_t(uint32_t(s.x) - (8u << 16));
        return false;
    }
    s.x = s.savedX, s.update = then;
    return true;
}

// The icons slide out over 20 frames (0xCCCCC a frame) and back in.
inline void slideOut(PageSprite& s, const List& list, uint32_t then, int16_t hiddenOn) {
    if (++s.counter < 20) {
        s.x = int32_t(uint32_t(s.x) - 0xCCCCCu);
        return;
    }
    s.counter = 0;
    s.x = int32_t(uint32_t(s.savedX) - 0x1000000u);
    s.update = then;
    s.cell = list.next == hiddenOn ? 0 : s.buffer;
}

inline void slideIn(PageSprite& s, const std::array<uint32_t, 2>& next) {
    if (++s.counter < 20) {
        s.x = int32_t(uint32_t(s.x) + 0xCCCCCu);
        return;
    }
    s.counter = 0, s.x = s.savedX;
    s.slot = uint8_t(1 - s.slot);
    s.update = next[s.slot];
}

// 020D0818: a halfword halves its way to a target, rounding up on the way up.
inline void approach(uint16_t& at, uint16_t target) {
    if (at >= target) at = uint16_t((at + target) >> 1);
    else at = uint16_t(at + (uint32_t(target - at + 1) << 15 >> 16));
}

inline void show(PageSprite& s, uint32_t animation) { s.restart = 1, s.animation = animation; }
inline void hide(PageSprite& s, uint32_t animation) { s.cell = 0, show(s, animation); }

inline uint16_t number(const Record& r) { return halfword(r, 0); }

// 020D17E0 combines four parts. The empty part has zero attributes.
inline std::array<uint16_t, 13> statusPicture(unsigned bits,
                                              const std::array<uint16_t, 4>& tiles = {0x309D, 0x305D, 0x309B, 0x305B}) {
    constexpr uint16_t x[] = {17, 17, 0, 34}, y[] = {32, 0, 16, 16};
    std::array<uint16_t, 13> result{4};
    for (unsigned i = 0; i < 4; ++i) {
        const bool present = (bits & (16u >> i)) != 0;
        result[i * 3 + 1] = y[i];
        result[i * 3 + 2] = uint16_t(x[i] | (present ? 0x4000 : 0));
        result[i * 3 + 3] = present ? tiles[i] : 0;
    }
    return result;
}

// The first column follows the chosen record, the second is only shown
// on the two-column page while nothing is picked.
inline uint8_t primarySlot(const List& list) {
    return list.flags & 9 ? 7 : list.next == 0 ? 0 : 6;
}

// Each bonus is clamped to two steps and drawn as a pair of parts, one of them empty.
inline std::array<uint16_t, 24> chartParts(std::array<int8_t, 4>& bonuses, unsigned left = 0) {
    std::array<uint16_t, 24> parts{};
    for (unsigned i = 0; i < 4; ++i) {
        auto& v = bonuses[i];
        v = v < -2 ? -2 : v > 2 ? 2 : v;
        for (unsigned j = 0; j < 2; ++j) {
            const int amount = j ? -v : v;
            const unsigned at = i * 6 + j * 3;
            parts[at] = uint16_t(20 * j);
            parts[at + 1] = uint16_t((left + i * 16) | (j && amount > 0 ? 0x2000 : 0));
            parts[at + 2] = amount > 0 ? uint16_t(0x2001 + amount) : 0;
        }
    }
    return parts;
}

// 020D0D1C and 020D0DC4 accumulate in signed bytes before clamping.
// 020D1F1C writes the count at setup. 020D1D18 replaces just the parts.
inline void statusChart(PageSprite& s, List& list, const Records& pool, const PageGraphics& g, bool initial) {
    const bool picked = !initial && (list.flags & 9);
    if (initial) {
        s.buffer = g.allocate(50, 0x020E92DC);
        g.clear(s.buffer, 50, false);
    } else if (list.next == 1) {
        s.cell = 0;
        return;
    }
    bool refresh = initial || picked || s.x == (188 << 16);
    for (unsigned i = 0; i < 4; ++i)
        if (s.words[i] != halfword(pool[list.entries[i + 2]], 28)) refresh = true;
    if (refresh) {
        list.bonuses.fill(0);
        for (unsigned j = 0; j < (picked ? 1u : 4u); ++j) {
            const auto id = number(pool[picked ? list.shown : list.entries[j + 2]]);
            if (!id) continue;
            for (unsigned i = 0; i < 4; ++i)
                list.bonuses[i] = int8_t(list.bonuses[i] + g.bonus(speciesTableRow(id), i));
        }
        g.chart(s.buffer, initial, chartParts(list.bonuses));
    }
    // The cached species are compared with the individual serials on update.
    if (!picked)
        for (unsigned i = 0; i < 4; ++i) s.words[i] = number(pool[list.entries[i + 2]]);
    if (!initial) {
        s.x = (picked ? 188 : 100) << 16;
        s.y = 74 << 16;
    }
    s.cell = s.buffer;
}

inline bool statusSprite(uint32_t callback, PageSprite& s, List& list, const Records& pool,
                         const PageInput& input, const PageHost& host) {
    const auto& g = host.graphics;
    auto record = [&](unsigned slot) -> const Record& { return pool[entryAt(list, slot)]; };
    const auto species = [&](unsigned slot) { return number(record(slot)); };
    const auto attributes = [&](unsigned slot) { return host.attributes(speciesTableRow(species(slot))); };
    const auto category = [&](unsigned slot) {
        constexpr uint32_t cells[] = {0x020E0050, 0x020E00E0, 0x020E0080, 0x020E00E8,
                                      0x020E0060, 0x020E00F0, 0x020E0030, 0x020E0078};
        s.cell = cells[species(slot) ? attributes(slot) & 7 : 4];
    };
    switch (callback) {
    case 0x020D13E8: case 0x020D14F0: {
        const bool initial = callback == 0x020D14F0;
        if (initial) {
            s.counter = 7;
            s.buffer = g.allocate(6144, 0x020E92BC);
        } else {
            if (list.next == 1) return true;
            s.cell = (list.flags & 9) && (input.held & 0x300) && species(7) ? 0x020E03D4 : 0;
        }
        const uint16_t id = species(s.counter);
        if (initial || s.words[0] != id) {
            g.clear(s.buffer, 6144, !initial);
            if (initial) { g.font(2); g.ink(0, 2); }
            // 020D15E0 draws the species description into a 24 by 8 tile area.
            if (id > 100) {
                const auto text = g.description(speciesTableRow(id));
                g.drawText(s.buffer, text, 24, 8, 16);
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
    case 0x020D1688: case 0x020D173C: {
        const bool initial = callback == 0x020D173C;
        if (initial) {
            s.buffer = g.allocate(26, 0x020E92D0);
            g.clear(s.buffer, 26, false);
            s.slot = 6;
        } else {
            if (!list.next) { s.cell = 0; return true; }
            s.slot = list.flags & 9 ? 7 : 6;
            s.x = 200 << 16;
            s.y = 40 << 16;
        }
        const auto id = species(s.slot);
        if (initial || s.words[0] != id) g.picture(s.buffer, statusPicture(attributes(s.slot) >> 11));
        s.words[0] = id;
        s.cell = s.buffer;
        return true;
    }
    case 0x020D1B98: case 0x020D1C74:
        statusChart(s, list, pool, g, callback == 0x020D1C74);
        return true;
    case 0x020D21F0: // 020D2244 selects a picture by the low three attribute bits.
        s.slot = s.counter = uint8_t(list.placing);
        category(s.slot);
        s.words[0] = species(s.slot);
        return true;
    case 0x020D23F8:
        s.slot = s.counter = uint8_t(list.placing);
        s.buffer = host.newIcon(0x020E92EC, s.counter ? 0x020E0584 : 0x020E05D8);
        break;
    case 0x020D2128: case 0x020D22B4:
        if (!s.counter) s.slot = primarySlot(list);
        else {
            if (list.next) { s.cell = 0; return true; }
            s.slot = 1;
            if (list.flags & 9) { s.cell = 0; return true; }
            if (callback == 0x020D2128) category(s.counter);
            else s.cell = species(1) ? s.buffer : 0;
        }
        if (callback == 0x020D2128) {
            if (s.words[0] != species(s.slot)) category(s.slot);
            s.words[0] = species(s.slot);
            return true;
        }
        break;
    default: return false;
    }
    const auto& r = record(s.slot);
    const auto serial = halfword(r, 28);
    const bool initial = callback == 0x020D23F8;
    if (initial || serial != s.words[1]) {
        s.cell = 0;
        if (number(r)) {
            g.iconTiles(number(r), 288 + 16 * s.counter, initial);
            host.icon(s.buffer, number(r), halfword(r, 2), list.icons);
            s.cell = s.buffer;
        }
    }
    s.words[1] = serial;
    return true;
}

inline uint32_t elementCell(uint16_t species, const PageHost& host) {
    return elementCells[(host.attributes(speciesTableRow(species)) >> 7) & 15];
}

// 020D3D20 and its copies: the sprite stands at the place in words 0 and 1.
inline void standAtPlace(PageSprite& s) {
    s.x = int32_t(uint32_t(s.words[0]) << 16), s.y = int32_t(uint32_t(s.words[1]) << 16);
}

inline bool heading(const PageSprite& s) { return s.words[0] != s.words[2] || s.words[1] != s.words[3]; }

inline void stepToPlace(PageSprite& s) {
    approach(s.words[0], s.words[2]);
    approach(s.words[1], s.words[3]);
}
} // namespace pages

// One placement of 020D46F4: the sprite list (work+0x11B7C), which screen's
// sprites (0x07000000 upper, 0x07000400 lower), where, the template, and
// the list's +0x46C when it was placed.
struct Placement {
    uint32_t screen;
    int16_t x, y;
    uint32_t sprite;
    uint32_t placing;
};

// The placements of a whole screen: sprites, tile rectangles (0201BF34) and
// windows (0201C868). The last two keep their layer in `screen`.
struct ScreenPlacements {
    std::vector<Placement> sprites, tiles, windows;
};

// 020CF75C: the status display of Seq_TeamSelMB on the upper screen. The
// second column has +0x46C at 1. A call of 02022638(0, 0, 4, 1, 12) follows.
inline ScreenPlacements statusPlacements(uint32_t& placing) {
    ScreenPlacements out;
    const auto sprite = [&](int x, int y, uint32_t at) {
        out.sprites.push_back({0x07000000, int16_t(x), int16_t(y), at, placing});
    };
    const auto tiles = [&](int x, int y, uint32_t at) {
        out.tiles.push_back({15, int16_t(x), int16_t(y), at, placing});
    };
    const auto window = [&](int row, uint32_t at) { out.windows.push_back({5, 0, int16_t(row), at, placing}); };
    sprite(16, 132, 0x020E8F00);  // the description and the panel behind it
    sprite(0, 128, 0x020E9104);
    sprite(212, 16, 0x020E8FCC);
    placing = 0;
    sprite(28, 28, 0x020E8FE4);
    for (placing = 0; placing < 2; ++placing) {
        sprite(placing ? 212 : 12, 12, 0x020E9044);  // the icon and the category of each column
        sprite(placing ? 150 : 90, 28, 0x020E8F9C);
    }
    placing = 1;
    sprite(96, 74, 0x020E9014);   // the bonuses
    sprite(96, 104, 0x020E902C);
    sprite(200, 40, 0x020E8F54);  // the seventh place's element
    for (placing = 0; placing < 2; ++placing) {      // partners
        sprite(128, 152, 0x020E9050);
        sprite(placing ? 222 : 18, 164, 0x020E8FB4);
    }
    placing = 1;
    sprite(240, 176, 0x020E90C8);  // the signal
    for (placing = 0; placing < 2; ++placing) {      // health, attack, defense and level
        tiles(placing ? 24 : 1, 12, 0x020E90EC);
        tiles(placing ? 26 : 3, 15, 0x020E8F3C);
        tiles(placing ? 26 : 3, 18, 0x020E8F24);
        tiles(placing ? 23 : 8, 4, 0x020E8F78);
    }
    placing = 1;
    tiles(26, 15, 0x020E8F18);
    tiles(26, 18, 0x020E8F60);
    for (placing = 0; placing < 2; ++placing) {      // name, species, partner and part
        window(placing ? 41 : 13, 0x020E9008);
        window(placing ? 47 : 19, 0x020E90A4);
        window(placing ? 63 : 35, 0x020E8F0C);
        window(placing ? 55 : 27, 0x020E8F6C);
    }
    placing = 1;
    return out;
}

// 020D46F4: the sprites of page 0 (the team) or page 1 (the seventh place).
inline std::vector<Placement> pagePlacements(int page, List& list) {
    std::vector<Placement> out;
    const auto place = [&](uint32_t screen, int16_t x, int16_t y, uint32_t sprite) {
        out.push_back({screen, x, y, sprite, list.placing});
    };
    if (page == 0) {
        place(0x07000000, 96, 104, 0x020E902C);  // the team's numbers
        place(0x07000400, 32, 128, 0x020E8F30);  // the cursor
        list.placing = 0;
        place(0x07000400, 32, 127, 0x020E8F90);
        place(0x07000400, 86, 128, 0x020E8F90);
        list.placing = 1;
        for (auto [x, y] : {std::array<int16_t, 2>{140, 128}, {176, 96}, {212, 128}, {176, 162}})
            place(0x07000400, x, y, 0x020E8F90);
        list.placing = 2;
        place(0x07000400, 6, 84, 0x020E8F90);
        list.placing = 3;
        place(0x07000400, 70, 158, 0x020E8F90);
    } else if (page == 1) {
        place(0x07000000, 219, 8, 0x020E90BC);   // the element of the seventh place
        place(0x07000000, 231, 25, 0x020E90F8);
        place(0x07000400, 120, 128, 0x020E8F48); // the arrow
        list.placing = 0;
        place(0x07000400, 120, 128, 0x020E8FC0);
        list.placing = 1;
        place(0x07000400, 120, 128, 0x020E8FC0);
        list.placing = 2;
        place(0x07000400, 158, 170, 0x020E8FC0);
    }
    return out;
}

// 020CFD00: the sprites of the team screen when it starts, on the lower
// screen: the buttons, the page switch, an icon for each of places 0 to 5
// and one for the seventh place.
inline std::vector<Placement> teamPlacements(List& list) {
    std::vector<Placement> out;
    const auto place = [&](int16_t x, int16_t y, uint32_t sprite) {
        out.push_back({0x07000400, x, y, sprite, list.placing});
    };
    place(188, 0, 0x020E8FD8);  // the page button
    place(88, 0, 0x020E9080);   // the sort button
    place(208, -7, 0x020E8EF4); // the done button
    place(80, 0, 0x020E8FF0);
    place(0, 0, 0x020E9074);    // the page switch (team_list.hpp)
    for (uint32_t i = 0; i < 6; ++i) {
        list.placing = i;
        place(places[i].x, places[i].y, 0x020E911C);
    }
    list.placing = 6;
    place(72, 44, 0x020E9098);
    return out;
}

// 020CFF2C: the sprites of the list when it opens, on the lower screen,
// then eight windows (0201C868 on work+0x11B94 with 13, 0, the row and the
// template 020E8F84, the list's +0x46C counting them) and two calls to 02022638(0, 0, 4, 2 or 3, 12), which
// stay with the host.
struct ListPlacements {
    std::vector<Placement> sprites;
    std::vector<Placement> windows;  // the row as y; each window sets +0x46C to its index
};

inline ListPlacements listPlacements(List& list) {
    ListPlacements out;
    const auto place = [&](int16_t x, int16_t y, uint32_t sprite) {
        out.sprites.push_back({0x07000400, x, y, sprite, list.placing});
    };
    place(56, 164, 0x020E908C);   // the row's arrow
    place(0, 144, 0x020E90E0);    // its picture
    place(120, 103, 0x020E905C);  // the list (team_list.hpp)
    place(0, 0, 0x020E9110);      // the mark of the picked place or the cursor's
    place(0, 0, 0x020E9068);      // the mark under a dragged icon
    place(256, 96, 0x020E9038);
    place(32, 128, 0x020E8F30);   // the cursor
    list.placing = 0;
    place(32, 127, 0x020E8F90);
    place(86, 128, 0x020E8F90);
    list.placing = 1;
    for (auto [x, y] : {std::array<int16_t, 2>{140, 128}, {176, 96}, {212, 128}, {176, 162}})
        place(x, y, 0x020E8F90);
    list.placing = 2;
    place(6, 84, 0x020E8F90);
    list.placing = 3;
    place(70, 158, 0x020E8F90);
    for (uint32_t i = 0; i < 8; ++i) {
        list.placing = i;
        out.windows.push_back({0, 0, int16_t(512 + 16 * i), 0x020E8F84, i});
    }
    return out;
}

// The callbacks, by their address in the cartridge. Returns false for an
// address it does not hold.
inline bool runPageSprite(uint32_t callback, PageSprite& s, List& list, const Records& pool,
                          const PageInput& input, const PageHost& host) {
    using namespace pages;
    const bool tapped = input.pen.flags & 4;
    // 020D5218 and 020D52C0: a tap on the page button (188, 0) turns the page.
    const auto pageButtonFrame = [&] {
        if (list.page == 2) {
            s.update = 0x020D51C0;
        } else if (tapped && within(input.pen, 188, 0, 16, 16)) {
            host.sound(2);
            list.page = 2;
            s.update = 0x020D51C0;
        }
    };
    // 020D5438 and 020D5524: the sort button at `left`.
    const auto sortButtonFrame = [&](int left, unsigned look) {
        const auto press = [&] {
            show(s, sortButtonLooks[look]);
            s.update = 0x020D5404;
            list.flags = 0;
        };
        if (list.page == 2) {
            press();
        } else if (tapped && within(input.pen, left, 0, 44, 16)) {
            host.sound(2);
            list.page = 2;
            press();
        }
    };
    // 020D1190: a sprite shows only while its place's Spectrobe is stored.
    const auto showIfStored = [&](unsigned place) {
        const Record& r = pool[entryAt(list, place)];
        s.x = number(r) && findStored(list, pool, halfword(r, 30)) != 0xFFFF ? s.savedX : offScreen;
    };
    switch (callback) {
    case 0x020D0F04: {  // the signal of a link
        const int32_t level = host.linkLevel();
        s.cell = signalCells[level > 3 ? 3 : level];
        return true;
    }
    case 0x020D0F2C:  // 020E90C8: the signal on a link, otherwise the library's own sprite
        if (input.play == 2) s.cell = signalCells[0], s.update = 0x020D0F04, s.animation = 0x0206EDF4;
        else s.cell = 0, s.update = 0x0201D2F4, s.animation = 0x020DFFB8;
        return true;
    case 0x020D0FBC:  // 020E8FE4: plays once when a place is picked (on page 1, the seventh)
        if (!(list.flags & 9)) {
            s.place = 0;
            return true;
        }
        if (list.next != 0 && list.shown != list.entries[6]) return true;
        if (s.place != 0) return true;
        s.place = 1;
        show(s, statusLooks[list.next]);
        return true;
    case 0x020D1050:  // its setup
        s.counter = uint8_t(list.placing), s.slot = s.counter;
        s.cell = 0, s.place = 0;
        return true;
    case 0x020D1090:  // 020E8FB4: shown while the place's Spectrobe is stored
        if (s.counter == 0) {
            s.slot = list.flags & 9 ? 7 : list.next == 0 ? 0 : 6;
        } else if (list.flags & 9 || list.next != 0) {
            s.x = offScreen;
            return true;
        } else {
            s.slot = 1;
        }
        showIfStored(s.slot);
        return true;
    case 0x020D1128:  // its setup
        s.counter = uint8_t(list.placing), s.slot = s.counter;
        s.animation = 0x020E0CF4;
        s.words[0] = halfword(pool[entryAt(list, s.counter)], 28);
        s.savedX = s.x;
        showIfStored(s.slot);
        return true;
    case 0x020D11E4: {  // 020E9050: shown while places 0 and 1 hold each other's partner
        if (list.next == 1 || list.flags & 9) {
            s.x = offScreen;
            return true;
        }
        const Record& own = pool[entryAt(list, s.slot)];
        const Record& other = pool[entryAt(list, uint8_t(1 - s.slot))];
        const uint16_t partner = halfword(own, 30);
        s.x = number(own) && number(other) && partner != 0xFFFF && partner == halfword(other, 28) ? s.savedX : offScreen;
        return true;
    }
    case 0x020D1280:  // its setup
        s.counter = uint8_t(list.placing), s.slot = s.counter == 0 ? 0 : 1;
        s.animation = pairLooks[s.counter];
        s.savedX = s.x;
        return true;
    case 0x020D12E0:  // 020E8FCC: shown while a place is picked and the record on show is there
        if (list.next == 1) return true;
        s.x = list.flags & 9 && number(pool[list.shown]) ? s.savedX : offScreen;
        return true;
    case 0x020D1328: s.savedX = s.x, s.x = offScreen; return true;
    case 0x020D1354:  // 020E9104: shown while L or R is held over a picked place
        if (list.next == 1) return true;
        s.cell = list.flags & 9 && input.held & 0x300 && number(pool[list.shown]) ? 0x020E1104 : 0;
        return true;
    case 0x020D13C0: s.cell = 0, s.counter = 0; return true;
    case 0x020D18FC:  // 020E90F8: gone once page 0 shows
    case 0x020D3FAC:  // 020E8FC0
        if (list.next == 0) hide(s, callback == 0x020D18FC ? 0x020DFFBC : 0x020DFFC8);
        return true;
    case 0x020D4024:  // 020E8F90: gone once page 1 shows
        if (list.next == 1) hide(s, 0x020DFFC4);
        return true;
    case 0x020D192C: case 0x020D3BD4: case 0x020D409C: return true;
    case 0x020D1950: {  // 020E90BC: the element of the picked or the seventh place
        if (list.next == 0) {
            hide(s, 0x020DFFA8);
            return true;
        }
        s.slot = list.flags & 9 ? 7 : 6;
        // Slot 7 reads the list's +0x58, the record on show.
        const uint16_t species = number(pool[s.slot == 7 ? list.shown : list.entries[6]]);
        if (s.words[0] != species) s.cell = elementCell(species, host);
        s.words[0] = species;
        return true;
    }
    case 0x020D19F4: {  // its setup
        const uint16_t species = number(pool[list.entries[6]]);
        const unsigned element = (host.attributes(speciesTableRow(species)) >> 7) & 15;
        s.cell = elementCells[element > 9 ? 0 : element];
        s.words[0] = species, s.slot = 6;
        return true;
    }
    case 0x020D1A70: {  // 020E902C: the numbers of places 2 to 5
        if (list.next == 1) {
            hide(s, 0x020DFFF4);
            return true;
        }
        if (list.flags & 9) {
            s.x = 300 << 16;
            return true;
        }
        bool changed = false;  // 020D0CB4
        for (unsigned i = 0; i < 4; ++i) changed = changed || s.words[i] != halfword(pool[list.entries[2 + i]], 28);
        if (changed) show(s, 0x020E1410);
        for (unsigned i = 0; i < 4; ++i) s.words[i] = halfword(pool[list.entries[2 + i]], 28);
        s.x = s.savedX;
        return true;
    }
    case 0x020D1B28:  // its setup
        show(s, 0x020E1410);
        s.savedX = s.x;
        for (unsigned i = 0; i < 4; ++i) s.words[i] = halfword(pool[list.entries[2 + i]], 28);
        return true;
    case 0x020D3B94:  // 020E908C: off screen without flag 16, over the row with 32
        if (!(list.flags & 16)) s.x = 300 << 16;
        else if (list.flags & 32) s.x = int32_t(uint32_t((list.row + 1) * 72) << 16);
        return true;
    case 0x020D3BF8:  // 020E90E0
        s.cell = list.flags & 16 ? 0x020E13B4 : 0;
        return true;
    case 0x020D3C1C: s.cell = 0; return true;
    case 0x020D3C40:  // the arrow of page 1, jumping about while a place is picked
        if (list.next == 0) {
            hide(s, 0x020DFFA4);
            return true;
        }
        if (list.flags & 9) {
            if (s.slot == 0) {
                s.slot = 1;
                show(s, 0x020E1154);
                s.words[2] = uint16_t(host.random(64) + 88);
                s.words[3] = uint16_t(host.random(64) + 96);
            }
        } else if (s.slot == 1) {
            s.slot = 0;
            show(s, 0x020E0EA8);
        }
        if (heading(s)) stepToPlace(s);
        standAtPlace(s);
        return true;
    case 0x020D3D48:  // 020E8F48: waits 30 frames, then becomes the arrow
    case 0x020D3EE4:  // 020E8F30: the same for the cursor
        if (++s.counter < 30) return true;
        s.counter = 0;
        show(s, callback == 0x020D3D48 ? 0x020E0EA8 : 0x020E094C);
        s.update = callback == 0x020D3D48 ? 0x020D3C40 : 0x020D3DDC;
        return true;
    case 0x020D3D8C:  // the arrow's setup
        s.counter = 0, s.slot = 0;
        s.words[0] = uint16_t(s.x >> 16), s.words[1] = uint16_t(s.y >> 16);
        s.words[2] = s.words[0], s.words[3] = s.words[1];
        return true;
    case 0x020D3DDC: {  // the cursor of page 0, gliding to its place
        if (list.next == 1) {
            hide(s, 0x020DFFC0);
            return true;
        }
        const uint8_t place = uint8_t(list.cursor);
        if (s.slot != place) {
            s.words[2] = uint16_t(cursorPlaces[place][0]);
            s.words[3] = uint16_t(cursorPlaces[place][1]);
        }
        s.slot = place;
        if (heading(s)) {
            stepToPlace(s);
            show(s, 0x020E0128);
            if (!heading(s)) show(s, 0x020E094C);
        }
        standAtPlace(s);
        return true;
    }
    case 0x020D3F28:  // its setup
        s.counter = 0, s.slot = uint8_t(list.cursor);
        s.words[0] = s.words[2] = uint16_t(cursorPlaces[list.cursor][0]);
        s.words[1] = s.words[3] = uint16_t(cursorPlaces[list.cursor][1]);
        return true;
    case 0x020D3FDC:  // 020E8FC0: the marks of page 1, by the place being put
    case 0x020D4054:  // 020E8F90: those of page 0
        s.counter = uint8_t(list.placing);
        show(s, callback == 0x020D3FDC ? pageOneMarks[s.counter] : pageZeroMarks[s.counter]);
        return true;
    case 0x020D40A0:  // 020E9038
        s.restart = 1;
        s.words[0] = uint16_t(s.x >> 16), s.words[1] = uint16_t(s.y >> 16);
        return true;
    case 0x020D4C40:  // the seventh place's icon, hidden: waits for the page to turn
        if (list.page == 2) s.update = 0x020D4C5C;
        return true;
    case 0x020D4BE0: {  // shown: redraws when the seventh place's species changes
        const Record& r = pool[list.entries[6]];
        if (s.words[1] != number(r)) host.icon(s.buffer, number(r), halfword(r, 2), list.icons);
        s.words[1] = number(r);
        if (list.page == 2) s.update = 0x020D4C5C;
        return true;
    }
    case 0x020D4C5C: slideOut(s, list, 0x020D4CC8, 0); return true;
    case 0x020D4CC8: slideIn(s, seventhIcon); return true;
    case 0x020D4D28: {  // its setup
        s.buffer = host.newIcon(0x020E93E8, 0x020E0760);
        const Record& r = pool[list.entries[6]];
        host.icon(s.buffer, number(r), halfword(r, 2), list.icons);
        s.counter = 0, s.slot = 1, s.savedX = s.x;
        s.x = int32_t(uint32_t(s.x) - 0x1000000u);
        s.cell = 0, s.words[1] = number(r);
        return true;
    }
    case 0x020D4DF0:  // a team place's icon, hidden
        if (list.page == 2) s.update = 0x020D4E74;
        return true;
    case 0x020D4E0C: {  // shown: redraws when its record's number changes
        const Record& r = pool[entryAt(list, s.place)];
        const uint16_t shown = halfword(r, 28);
        if (s.words[1] != shown) host.icon(s.buffer, number(r), halfword(r, 2), list.icons);
        s.words[1] = shown;
        if (list.page == 2) s.update = 0x020D4E74;
        return true;
    }
    case 0x020D4E74: slideOut(s, list, 0x020D4EE0, 1); return true;
    case 0x020D4EE0: slideIn(s, teamIcon); return true;
    case 0x020D4F40: {  // its setup, for the place being put
        s.place = uint8_t(list.placing);
        s.buffer = host.newIcon(0x020E93F4, iconPalettes[s.place]);
        const Record& r = pool[entryAt(list, s.place)];
        host.icon(s.buffer, number(r), halfword(r, 2), list.icons);
        s.counter = 0, s.slot = 1, s.savedX = s.x;
        s.x = int32_t(uint32_t(s.x) - 0x1000000u);
        s.cell = s.buffer, s.words[1] = halfword(r, 28);
        return true;
    }
    case 0x020D502C:  // the done button (208, 0), or B
        if (list.flags & 0x100) {
            if (s.slot == 0) show(s, 0x020E1254), s.slot = 1;
            return true;
        }
        if (list.flags & 16 || list.page >= 2) return true;
        if (tapped && within(input.pen, 208, 0, 48, 17)) host.sound(3), host.startTask(0x020CE6FC);
        if (input.pressed & 2) host.sound(3), host.startTask(0x020CE6FC);
        return true;
    case 0x020D511C: slide(s, 0x020D502C); return true;
    case 0x020D5154: startSlide(s), s.slot = 0, s.cell = 0x020E0680; return true;
    case 0x020D51C0:  // the page button flips with the page
        if (list.page == 2) return true;
        s.counter = 0;
        s.slot = uint8_t(1 - s.slot);
        s.update = pageButton[s.slot];
        show(s, pageButtonLooks[s.slot]);
        return true;
    case 0x020D5218:
        if (!(list.flags & 0x100)) pageButtonFrame();
        return true;
    case 0x020D52C0:
        if (!(list.flags & 0x700)) pageButtonFrame();
        return true;
    case 0x020D5374:
        if (slide(s, 0x020D52C0)) s.counter = 0;
        return true;
    case 0x020D53B8: startSlide(s), s.slot = 0, s.animation = pageButtonLooks[0]; return true;
    case 0x020D5404:  // the sort button flips with the page
        if (list.page == 2) return true;
        s.slot = uint8_t(1 - s.slot);
        s.update = sortButton[s.slot];
        return true;
    case 0x020D5438:
        if (!(list.flags & 0x100)) sortButtonFrame(92, 0);
        return true;
    case 0x020D5524:
        if (!(list.flags & 0x700)) sortButtonFrame(136, 1);
        return true;
    case 0x020D561C: slide(s, 0x020D5524); return true;
    case 0x020D5654: startSlide(s), s.slot = 0, s.cell = 0x020E0B3C; return true;
    case 0x020D569C: return true;
    case 0x020D56A0: slide(s, 0x020D569C); return true;
    case 0x020D56D8: startSlide(s), s.cell = 0x020E1020; return true;
    case 0x020D571C: {  // 020E9068: the mark under a dragged icon
        if ((list.flags & 3) == 3) {
            // 020D57E0; the halfword kept is compared unsigned with the signed mark.
            if (int32_t(list.overMark) != int32_t(s.words[0]) && list.overMark != 4) show(s, dragMarks[list.overMark]);
            s.x = int32_t(uint32_t(int32_t(list.overX)) << 16), s.y = int32_t(uint32_t(int32_t(list.overY)) << 16);
        } else {
            hide(s, 0x0206EDF4);  // 020D57C0
        }
        s.words[0] = uint16_t(list.overMark);
        return true;
    }
    case 0x020D5798: s.cell = 0, s.words[0] = 0; return true;
    case 0x020D5800:  // 020E9110: the mark on the picked place, or on the cursor's
        if (list.page == 2) {
            s.restart = 1, s.cell = 0;  // 020D5918
            return true;
        }
        if (list.flags & 1) {
            if (list.pickedMark != 4) s.restart = 1, s.cell = pickedMarks[list.pickedMark];  // 020D592C
            if (list.picked > 6) return true;
            s.x = int32_t(uint32_t(int32_t(places[list.picked].x)) << 16);
            s.y = int32_t(uint32_t(int32_t(places[list.picked].y)) << 16);
        } else {
            const Place& at = places[list.cursor];
            s.x = int32_t(uint32_t(int32_t(at.x)) << 16), s.y = int32_t(uint32_t(int32_t(at.y)) << 16);
            s.restart = 1, s.cell = cursorMarks[at.mark];
        }
        return true;
    case 0x020D58F4: s.cell = 0; return true;
    case 0x020D4348: {  // the list's own setup: the icon of the record on show
        s.buffer = host.newIcon(0x020E93E0, 0x020E0610);
        const Record& r = pool[list.shown];
        host.icon(s.buffer, number(r), halfword(r, 2), list.icons);
        s.cell = 0, s.words[1] = halfword(r, 28);
        return true;
    }
    default: return statusSprite(callback, s, list, pool, input, host);
    }
}

} // namespace spectrobes::team_list
