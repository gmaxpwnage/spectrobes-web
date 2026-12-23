// The pictures of the picture book (Seq_Pict_selc in overlay 3): on the upper screen the families or
// the special forms with their names, on the lower one the icons, the tabs and the box that opens a
// form. What the player can do there is in picture_book.hpp.
#pragma once

#include <vector>

#include "../console/screen_host.hpp"

namespace spectrobes::book {
using screens::Placement;
using screens::ScreenHost;
using screens::Sprite;
using screens::Window;
using screens::lower;
using screens::upper;

constexpr int families = 25, wholeFamilies = 22, specials = 7, rowHeight = 40;

// A family, or a special form as its first member; 20 bytes.
struct Row {
    std::array<uint16_t, 3> species{};  // +0: child, grown and evolved
    // +8: the form if the player knows it. -1 is an unknown one, and -2 marks what a family does not have.
    std::array<int8_t, 3> known{};
    std::array<uint8_t, 3> palettes{};  // +12
    uint32_t text = 0;                  // +16, of a special form
};

// What the pictures read of the book's data at work+0x11BB4.
struct Screen {
    enum Pen : uint8_t { held = 1, overBox = 2, openable = 16 };
    uint32_t placing = 0;            // +0
    uint8_t pen = 0;                 // +12
    uint8_t page = 0, wanted = 0;    // +13, +14: 1 is the page of the special forms
    std::array<Row, 32> rows{};      // +24, the special forms from 25 on
    int16_t names = 0, speed = 0;    // +664, +672: how far the upper screen is scrolled
    int16_t list = 0, listStart = 0; // +712, +716
    int16_t x = 0, y = 0;            // +760, the entry that the player holds
    int16_t selected = 0;            // +764

    // The names have stopped at the entry that the player holds.
    bool shows(int row) const { return (pen & held) && !speed && selected == row; }
    int heldY() const { return int16_t(y - int16_t(list - listStart)); }
};

struct BookHost {
    ScreenHost screen;
    std::function<void(uint32_t value, uint32_t to, unsigned bytes)> fill;  // 02042554
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> move;   // 02042568
    std::function<void(uint32_t cell, unsigned palette)> tint;              // 020A6150: the palette of parts 1 to 4
    std::function<void(uint16_t form, uint32_t buffer)> name;               // 020227C8, picture 0x5C7
    enum Icons : uint32_t { form = 0x020226C0, special = 0x020222B8 };
    std::function<void(Icons, uint16_t id, uint32_t buffer)> icon;
    std::function<void(unsigned from, uint32_t layer, unsigned tile)> title;  // 020228E4, picture 0x5CF
    uint16_t pen = 0;                                                       // 02089BD6
    int16_t penX = 0, penY = 0;                                             // 02089BFC

