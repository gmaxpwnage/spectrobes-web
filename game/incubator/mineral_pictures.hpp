// The pictures of the mineral tray ("Seq_VR_mine" in overlay 2): the scrolling list with its cursor, bar
// and arrows, the details of the chosen mineral, the dragged one, the buttons and the messages. The rules
// of the tray are in mineral_tray.hpp, which also covers the callback of the dragged mineral, 020A16E0.
#pragma once

#include <algorithm>
#include <cstdlib>

#include "../console/screen_host.hpp"

namespace spectrobes::incubator {

namespace pictures {
using screens::Placement;
using screens::ScreenHost;
using screens::Sprite;
using screens::Window;

constexpr uint32_t idle = 0x0206EDF4;

struct Input {
    enum Pen : uint16_t { touched = 4, lifted = 8 };
    uint16_t pen = 0;         // 02089BD6
    int16_t x = 0, y = 0;     // 02089BFC
    uint16_t keys = 0;        // 02084602: 1 is A and 2 is B
    bool anyKey = false;      // 02089B7E
    bool touches() const { return pen & touched; }
    bool lifts() const { return pen & lifted; }
};

inline void play(Sprite& s, uint32_t script) { s.wait = 1, s.script = script; }
inline void hide(Sprite& s) { s.cell = 0, s.script = idle; }
inline void place(Sprite& s, int x, int y) { s.x = x * 65536, s.y = y * 65536; }
inline void keepCorner(Sprite& s) { s.words[0] = uint16_t(s.x >> 16), s.words[1] = uint16_t(s.y >> 16); }

// 020A1690 and 020B1010: the four parts of a frame get a palette.
constexpr unsigned frameBytes = 26;
inline void dye(uint32_t buffer, uint32_t from, unsigned palette, const ScreenHost& host) {
    for (unsigned part = 1; part <= 4; ++part) {
        const auto tile = uint16_t((host.half(from + 6 * part) & 0xFFF) | palette << 12);
        host.write(buffer + 6 * part, &tile, 1);
    }
}
inline void openFrame(Sprite& s, uint32_t tag, uint32_t picture, unsigned palette, const ScreenHost& host) {
    s.buffer = host.buffer(frameBytes, tag);
    host.copy(s.buffer, picture, frameBytes);
    dye(s.buffer, picture, palette, host);
}

// An arrow moves a list by what is left of a tile of 48 pixels.
inline int stepped(int scroll, int direction, int limit) {
    int part = scroll % 48;
    if (!part) part = 48;
    else if (direction > 0) part = 48 - part;
    return std::clamp(scroll + part * direction, 0, limit);
}
} // namespace pictures

// The screen's data at work+0x121F4.
struct MineralScreen {
    enum Pen : uint16_t { dragging = 1, overTray = 2, holdsBar = 4 };
    enum Flag : uint16_t { empty = 1, fading = 0x4000, leaving = 0x8000 };
    // The low half of `message` is a refusal of the tray.
    enum Message : uint16_t { closing = 0x100, shown = 0x8000 };
    enum Mode : int16_t { buttons = 0, list = 1, onTray = 2 };
    struct Cell { uint16_t mineral = 0, count = 0; };
    static constexpr int maximumScroll = 350, barTop = 104, barSteps = 60;

    uint32_t placing = 0;               // +0
    uint16_t pen = 0;                   // +4
    int16_t x = 0, y = 0;               // +12, of the chosen cell in the list
    int16_t chosen = 0;                 // +18
    int16_t scroll = 0, drawn = 0;      // +52, +54
    uint16_t changed = 0;               // +60
    int16_t mode = 0, place = 0;        // +80, what the keys move
    uint16_t flags = 0;                 // +84
    int16_t timer = 0;                  // +86
    uint32_t buffer = 0, table = 0;     // +88, +92: 80 bytes for each mineral
    int32_t count = 0;                  // +96
    std::array<uint32_t, 5> tray{};     // +100
    uint16_t message = 0;               // +120
    std::array<Cell, 45> cells{};       // by the pointer at +72
    // By the pointer at +76: the mineral in the details, the dragged one, and the 20 icons of the list.
    std::array<uint16_t, 22> icons{};