    uint32_t tiles(uint32_t layer, unsigned tile) const { return screen.word(0x02089CF0 + 28 * layer) + 32 * tile; }
};

// 020A3338. The tab of the special forms needs one of them.
inline std::vector<Placement> spritePlacements(bool anySpecial) {
    std::vector<Placement> out;
    const auto add = [&](uint32_t layer, int x, int y, uint32_t record, int placing) {
        out.push_back({Placement::sprite, layer, int16_t(x), int16_t(y), record, uint32_t(placing)});
    };
    for (int i = 0; i < families; ++i) {
        const int y = (i + 1) * rowHeight;
        add(upper, 16, y - 16, 0x020B2184, i);
        for (int form = 0; form < 3; ++form) {
            add(upper, 104 + 64 * form, y, 0x020B21C8, 3 * i + form);
            add(upper, 104 + 64 * form, y, 0x020B21D4, 3 * i + form);
        }
        add(upper, i < wholeFamilies ? 120 : 84, y - 4, 0x020B2294, i);
    }
    for (int i = 0; i < specials; ++i) {
        add(upper, 152, (i + 1) * rowHeight - 6, 0x020B2158, i);
        add(upper, 130, (i + 1) * rowHeight - 16, 0x020B21B0, i);
    }
    for (int i = wholeFamilies; i < families; ++i) add(upper, 88, i * rowHeight + 24, 0x020B21BC, i);
    struct Fixed { int16_t x, y; uint32_t record; int placing; };
    for (const Fixed& f : {Fixed{128, 17, 0x020B23DC, 24}, Fixed{128, 17, 0x020B23D0, 24}, Fixed{0, 0, 0x020B2380, 24},
                           Fixed{0, 0, 0x020B2374, 24}, Fixed{160, 20, 0x020B2340, 24}, Fixed{168, 0, 0x020B23F4, 3},
                           Fixed{0, 0, 0x020B23E8, 3}, Fixed{250, 48, 0x020B23A8, 3}, Fixed{242, 34, 0x020B239C, 0},
                           Fixed{242, 178, 0x020B239C, 1}, Fixed{0, 0, 0x020B23C4, 1}, Fixed{60, 0, 0x020B2358, 1},
                           Fixed{84, 0, 0x020B2358, 1}, Fixed{12, -14, 0x020B234C, 0}})
        add(lower, f.x, f.y, f.record, f.placing);
    if (anySpecial) add(lower, 36, -14, 0x020B234C, 1);
    else add(lower, 36, 0, 0x020B2358, 0);
    return out;
}

// 020A3114. Six pictures and eight names go around in the memory for the tiles.
inline std::vector<Placement> windowPlacements() {
    constexpr int16_t pictures[] = {0x180, 0x190, 0x1A0, 0x1B0, 0x1C0, 0x1D0};
    constexpr int16_t names[] = {0x300, 0x308, 0x310, 0x318, 0x380, 0x388, 0x390, 0x398};
    constexpr int16_t texts[] = {0x200, 0x210, 0x240, 0x250, 0x280, 0x290, 0x2C0};
    std::vector<Placement> out;
    for (unsigned i = 0; i < families; ++i) {
        out.push_back({Placement::window, 12, 0, pictures[i % 6], 0x020B2460, i});
        out.push_back({Placement::window, 12, 0, names[i % 8], 0x020B2400, i});
    }
    for (unsigned i = 0; i < specials; ++i) out.push_back({Placement::window, 12, 0, texts[i], 0x020B2420, i});
    out.push_back({Placement::window, 13, 0, 384, 0x020B2480, 6});
    out.push_back({Placement::window, 8, 0, 704, 0x020B2440, 6});
    out.push_back({Placement::window, 8, 0, 384, 0x020B248C, 6});
    return out;
}

namespace pictures {
constexpr uint32_t idle = 0x0206EDF4;

inline void play(Sprite& s, uint32_t script) { s.wait = 1, s.script = script; }
inline void hide(Sprite& s) { s.cell = 0, s.script = idle; }
inline void clearFrame(Sprite& s) { s.cell = 0, s.bytes48[0] = s.bytes48[1] = 0; }

// The name of a row moves out by 8 pixels while the player holds its entry.
inline void moveOut(Sprite& s, const Screen& r, int row) {
    if (!(r.pen & Screen::held) || r.speed) s.x = int32_t(s.field3C << 16);
    else if (r.shows(row)) s.x = int32_t((s.field3C - 8) << 16);
}

// A form of a row that is animated: 18 cells for its palette, its place and its row.
inline void setForm(Sprite& s, const Screen& r) {
    s.words = {uint16_t(r.placing % 18), 1, uint16_t(r.placing % 3), uint16_t(r.placing / 3)};
    s.bytes48[0] = r.page, s.bytes48[1] = s.bytes48[2] = 0;
    hide(s);
}

// The light between the forms of a family that the player holds.
inline void link(Sprite& s, const Screen& r, const BookHost& host) {
    const auto& known = r.rows[s.words[3]].known;
    const auto show = [&](uint32_t table) { s.cell = host.screen.entry(table, s.bytes48[1]); };
    if (s.words[3] < wholeFamilies) {  // 020A61D0
        const bool first = known[0] >= -1 && known[1] >= -1, second = known[1] >= -1 && known[2] >= -1;
        if (first || second) show(first && second ? 0x020B22A0 : first ? 0x020B22F0 : 0x020B2318);
    } else if (known[2] != -2) show(0x020B22C8);  // 020A61A0
}
} // namespace pictures

inline bool runSprite(uint32_t callback, Sprite& s, const Screen& r, const BookHost& host) {
    using namespace pictures;
    const auto& screen = host.screen;
    const auto byte = [&](uint32_t at) { return uint8_t(screen.half(at & ~1u) >> (at & 1 ? 8 : 0)); };
    const int y = int(s.field38) - r.names;                // for a record that keeps its y at +56
    const int rowY = int(s.field3C) - r.names;             // and for one with it at +60
    const auto moveLeft = [&] {
        s.x -= 8 << 16;
        s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t(s.y >> 16);
    };
    const auto keepPlace = [&] { s.field38 = uint32_t(s.y >> 16), s.field3C = uint32_t(s.x >> 16); };
    switch (callback) {
    // The names of the special forms and of the families, in eight cells.
    case 0x020A5854: case 0x020A5988:
        keepPlace();
        s.words[0] = uint16_t(r.placing % 8), s.words[1] = uint16_t(r.placing);
        s.cell = 0;
        if (callback == 0x020A5988) s.bytes48[0] = 0, s.cell = screen.entry(0x020B2190, s.words[0]);
        return true;
    case 0x020A57A0:
        if (!r.page) return s.cell = 0, true;
        if (y < -40 || y > 312) s.cell = 0;
        else if (s.words[0] < specials) s.cell = screen.entry(0x020B2164, s.words[0]);
        moveOut(s, r, s.words[1]), s.y = y * 65536;
        return true;
    case 0x020A5898:
        if (!s.bytes48[0] && (y < -40 || y > 312)) s.cell = 0;
        else {
            s.cell = !r.page || s.words[0] < specials ? screen.entry(0x020B2190, s.words[0]) : 0;
            s.bytes48[0] = 0;
        }
        moveOut(s, r, s.words[1]), s.y = y * 65536;
        return true;

    // An arrow runs from the last three families' names to their form: six cells of five frames.
    case 0x020A5B3C:
        s.x -= 8 << 16;
        s.field38 = uint32_t(s.x), s.field3C = uint32_t(s.y);
        s.words[0] = uint16_t(r.placing), s.words[1] = s.words[2] = 0;
        hide(s);
        return true;
    case 0x020A59EC: {
        auto& [row, step, frames, unused] = s.words;
        if (r.page || !r.shows(row) || r.rows[row].known[2] == -2) {
            s.cell = 0, s.x = int32_t(s.field38), step = frames = 0;
            return true;
        }
        s.y = int32_t(s.field3C - (uint32_t(int32_t(r.names)) << 16));
        s.cell = screen.entry(0x020B21F4, step);
        if (++frames <= 4) return true;
        s.x += byte(0x020AEEA8 + step % 3) << 16;
        frames = 0;
        if (uint32_t(s.x) > s.field38 + (112u << 16)) s.x = int32_t(s.field38), step = 0;
        else step = uint16_t((step + 1) % 6);
        return true;
    }
    case 0x020A5C20:  // the same for a special form, as a script
        moveLeft();
        s.words[0] = uint16_t(r.placing % 8), s.words[1] = uint16_t(r.placing), s.words[2] = 0;
        hide(s);
        return true;
    case 0x020A5B84:
        if (!r.page) return true;
        if (!(r.pen & Screen::held)) hide(s), s.words[2] = 1;
        else if (r.shows(s.words[1]) && s.words[2]) s.y = rowY * 65536, play(s, 0x020AF1D8), s.words[2] = 0;
        return true;

    // The light on a known form, in 16 cells with a time for each.
    case 0x020A5DB0: moveLeft(), setForm(s, r); return true;
    case 0x020A5C8C: {
        auto& cell = s.bytes48[1];
        auto& frames = s.bytes48[2];
        if (r.page != r.wanted || !r.shows(s.words[3])) {
            s.cell = 0, cell = frames = 0;
            return true;
        }
        const auto& row = r.rows[s.words[3] + (r.page ? families : 0)];
        s.cell = row.known[s.words[2]] > -1 ? screen.entry(0x020B220C, cell) : 0;
        if (++frames >= byte(0x020AEFB4 + cell)) frames = 0, cell = uint8_t((cell + 1) % 16);
        s.y = rowY * 65536;
        return true;
    }
    // The form itself, or an animated question mark.
    case 0x020A5FD4: keepPlace(), s.bytes48[3] = 0, setForm(s, r); return true;
    case 0x020A5E7C: {
        moveOut(s, r, s.words[3]);
        const unsigned index = s.words[3] + (r.page ? families : 0);
        if (index >= r.rows.size()) return s.cell = 0, true;
        const int known = r.rows[index].known[s.words[2]];
        if (y < 0 || y > 200 || (r.page ? known == -1 : known == -2)) s.cell = 0;
        else if (known == -1) s.cell = screen.entry(0x020B21E0, s.bytes48[1]);
        else {
            s.cell = screen.entry(0x020B224C, s.words[0]);
            host.tint(s.cell, r.rows[index].palettes[s.words[2]]);
        }
        auto& cell = s.bytes48[1];
        if (++s.bytes48[2] >= byte(0x020AEEAC + cell)) s.bytes48[2] = 0, cell = uint8_t((cell + 1) % 5);
        s.y = y * 65536;
        return true;
    }
    case 0x020A63E8:
        moveLeft();
        s.words[1] = 1, s.words[3] = uint16_t(r.placing);
        clearFrame(s), hide(s);
        return true;
    case 0x020A62C0: {
        if (r.page != r.wanted || r.page == 1 || !r.shows(s.words[3])) return clearFrame(s), true;
        link(s, r, host);
        auto& cell = s.bytes48[1];
        if (++s.bytes48[0] >= byte(0x020AF2C0 + cell)) s.bytes48[0] = 0, cell = uint8_t((cell + 1) % 10);
        s.y = rowY * 65536;
        return true;
    }

    // The lower screen.
    case 0x020A64C8: s.cell = 0x020AF4C8; return true;
    case 0x020A64B8: s.bytes48[0] = r.page; return true;
    case 0x020A6484:
        if (r.page != s.bytes48[0]) play(s, 0x020AF6A4), s.bytes48[0] = r.page;
        return true;
    // The entry under the pen, and its own dragged icon.
    case 0x020A6838: s.words[0] = s.words[1] = 0, s.bytes48[0] = 1, hide(s); return true;
    case 0x020A676C:
        if (!(r.pen & Screen::openable) || !(r.pen & Screen::held) || (host.pen & 8)) s.bytes48[0] = 1, s.wait = 0, hide(s);
        else {
            if (s.bytes48[0]) s.bytes48[0] = 0, play(s, r.page == 1 ? 0x020AF804 : 0x020AF7CC);
            s.x = host.penX * 65536, s.y = host.penY * 65536;
        }
        return true;
    case 0x020A6A30:
        s.buffer = screen.buffer(26, 0x020B238C);
        screen.copy(s.buffer, 0x020AF6D8, 26);
        s.words[0] = s.words[1] = 0, s.cell = 0;
        return true;
    // The ring on the held entry.
    case 0x020A6F00: hide(s); return true;
    case 0x020A6EA4:
        if (!(r.pen & Screen::held)) return s.cell = 0, true;
        s.cell = 0x020AF87C, s.x = r.x * 65536, s.y = r.heldY() * 65536;
        return true;
    // A second of holding an entry that opens shows the hint above it.
    case 0x020A70E0: s.words[0] = 0, s.wait = 0, hide(s); return true;
    case 0x020A7018:
        if (!(r.pen & Screen::openable)) s.words[0] = s.words[2] = 0, hide(s);
        else if (s.words[0] == 0) {
            if (++s.words[2] >= 59) s.words[0] = 1;
        } else if (s.words[0] == 1) play(s, 0x020AF984), s.words[0] = 2;
        s.x = r.x * 65536, s.y = (r.heldY() - 40) * 65536;
        return true;
    // The box that opens a form: ready for one, and with one over it.
    case 0x020A6F74: s.words[0] = 1, play(s, 0x020AF894); return true;
    case 0x020A6F18:
        if (r.pen & Screen::openable) {
            if (s.words[0]) play(s, 0x020AF8A4), s.words[0] = 0;
        } else if (!s.words[0]) s.script = 0x020AF894, s.words[0] = 1;
        return true;
    case 0x020A6FF8: s.words[0] = 1, hide(s); return true;
    case 0x020A6F90:
        if (r.pen & Screen::overBox) {
            if (s.words[0]) play(s, 0x020AF92C), s.words[0] = 0;
        } else if (!s.words[0]) hide(s), s.words[0] = 1;
        return true;
    default: return false;
    }
}

namespace pictures {
// 020A7304: a name of 64 by 32 pixels. On the page of the special forms the original reads on behind the table for
// the other families' windows. Only the first of them comes near the screen, just below it. What it takes for the
// form is the low byte of the scrolling speed.
inline void drawName(const Window& w, const Screen& r, const BookHost& host) {
    if (r.page && w.field3C > specials) return;
    const auto& row = r.rows[w.field3C + (r.page && w.field3C < specials ? families : 0)];
    const int known = !r.page ? row.known[2] : w.field3C == specials ? int8_t(r.speed) : row.known[0];
    const auto to = [&](unsigned line) { return host.tiles(w.layer, w.row + 32 * line); };
    if (known == (r.page ? -1 : -2)) {
        for (unsigned line = 0; line < 4; ++line) host.fill(0, to(line), 256);
        return;
    }
    const unsigned form = r.page ? unsigned(known + families) & 0xFFFF : w.field3C;
    if (form >= 32) return;
    host.name(uint16_t(form), w.field2C);
    for (unsigned line = 0; line < 4; ++line) host.screen.queue(w.field2C + 256 * line, to(line), 256);
}

// 020A7A10: the icons of a row.
inline void drawIcons(const Window& w, const Screen& r, const BookHost& host) {
    if (r.page) {
        if (w.field3C >= specials) return;
        const auto id = r.rows[w.field3C + families].species[0];
        if (id == 0xFFFF) return;
        host.icon(BookHost::special, id, w.field2C);
        host.screen.queue(w.field2C, host.tiles(w.layer, w.row), 512);
        return;
    }
    for (unsigned i = 0; i < 3; ++i) host.icon(BookHost::form, r.rows[w.field3C].species[i], w.field2C + 512 * i);
    for (unsigned i = 0; i < 3; ++i) host.screen.queue(w.field2C + 512 * i, host.tiles(w.layer, w.row + 128 * i), 512);
}

// 020A7840: the title of the page.
inline void drawTitle(const Window& w, unsigned page, const BookHost& host) {
    host.fill(0xAAAAAAAA, w.field2C, 256);
    host.screen.message(w.field2C, page ? 0x44A : 0x43F, {2, 8, 1, 0, 0});
    host.move(w.field2C, host.tiles(w.layer, w.row), 256);
}

// 020A7CA0: a name on the lower screen, four strips of a picture with eight names in a row.
inline void drawEntry(const Window& w, uint16_t form, const BookHost& host) {
    for (unsigned i = 0; i < 4; ++i) host.title(form + form / 8 * 24u + 8 * i, w.layer, w.row + 4 * i);
}
} // namespace pictures

inline bool runWindow(uint32_t callback, Window& w, const Screen& r, const BookHost& host) {
    using namespace pictures;
    const auto& screen = host.screen;
    const int y = int(w.field34) - r.names;
    auto& page = w.bytes40[0];
    auto& stale = w.bytes40[1];
    switch (callback) {
    // The names. One is drawn when it comes into view.
    case 0x020A7268:
        w.field2C = screen.buffer(1024, 0x020B240C);
        w.field3C = uint16_t(r.placing), w.size = 0;
        w.field34 = uint32_t((w.field3C + 1) * rowHeight);
        page = r.page, stale = 0;
        if (const int at = int(w.field34) - r.names; at >= -40 && at <= 200) drawName(w, r, host);
        return true;
    case 0x020A71F4:
        if (page != r.page) page = r.page, stale = 1;
        if (y < -40 || y > 200) stale = 1;
        else if (stale) drawName(w, r, host), stale = 0;
        return true;
    // The icons in the same way.
    case 0x020A799C:
        w.field2C = screen.buffer(1536, 0x020B246C);
        w.field3C = uint16_t(r.placing), w.size = 0;
        w.field34 = uint32_t((w.field3C + 1) * rowHeight);
        page = r.page, stale = 1, w.bytes40[2] = 0;
        return true;
    case 0x020A78EC: {
        const bool visible = y >= 0 && y <= 216;
        if (page != r.page) {
            page = r.page;
            if (visible) drawIcons(w, r, host);
        } else if (!visible) stale = 1;
        else if (stale) stale = 0, drawIcons(w, r, host);
        return true;
    }
    // The texts of the special forms, once each time their page opens.
    case 0x020A7730:
        w.field2C = screen.buffer(1024, 0x020B242C);
        w.field34 = r.placing + families, w.field3C = 1, w.field3E = 0;
        return true;
    case 0x020A75D8: {
        if (!r.page) return w.field3C = 1, true;
        if (!w.field3C) return true;
        const uint32_t to[] = {host.tiles(w.layer, w.row), host.tiles(w.layer, w.row + 32u)};
        if (const uint32_t text = r.rows[w.field34].text) {
            host.fill(0, w.field2C, 1024);
            screen.text(w.field2C, text, {0, 16, 2, 0, 0});
            host.move(w.field2C, to[0], 512), host.move(w.field2C + 512, to[1], 512);
        } else host.fill(0, to[0], 512), host.fill(0, to[1], 512);
        w.field3C = 0;
        return true;
    }
    case 0x020A77C4:
        w.field2C = screen.buffer(256, 0x020B244C);
        host.fill(0, host.tiles(w.layer, w.row), 256);
        drawTitle(w, r.page, host);
        w.field3C = r.page;
        return true;
    case 0x020A7788:
        if (r.page != int16_t(w.field3C)) drawTitle(w, r.page, host), w.field3C = r.page;
        return true;
    // The names on the lower screen: all special forms, then the entry that the player holds.
    case 0x020A7B8C:
        for (unsigned i = 0; i < specials; ++i)
            if (const int known = r.rows[families + i].known[0]; known != -1)
                drawEntry(w, uint16_t(known + families), host), w.row += 16;
        return true;
    case 0x020A7C84: w.field3C = r.page, w.field3E = uint16_t(r.selected); return true;
    case 0x020A7C00: {
        const auto entry = uint16_t(r.selected + (r.page ? families : 0));
        if (w.field3E == entry) return true;
        drawEntry(w, r.page ? uint16_t(r.rows[entry].known[0] + families) : entry, host);
        w.field3E = entry, w.field3C = r.page;
        return true;
    }
    default: return false;
    }
}

// 020AD308 adds a window for a text of the viewer, on `width` by `height` tiles.
struct TextWindow {
    uint32_t text = 0;                    // +0
    uint16_t mode = 0;                    // +4
    uint8_t width = 0, height = 0;        // +6
    uint16_t x = 0, y = 0;                // +8
};
// 020AC798 and 020AC818
inline void openText(Window& w, const TextWindow& t, const BookHost& host) {
    const unsigned bytes = t.width * t.height * 32u;
    w.field2C = host.screen.buffer(bytes, 0x020B26EC);
    host.fill(0, w.field2C, bytes);
    if (t.text) host.screen.text(w.field2C, t.text, {t.mode, t.width, t.height, t.x, t.y});  // up to 255 by 64
    for (unsigned row = 0; row < t.height; ++row)  // 020AC924
        host.move(w.field2C + 32 * t.width * row, host.tiles(w.layer, w.row + 32 * row), 32u * t.width);
}

} // namespace spectrobes::book