    const Cell& cell(unsigned index) const { return cells[index % cells.size()]; }
};

struct MineralHost {
    pictures::ScreenHost screen;
    std::function<void(uint32_t at, unsigned bytes)> erase;                    // 020426A4 with 0
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> show;      // 02042738
    std::function<void(uint16_t mineral, uint32_t layer, unsigned tile)> icon; // 02022454
    std::function<unsigned(uint16_t mineral)> kind;                            // 02022CA0
    std::function<void(uint32_t text)> insert;                                 // 0208A7B8
    std::function<void()> fadeOut;                                             // 02010A88
    std::function<void(uint16_t)> display;                                     // 02089C1A
    pictures::Input input;
};

inline constexpr pictures::Placement mineralWindows[] = {
    // 020A06A0. Two icons on layer 12, then those of the list from tile 160 on.
    {pictures::Placement::window, 12, 0, 512, 0x020B926C},   {pictures::Placement::window, 12, 0, 528, 0x020B926C, 1},
    {pictures::Placement::window, 5, 0, 160, 0x020B926C, 2},  {pictures::Placement::window, 5, 0, 176, 0x020B926C, 3},
    {pictures::Placement::window, 5, 0, 192, 0x020B926C, 4},  {pictures::Placement::window, 5, 0, 208, 0x020B926C, 5},
    {pictures::Placement::window, 5, 0, 224, 0x020B926C, 6},  {pictures::Placement::window, 5, 0, 240, 0x020B926C, 7},
    {pictures::Placement::window, 5, 0, 256, 0x020B926C, 8},  {pictures::Placement::window, 5, 0, 272, 0x020B926C, 9},
    {pictures::Placement::window, 5, 0, 288, 0x020B926C, 10}, {pictures::Placement::window, 5, 0, 304, 0x020B926C, 11},
    {pictures::Placement::window, 5, 0, 320, 0x020B926C, 12}, {pictures::Placement::window, 5, 0, 336, 0x020B926C, 13},
    {pictures::Placement::window, 5, 0, 352, 0x020B926C, 14}, {pictures::Placement::window, 5, 0, 368, 0x020B926C, 15},
    {pictures::Placement::window, 5, 0, 384, 0x020B926C, 16}, {pictures::Placement::window, 5, 0, 400, 0x020B926C, 17},
    {pictures::Placement::window, 5, 0, 416, 0x020B926C, 18}, {pictures::Placement::window, 5, 0, 432, 0x020B926C, 19},
    {pictures::Placement::window, 5, 0, 448, 0x020B926C, 20}, {pictures::Placement::window, 5, 0, 464, 0x020B926C, 21},
};

// 020A07B0 with 020A09B4, 020A0A64, 020A086C and 020A0B70. The last eight are still pictures.
inline constexpr pictures::Placement mineralSprites[] = {
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9284},
    {pictures::Placement::sprite, screens::upper, 208, 0, 0x020B9278},
    {pictures::Placement::sprite, screens::upper, 242, 91, 0x020B92BC},
    {pictures::Placement::sprite, screens::upper, 242, 178, 0x020B92BC, 1},
    {pictures::Placement::sprite, screens::upper, 246, 104, 0x020B92C8, 1},
    {pictures::Placement::sprite, screens::upper, 0, 144, 0x020B93C0, 1},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 1},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 2},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 10},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 11},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 12},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 20},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 21},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B9330, 22},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B933C},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B933C, 1},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B933C, 2},
    {pictures::Placement::sprite, screens::upper, 40, 124, 0x020B92F0, 2},
    {pictures::Placement::sprite, screens::upper, 40, 124, 0x020B92FC},
    {pictures::Placement::sprite, screens::upper, 40, 124, 0x020B92FC, 1},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B92A4},
    {pictures::Placement::sprite, screens::upper, 40, 124, 0x020B92E4},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B93F0},
    {pictures::Placement::sprite, screens::upper, 256, 192, 0x020B93E4},
    {pictures::Placement::sprite, screens::upper, 8, 6, 0x020B920C},
    {pictures::Placement::sprite, screens::upper, 116, 44, 0x020B9200},
    {pictures::Placement::sprite, screens::upper, 160, 44, 0x020B91E8},
    {pictures::Placement::sprite, screens::upper, 204, 44, 0x020B9218},
    {pictures::Placement::sprite, screens::upper, 20, 52, 0x020B9224},
    {pictures::Placement::sprite, screens::upper, 20, 62, 0x020B91D0},
    {pictures::Placement::sprite, screens::upper, 20, 72, 0x020B91F4},
    {pictures::Placement::sprite, screens::upper, 175, 87, 0x020B91DC},
};

namespace pictures {
inline unsigned mineralPalette(uint16_t mineral, const MineralHost& host) {
    return mineral ? host.kind(mineral) + 10 : 15;
}

// 020A1ACC
inline int mineralBar(int scroll) {
    using S = MineralScreen;
    return std::clamp(scroll * S::barSteps / S::maximumScroll, 0, S::barSteps) + S::barTop;
}
// 020A1C00
inline void dragMineralBar(Sprite& s, MineralScreen& r, int penY) {
    using S = MineralScreen;
    const int y = std::clamp(penY, 112, 172) - 8;
    s.y = y * 65536;
    r.scroll = int16_t(std::clamp(y - S::barTop, 0, S::barSteps) * S::maximumScroll / S::barSteps);
    r.changed = 1;
}

// The box around the button or the mineral that the keys have reached.
inline void chooseButton(Sprite& s, unsigned button, const MineralHost& host) {
    s.bytes48[2] = uint8_t(button);
    play(s, host.screen.entry(0x020B93CC, button));
    place(s, int16_t(host.screen.half(0x020B93D8 + 4 * button)), int16_t(host.screen.half(0x020B93DA + 4 * button)));
}
} // namespace pictures

inline bool runMineralSprite(uint32_t callback, pictures::Sprite& s, MineralScreen& r, const MineralHost& host) {
    using namespace pictures;
    using S = MineralScreen;
    const auto& screen = host.screen;
    const auto& in = host.input;
    const uint16_t mineral = r.cell(uint16_t(r.chosen) & 0xFF).mineral;
    const auto beside = [&](int x, int y) { place(s, r.x + x, r.y - r.scroll + y); };  // the chosen cell
    switch (callback) {
    // The dragged mineral's frame has the color of its kind.
    case 0x020A1864: {
        const unsigned palette = mineralPalette(r.icons[1], host);
        openFrame(s, 0x020B9290, 0x020B4CAC, palette, screen);
        s.cell = 0, s.words[1] = uint16_t(palette);
        return true;
    }
    // The way back. It works after half a second, and the screen fades another half second later.
    case 0x020A1640:
        keepCorner(s);
        s.words[2] = 0, s.bytes48[0] = 0, s.cell = 0x020B4C70;
        return true;
    case 0x020A14E8: {
        const bool pressed = s.bytes48[0] == 2;
        if (pressed && ++r.timer == 30 && !(r.flags & S::fading)) {
            host.fadeOut();
            r.flags |= S::fading, r.message |= S::closing;
        }
        if (r.message) return true;
        if (pressed || s.words[2] <= 30 || (r.flags & S::leaving)) {
            if (s.words[2] <= 30) ++s.words[2];
            return true;
        }
        const int x = uint16_t(in.x) - s.words[0], y = uint16_t(in.y) - s.words[1];
        if ((in.touches() && x >= 0 && x < 48 && y >= 0 && y < 21) || (in.keys & 2)) {
            screen.sound(1, 3);
            s.bytes48[0] = 2;
            r.flags |= S::leaving, r.message |= S::closing;
            play(s, 0x020B4C58);
        }
        if (r.mode == S::buttons && !r.count) r.flags |= S::empty;
        else r.flags &= uint16_t(~S::empty);
        return true;
    }

    // The arrows, which stay lit for two frames, and the bar between them.
    case 0x020A1D44: {
        const bool down = r.placing != 0;
        keepCorner(s);
        s.bytes48[2] = 0, s.bytes48[0] = down ? 1 : 0xFF, s.bytes48[1] = down;
        s.cell = down ? 0x020B4D24 : 0x020B4D14;
        return true;
    }
    case 0x020A1C48: {
        const int x = in.x - int16_t(s.words[0]), y = in.y - int16_t(s.words[1]);
        if (!in.touches()) {
            if (s.bytes48[2]) --s.bytes48[2];
        } else if (!r.message && !r.pen && x >= -1 && x < 16 && y >= -1 && y < 16) {
            s.bytes48[2] = 2;
            screen.sound(1, 1);
            r.scroll = int16_t(stepped(r.scroll, int8_t(s.bytes48[0]), S::maximumScroll));  // 020A1B64
            r.changed = 1;
        }
        s.cell = screen.entry(0x020B92D4 + 8 * s.bytes48[1], s.bytes48[2] ? 1 : 0);
        return true;
    }
    case 0x020A1E88: s.cell = 0x020B4D2C; return true;
    case 0x020A1DA8:
        if (!r.message) {
            if (r.pen & S::holdsBar) {
                if (in.lifts()) r.pen &= uint16_t(~S::holdsBar), s.cell = 0x020B4D2C;
                else dragMineralBar(s, r, in.y);
            }
            if (in.touches() && in.x >= 240 && in.x < 256 && in.y >= 104 && in.y < 180) {
                r.pen |= S::holdsBar, s.cell = 0x020B4D3C;
                dragMineralBar(s, r, in.y);
            }
        }
        if (r.scroll != r.drawn) s.y = mineralBar(r.scroll) * 65536;
        return true;

    // The chosen cell with its frame, name and number, which all scroll with the list.
    case 0x020A1EC4: s.cell = 0x020B4D50, r.x = int16_t(s.x >> 16), r.y = int16_t(s.y >> 16); return true;
    case 0x020A1E98: beside(0, 0); return true;
    case 0x020A19D0: {
        const unsigned palette = mineralPalette(r.icons[r.placing], host);
        openFrame(s, 0x020B92B0, screen.entry(0x020B929C, r.placing), palette, screen);
        s.field38 = uint32_t(s.x), s.words[1] = uint16_t(palette);
        s.bytes48[0] = 0, s.bytes48[1] = 1, s.bytes48[2] = uint8_t(r.placing);
        s.cell = s.buffer;
        return true;
    }
    case 0x020A191C:
        if (const auto now = r.icons[s.bytes48[2]]; s.words[1] != now) {
            dye(s.buffer, s.buffer, mineralPalette(now, host), screen);
            s.words[1] = now;
        }
        if (!s.bytes48[2]) beside(0, 0);  // 020A18F4
        return true;
    case 0x020A200C:
        s.words[0] = 32, s.words[1] = 20, s.bytes48[0] = s.bytes48[1] = 0, s.cell = 0x020B4D68;
        host.erase(0x06403CC0, 256);
        return true;
    case 0x020A1EF4: {
        beside(-int(s.words[0]), s.words[1]);
        const auto cell = uint8_t(r.chosen), kind = uint8_t(mineral);
        if (cell == s.bytes48[0] && kind == s.bytes48[1]) return true;
        s.bytes48[0] = cell, s.bytes48[1] = kind;
        host.erase(r.buffer, 256);
        // A name of eleven letters, or none.
        screen.text(r.buffer, kind && kind <= 64 ? r.table + 80 * (kind - 1) + 2 : 0, {2, 12, 1, 0, 0});
        host.show(r.buffer, 0x06403CC0, 256);
        return true;
    }
    case 0x020A211C:
        s.bytes48[0] = uint8_t(r.placing), s.bytes48[1] = 0;
        s.words[0] = uint16_t(s.bytes48[0] ? -24 : -20), s.words[1] = 21;
        s.cell = screen.entry(0x020B9308, 0);
        return true;
    case 0x020A2050: {
        const unsigned count = std::min<unsigned>(r.cell(uint16_t(r.chosen)).count, 99);
        s.cell = screen.entry(0x020B9308, s.bytes48[0] ? count % 10 : count / 10);
        beside(-int(s.words[0]), -int(s.words[1]));
        return true;
    }

    // The number of minerals on the tray, as "n/5".
    case 0x020A21CC: {
        static constexpr uint8_t columns[] = {186, 191, 196}, cells[] = {0, 12, 5};
        s.bytes48[0] = uint8_t(r.placing % 10);
        const unsigned i = std::min<unsigned>(s.bytes48[0], 2);
        place(s, columns[i], 23);
        s.cell = screen.entry(0x020B9384, cells[i]);
        return true;
    }
    case 0x020A2180:
        s.cell = screen.entry(0x020B9384, s.bytes48[0] == 0 ? uint16_t(r.count) : s.bytes48[0] == 1 ? 12 : 5);
        return true;
    // What the mineral does to the health, the attack and the defense: a sign and two digits.
    case 0x020A2400: {
        s.bytes48[0] = uint8_t(r.placing % 10), s.bytes48[1] = uint8_t(r.placing / 10);
        const uint16_t corner = screen.half(0x020B4DD0 + 2 * s.bytes48[1]);
        const unsigned i = s.bytes48[0];
        place(s, (corner & 0xFF) + (i == 0 ? 16 : i == 1 ? 8 : 0), corner >> 8);
        s.cell = screen.entry(0x020B9348, i <= 1 ? 0 : 10);
        return true;
    }
    case 0x020A227C: {
        const uint16_t kind = r.cell(uint16_t(r.chosen)).mineral;
        const unsigned field = s.bytes48[1] == 0 ? 64 : s.bytes48[1] == 1 ? 60 : 62;
        const int value = kind && kind <= 64 ? int16_t(screen.half(r.table + 80 * (kind - 1) + field)) : 0;
        const unsigned i = s.bytes48[0], size = unsigned(std::abs(value));
        unsigned digit = i == 0 ? size % 10 : i == 1 ? size % 100 / 10 : value >= 0 ? 10 : 11;
        if (kind >= 31 && kind <= 33 && value == 0x7FFF) digit = i <= 1 ? 14 : 13;  // fills it up
        s.cell = screen.entry(0x020B9348, digit);
        return true;
    }

    // The message about a refusal, over a darker screen until a tap or A.
    case 0x020A26B8: s.cell = 0; return true;
    case 0x020A2518:
        if (r.message && !(r.message & 0xFF00)) {
            s.cell = 0x020B4EC4;
            host.erase(r.buffer, 4992);
            screen.ink(0, 2);
            if (r.message == 4) {  // names the one that must be eaten alone
                const unsigned kind = mineral & 0xFF, alone = kind >= 60 && kind <= 64 ? kind : r.tray[0] & 0xFF;
                host.insert(r.table + 80 * (alone - 1) + 2);
            }
            screen.message(r.buffer, r.message + 0x4B5u, {0, 26, 6, 0, 0});
            host.show(r.buffer, 0x06006800, 4992);
            host.display(0x1101);
            r.message |= S::shown;
        } else if ((r.message & 0xFF00) == S::shown && (in.touches() || (in.keys & 1))) {
            s.cell = 0;
            host.display(0x1001);
            r.message = 0;
        }
        return true;

    // Where the keys are: a mineral on the tray, or one of the buttons and the list.
    case 0x020A2750:
        s.bytes48[0] = 0xFF, s.bytes48[1] = 0;
        s.script = idle, s.wait = 0;
        place(s, 32, 0);
        return true;
    case 0x020A26C4:
        if (r.mode != S::onTray) {
            hide(s);
            s.wait = 0, s.bytes48[0] = 0xFF, s.bytes48[1] = 0;
            return true;
        }
        if (!s.bytes48[1]) play(s, 0x020B490C), s.bytes48[1] = 1;
        if (s.bytes48[0] != r.place) s.bytes48[0] = uint8_t(r.place), place(s, 32 * s.bytes48[0] + 24, 0);
        return true;
    case 0x020A281C:
        s.bytes48[0] = uint8_t(r.mode), s.bytes48[1] = uint8_t(r.place);
        chooseButton(s, r.mode == S::buttons ? s.bytes48[1] : r.mode != S::list, host);
        return true;
    case 0x020A2780: {
        const unsigned button = r.mode == S::buttons ? uint8_t(r.place) : r.mode != S::list;
        if (button != s.bytes48[2]) chooseButton(s, button, host);
        return true;
    }
    default: return false;
    }
}

inline bool runMineralWindow(uint32_t callback, pictures::Window& w, const MineralScreen& r, const MineralHost& host) {
    constexpr uint16_t blank = 0xFF;
    switch (callback) {
    case 0x020A1438:
        w.field3C = uint16_t(r.placing), w.field3E = r.icons[r.placing], w.size = 0;
        host.icon(w.field3E, w.layer, w.row);
        return true;
    case 0x020A12E8: {
        const unsigned place = w.field3C;
        const uint16_t mineral = r.icons[place];
        if (place >= 2) {
            // The icons go around: the rows above the first one in view already show the next page.
            const int row = r.scroll / 48, page = row / 4 * 20 + ((int(place) - 2) / 4 >= row % 4 ? 0 : 20);
            const int top = r.chosen / 5 * 48;
            if (page + int(place) - 2 == r.chosen && r.scroll > top - 96 && r.scroll < top + 48) {
                // The chosen one is drawn as a sprite.
                if (w.field3E != blank) host.erase(0x06000000 + 32 * (16 * (place - 2) + 160), 512);
                w.field3E = blank;
                return true;
            }
        }
        if (w.field3E != mineral) host.icon(mineral, w.layer, w.row), w.field3E = mineral;
        return true;
    }
    default: return false;
    }
}

} // namespace spectrobes::incubator
