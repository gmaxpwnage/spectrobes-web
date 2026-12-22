// The pictures of the screen on which Spectrobes move between a chamber, the team and the storage
// ("Seq_VR_comm" in overlay 2, scene 020AE1F8). What the player can do there is in moving.hpp, which
// also covers the callback of the dragged Spectrobe, 020B1060.
#pragma once

#include <vector>

#include "mineral_pictures.hpp"

namespace spectrobes::incubator {

// The screen's data at work+0x11BB4.
struct MovingScreen {
    enum Pen : uint16_t { dragging = 1, overPlace = 2, holdsBar = 4, moved = 8, onArrow = 32 };
    enum Step : uint16_t { choose = 1, leave = 2, closed = 4 };
    static constexpr int16_t inList = 300;  // for a place: it is an entry of the list
    static constexpr int maximumScroll = 2418, barTop = 104, barSteps = 62, rowsPerStep = 39;

    // What the pictures read of a record in the storage.
    struct Shown {
        uint16_t species = 0, hp = 0;
        uint8_t color = 0, level = 0, flags = 0;     // +16
        uint16_t number = 0, friendNumber = 0;       // +28
        uint32_t name = 0;                           // the address of the text at +32
        unsigned part() const { return flags >> 1 & 3; }
    };
    struct Spot {
        int16_t x = 0, y = 0;
        int16_t shown = 0;   // +4, an index into `shown`
        int16_t entry = 0;   // +6, in the list
        uint16_t frame = 0;  // +8, how large the ring around it is; 9 for none
    };

    uint32_t placing = 0;                 // +0
    uint16_t step = 0, pen = 0;           // +4
    Spot chosen, from, to;                // +8, +20, +32
    int16_t chosenPlace = 0, toPlace = 0; // +44: 0 to 8, or `inList`
    int16_t scroll = 0;                   // +48
    uint8_t message = 0, answer = 0;      // +3161
    // By the pointers at +2176: nine places, the chosen one, the dragged one and the 20 of the list.
    std::array<Shown, 31> shown{};
    std::array<uint16_t, 257> numbers{};  // of the whole list, by the pointers at +1120
    uint32_t table = 0;                   // +2304: 80 bytes for each species

    bool listed() const { return chosenPlace == inList; }
    int chosenY() const { return chosen.y - scroll; }
    // The one that an icon of the list shows. The 20 icons go around with the rows.
    unsigned icon(unsigned index) const { return (scroll / 48 % 4 * 5 + index) % 20 + 11; }
};

struct MovingHost {
    pictures::ScreenHost screen;
    std::function<void(uint32_t at, unsigned bytes)> erase;                    // 020426A4 with 0
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> show;      // 02042738
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> move;      // 02042568
    std::function<void(uint32_t buffer, unsigned bytes)> clear;                // 02042598 or 02042140
    std::function<void(uint16_t species, uint32_t layer, unsigned tile)> icon; // 02022718
    std::function<unsigned(uint16_t species)> row;                             // 02022DE8, in the table
    std::function<void(int scroll)> refill;                                    // 020B0508, the 20 of the list
    std::function<int(unsigned message)> width;                                // 0201E184 and 02021C3C
    pictures::Input input;
};

// 020AE3C4. Level and name of the two in the chamber, then an icon for each of the 31.
inline std::vector<pictures::Placement> movingWindows() {
    using P = pictures::Placement;
    std::vector<P> out;
    for (unsigned i = 0; i < 2; ++i) {
        out.push_back({P::window, 4, 0, int16_t(128 + 6 * i), 0x020BA190, i});
        out.push_back({P::window, 4, 0, int16_t(152 + 5 * i), 0x020BA19C, i});
    }
    for (unsigned i = 0; i < 11; ++i) out.push_back({P::window, 12, 0, int16_t(512 + 16 * i), 0x020BA144, i});
    for (unsigned i = 0; i < 20; ++i) out.push_back({P::window, 4, 0, int16_t(160 + 16 * i), 0x020BA144, 11 + i});
    return out;
}

// 020AE580 with 020AEA28, 020AEB10, 020AE848, 020AEB98 and 020AE678.
inline std::vector<pictures::Placement> movingSprites() {
    using P = pictures::Placement;
    std::vector<P> out;
    const auto add = [&](int x, int y, uint32_t record, unsigned placing) {
        out.push_back({P::sprite, screens::upper, int16_t(x), int16_t(y), record, placing});
    };
    // The answers, the message, the way back, then the dragged one with two rings and two still pictures.
    add(60, 178, 0x020BA3D4, 3), add(180, 178, 0x020BA3BC, 3), add(0, 142, 0x020BA3C8, 3), add(216, 0, 0x020BA3B0, 3);
    add(120, 103, 0x020BA1BC, 3), add(0, 0, 0x020BA308, 3), add(0, 0, 0x020BA35C, 3);
    add(82, 2, 0x020BA350, 3), add(134, 2, 0x020BA350, 3);
    // The elements of the two in the chamber.
    add(22, 29, 0x020BA394, 0), add(217, 29, 0x020BA394, 1);
    // The details: the info sign, three digits, the name, the frame, the ring and the mark of the friend.
    add(0, 0, 0x020BA2BC, 1);
    for (unsigned i = 0; i < 3; ++i) add(0, 0, 0x020BA244, i);
    add(0, 0, 0x020BA278, 2), add(0, 0, 0x020BA298, 2), add(72, 120, 0x020BA238, 2), add(0, 0, 0x020BA2C8, 2);
    for (unsigned i = 0; i < 20; ++i) add(0, 0, 0x020BA2B0, i), add(0, 0, 0x020BA2FC, i);
    add(24, 120, 0x020BA344, 19);
    add(242, 92, 0x020BA210, 0), add(242, 178, 0x020BA210, 1), add(250, 104, 0x020BA21C, 1);
    static constexpr int16_t places[9][2] = {{102, 22}, {154, 22}, {22, 66}, {55, 66}, {95, 66},
                                             {128, 66}, {161, 66}, {194, 66}, {234, 66}};
    for (unsigned i = 0; i < 9; ++i) add(places[i][0], places[i][1], 0x020BA1D4, i);
    return out;
}

namespace pictures {
inline unsigned element(const MovingScreen& r, uint16_t species, const MovingHost& host) {
    return host.screen.half(r.table + 80 * host.row(species) + 78) & 7;
}
inline unsigned speciesPalette(const MovingScreen& r, uint16_t species, const MovingHost& host) {
    return species ? element(r, species, host) + 11 : 15;
}
// 020AF7A4: gray without health.
inline unsigned palette(const MovingScreen& r, const MovingScreen::Shown& who, const MovingHost& host) {
    return who.hp ? speciesPalette(r, who.species, host) : 15;
}

// 020AF4F0 with 020AF200 and 020AF2EC. The list on two layers of 32 lines, moved by its scroll less the 36 pixels above it:
// the frames (layer 17, six lines that repeat) and the papers (layer 16, the 24 lines at 020BA0D0) in the palette of the one
// they are for. Above the first line the papers are blank, and the frames stay as they are.
struct MovingList {
    static constexpr int above = 36;
    static constexpr uint32_t papers = 0x020BA0D0;
    int scroll = 0, drawn = 0;   // +0x30, +0x32
    bool again = false;          // +0x38
    int offset = 0;              // 02089C2A and 02089C2E, of both layers

    // Host: frame(line, row), blank(line), paper(line, column, value)
    template <class Host> void update(const MovingScreen& r, const MovingHost& cards, Host&& host) {
        if (scroll == drawn && !again) return;
        again = false;
        scroll = std::max(scroll, 0);
        offset = scroll - above;
        const int first = offset / 8;
        for (int line = first; line < first + 25; ++line)
            if (line >= 0) host.frame(line % 32, line % 6);
        for (int line = first; line < first + 25; ++line) {
            if (line < 0) {
                host.blank(line + 32);
                continue;
            }
            const uint32_t from = cards.screen.word(papers + 4 * uint32_t(line % 24));
            for (int column = 0; column < 30; ++column) {
                const unsigned color = palette(r, r.shown[unsigned(11 + line % 24 / 6 * 5 + column / 6)], cards);
                host.paper(line % 32, column, uint16_t((cards.screen.half(from + 2 * uint32_t(column)) & 0xFFF) | color << 12));
            }
        }
        drawn = scroll;
    }
};

// 020B13F0
inline int movingBar(int scroll) {
    using S = MovingScreen;
    return std::clamp(scroll / S::rowsPerStep, 0, S::barSteps) + S::barTop;
}
// 020B1510
inline void dragMovingBar(Sprite& s, MovingScreen& r, const MovingHost& host) {
    using S = MovingScreen;
    const int y = std::clamp(host.input.y - 8, S::barTop, S::barTop + S::barSteps);
    s.y = y * 65536;
    r.scroll = int16_t((y - S::barTop) * S::rowsPerStep);
    host.refill(r.scroll);
}

// 020B1DE4 and 020B2504: a loop of four cells with a time for each.
inline void loop(Sprite& s, uint32_t times, uint32_t cells, const ScreenHost& host) {
    if (++s.words[3] < host.half(times + 2 * s.bytes48[2])) return;
    s.words[3] = 0, s.bytes48[2] = uint8_t((s.bytes48[2] + 1) % 4);
    if (s.cell) s.cell = host.entry(cells, s.bytes48[2]);
}

// The rings around the dragged one and its target: 020B27E8, 020B2ACC.
inline void hideRing(Sprite& s) { s.wait = 1, hide(s); }

// 020B1B84, in the details.
inline void drawChosenName(const Sprite& s, const MovingScreen::Shown& who, const MovingHost& host) {
    if (who.name) host.screen.text(s.buffer, who.name, {2, 6, 1, 0, 0});
    host.show(s.buffer, 0x06403C00, 192);
}
constexpr uint32_t partTimes = 0x020B68B0, partCells = 0x020B68C8, colorTimes = 0x020B6970, colorCells = 0x020B697C;
} // namespace pictures

inline bool runMovingSprite(uint32_t callback, pictures::Sprite& s, MovingScreen& r, const MovingHost& host) {
    using namespace pictures;
    using S = MovingScreen;
    const auto& screen = host.screen;
    const auto& in = host.input;
    const int index = s.bytes48[0];
    const auto corner = [&](int x, int y) { s.words[0] = uint16_t(x), s.words[1] = uint16_t(y); };
    const auto signedHalf = [&](unsigned at) { return int16_t(screen.half(at)); };
    switch (callback) {
    // The nine places with their frames.
    case 0x020B12DC: {
        const unsigned color = speciesPalette(r, r.shown[r.placing].species, host);
        openFrame(s, 0x020BA204, screen.entry(0x020BA1E0, r.placing), color, screen);
        s.field38 = uint32_t(s.x), s.words[1] = uint16_t(color);
        s.bytes48[0] = 0, s.bytes48[1] = 1, s.bytes48[2] = uint8_t(r.placing);
        s.cell = s.buffer;
        return true;
    }
    case 0x020B1254:
        if (const auto& who = r.shown[s.bytes48[2]]; s.words[1] != who.species) {
            dye(s.buffer, s.buffer, palette(r, who, host), screen);
            s.words[1] = who.species;
        }
        return true;
    // The elements of the two in the chamber.
    case 0x020B2C58:
        s.words[0] = uint16_t(r.placing), s.words[1] = r.shown[r.placing].species;
        s.cell = screen.entry(0x020BA3A0, element(r, s.words[1], host));
        return true;
    case 0x020B2BF8:
        if (const auto species = r.shown[s.words[0]].species; species != s.words[1]) {
            s.cell = screen.entry(0x020BA3A0, element(r, species, host));
            s.words[1] = species;
        }
        return true;

    // The chosen one in the list, which is drawn larger with its name and level.
    case 0x020B1890: s.cell = 0x020B6800, r.chosen.x = int16_t(s.x >> 16), r.chosen.y = int16_t(s.y >> 16); return true;
    case 0x020B1840:
        if (!r.listed()) return s.cell = 0, true;
        s.cell = 0x020B6800;
        place(s, r.chosen.x, r.chosenY());
        return true;
    case 0x020B19E4:
        s.bytes48[0] = uint8_t(r.placing), s.bytes48[1] = 0;
        corner(s.bytes48[0] == 0 ? 20 : s.bytes48[0] == 1 ? 16 : 12, 22);
        s.cell = screen.entry(0x020BA250, 0);
        return true;
    case 0x020B18C0: {
        if (!r.listed()) return s.cell = 0, true;
        const unsigned level = r.shown[uint16_t(r.chosen.shown)].level;
        s.cell = screen.entry(0x020BA250, index == 0 ? level / 100 : index == 1 ? level % 100 / 10 : level % 10);
        place(s, r.chosen.x - s.words[0], r.chosenY() - s.words[1]);
        return true;
    }
    case 0x020B1B84:
        s.buffer = screen.buffer(192, 0x020BA284);
        drawChosenName(s, r.shown[9], host);
        s.words = {24, 20, r.shown[9].number, 0};
        s.cell = 0x020B6864;
        return true;
    case 0x020B1A60: {
        if (!r.listed()) return s.cell = 0, true;
        const auto& who = r.shown[unsigned(r.chosen.shown)];
        if (s.words[2] != who.number) {  // One frame clears the name and the next one draws the new one.
            if (!s.words[3]) {
                host.erase(s.buffer, 192);
                host.show(s.buffer, 0x06403C00, 192);
                s.words[3] = 1;
            } else {
                if (who.number) drawChosenName(s, who, host);
                s.words[2] = who.number, s.words[3] = 0;
            }
        }
        s.cell = 0x020B6864;
        place(s, r.chosen.x - s.words[0], r.chosenY() + s.words[1]);
        return true;
    }
    case 0x020B1D24: {
        openFrame(s, 0x020BA2A4, 0x020B6874, palette(r, r.shown[9], host), screen);
        s.cell = s.buffer, s.words[1] = r.shown[9].species;
        return true;
    }
    case 0x020B1C60: {
        if (!r.listed()) return s.cell = 0, true;
        const auto& who = r.shown[unsigned(r.chosen.shown)];
        if (who.species != s.words[1]) {
            dye(s.buffer, s.buffer, palette(r, who, host), screen);
            s.words[1] = who.species;
        }
        s.cell = s.buffer;
        place(s, r.chosen.x, r.chosenY());
        return true;
    }

    // The 20 icons of the list: a sign for a custom part and one for an own color.
    case 0x020B20A4: {
        s.bytes48[0] = uint8_t(r.placing);
        corner(s.bytes48[0] % 5 * 48 + 28, s.bytes48[0] / 5 * 48 + 100);
        s.words[3] = 0, s.bytes48[2] = 0, s.bytes48[3] = 2;
        place(s, s.words[0], s.words[1]);
        const unsigned k = r.icon(s.bytes48[0]);
        if (!r.shown[k].part()) s.cell = 0;
        else if (int(k) != r.chosen.shown) s.cell = 0x020B6890;
        else s.cell = 0x020B6898, place(s, r.chosen.x + 16, r.chosen.y - 22);
        return true;
    }
    case 0x020B1E5C: {
        // The set of cells: none, on the large chosen one, or on an icon. Both hide above the list.
        const unsigned k = r.icon(unsigned(index));
        const int y = r.chosenY();
        const bool large = r.listed() && int(k) == r.chosen.shown && y >= 64 && y <= 288;
        if (large) place(s, r.chosen.x + 16, y - 22);
        else place(s, s.words[0], s.words[1] - r.scroll % 48);
        s.bytes48[3] = uint8_t(r.shown[k].part() && (s.y >> 16) >= 96 ? (large ? 1 : 2) : 0);
        const uint32_t cells = partCells + 16 * s.bytes48[3];
        s.cell = screen.entry(cells, s.bytes48[2]);
        loop(s, partTimes, cells, screen);
        return true;
    }
    case 0x020B266C:
        s.bytes48[0] = uint8_t(r.placing);
        corner(s.bytes48[0] % 5 * 48, s.bytes48[0] / 5 * 48 + 132);
        s.words[3] = 0, s.bytes48[2] = 0, s.bytes48[3] = 2;
        place(s, s.words[0], s.words[1]);
        s.cell = r.shown[r.icon(s.bytes48[0])].color ? 0x020B6950 : 0;
        return true;
    case 0x020B2570:
        if (!(r.shown[r.icon(unsigned(index))].flags & 1)) s.cell = 0;
        else {
            s.cell = screen.entry(colorCells, s.bytes48[2]);
            place(s, s.words[0], s.words[1] - r.scroll % 48);
        }
        loop(s, colorTimes, colorCells, screen);
        return true;

    // Two seconds after the chosen one has come to rest a sign appears next to it.
    case 0x020B2354:
        s.bytes27[0] = 120, s.wait = 4;
        s.field38 = s.field3C = 0xFFFFFFFF;
        s.words[0] = uint16_t(s.y >> 16), s.cell = 0;
        return true;
    case 0x020B2260: {
        auto& left = s.bytes27[0];
        if ((r.pen & S::dragging) || !r.listed()) left = 120, s.cell = 0;
        else if (left && !--left) s.wait = 1, s.cell = 0x020B68F8;
        const auto x = uint32_t(int32_t(r.chosen.x)), y = uint32_t(r.chosenY());
        if (s.field38 != x || s.field3C != y) {
            left = 120, s.cell = 0;
            place(s, r.chosen.x - 24, r.chosenY());
            s.words[0] = uint16_t(s.y >> 16);
        }
        s.field38 = x, s.field3C = y;
        return true;
    }
    // While one is dragged, a mark shows its friend in the list.
    case 0x020B24EC: s.bytes48[0] = uint8_t(r.placing), s.words[0] = 1; return true;
    case 0x020B2388: {
        if (!(r.pen & S::dragging)) {
            s.words[0] = 1, hide(s);
            return true;
        }
        if (!s.words[0]) return true;
        s.words[0] = 0;
        const auto wanted = r.shown[10].friendNumber;
        if (!wanted) return true;
        const auto found = std::find(r.numbers.begin() + 1, r.numbers.begin() + 256, wanted);
        if (found == r.numbers.begin() + 256) return true;
        const int entry = int(found - r.numbers.begin());
        const bool chosen = r.listed() && entry == r.chosen.entry;
        const int x = chosen ? r.chosen.x + 16 : entry % 5 * 48 + 32;
        const int y = (chosen ? r.chosen.y - 8 : entry / 5 * 48 + 120) - r.scroll;
        if (y >= 96 && y < 256) play(s, 0x020BA2D4), place(s, x, y);
        return true;
    }

    // The first entry is the free place that takes one into the storage.
    case 0x020B2998:
        s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t(s.y >> 16);
        s.words[0] = s.words[2] = 0, s.cell = 0x020B6ADC;
        return true;
    case 0x020B28E8: {
        s.words[2] = uint16_t((s.words[2] + 1) % 56);
        const int y = int(s.field3C) - r.scroll;
        if (y > 72 && y < 216) s.cell = screen.entry(0x020BA368, s.words[2] / 14u), s.y = y * 65536;
        else s.cell = 0;
        return true;
    }

    // The arrows and the bar.
    case 0x020B1654: {
        const bool down = r.placing != 0;
        keepCorner(s);
        if (down) s.words[1] = uint16_t(s.words[1] - 2);
        s.words[2] = 16, s.words[3] = down ? 18 : 16;
        s.bytes48[2] = 0, s.bytes48[0] = down ? 1 : 0xFF, s.bytes48[1] = down;
        s.cell = down ? 0x020B67C0 : 0x020B67D8;
        return true;
    }
    case 0x020B1568:
        if (r.step != S::choose) s.bytes48[2] = 0;
        else if (in.touches()) {
            const int x = in.x - int16_t(s.words[0]), y = in.y - int16_t(s.words[1]);
            if (!r.pen && x >= 0 && x < s.words[2] && y >= 0 && y < s.words[3]) {
                s.bytes48[2] = 1, r.pen |= S::onArrow;
                screen.sound(1, 1);
                r.scroll = int16_t(stepped(r.scroll, int8_t(s.bytes48[0]), S::maximumScroll));  // 020B1464
                host.refill(r.scroll);
            }
        } else if (in.lifts()) s.bytes48[2] = 0, r.pen &= uint16_t(~S::onArrow);
        s.cell = screen.entry(0x020BA228 + 8 * s.bytes48[1], s.bytes48[2]);
        return true;
    case 0x020B1818: keepCorner(s), s.cell = 0x020B67E0; return true;
    case 0x020B16F4:
        if (r.pen & S::holdsBar) {
            s.cell = 0x020B67F0;
            if (in.lifts()) r.pen &= uint16_t(~S::holdsBar);
            else dragMovingBar(s, r, host);
        } else {
            s.cell = 0x020B67E0;
            if (r.step == S::choose && in.touches() && !(r.pen & S::onArrow) && std::abs(in.x - s.words[0]) <= 6 &&
                in.y >= 104 && in.y <= 182)
                r.pen |= S::holdsBar, dragMovingBar(s, r, host);
        }
        s.y = movingBar(r.scroll) * 65536;
        return true;

    // The dragged one, and a ring at the place that it comes from.
    case 0x020B11B0: {
        const unsigned color = speciesPalette(r, r.shown[10].species, host);
        openFrame(s, 0x020BA1C8, 0x020B669C, color, screen);
        s.cell = 0, s.words[1] = uint16_t(color);
        return true;
    }
    case 0x020B28D0: s.cell = 0, s.words[0] = 9, s.words[1] = 0; return true;
    case 0x020B2848: {
        const uint32_t row = 0x020B73B0 + 8 * uint32_t(int32_t(r.chosenPlace));  // x, y and the size of the ring
        const bool drags = r.pen & (S::dragging | S::moved);
        if (!drags && r.listed()) return hideRing(s), true;
        const unsigned frame = drags ? r.from.frame : screen.half(row + 4);
        if (frame != 9) s.wait = 1, s.cell = screen.entry(drags ? 0x020BA314 : 0x020BA32C, frame);
        if (r.listed()) place(s, r.chosen.x, r.chosenY());  // 020B2780
        else place(s, signedHalf(row), signedHalf(row + 2));
        return true;
    }
    // The ring at the place where it would go.
    case 0x020B2BE4: s.cell = 0, s.words[0] = 9; return true;
    case 0x020B2B0C: {
        const auto start = [&](unsigned frame) {  // 020B2AEC
            if (frame != 9) play(s, screen.entry(0x020BA378, frame));
        };
        if (r.pen & S::dragging) {
            if (!(r.pen & S::overPlace)) hideRing(s);
            else {
                if (r.to.frame != s.words[0]) start(r.to.frame);
                // 020B29CC. At the edges of the list it moves aside.
                if (r.toPlace == S::inList) {
                    if (r.to.entry == r.chosen.entry) place(s, r.chosen.x, r.chosenY());
                    else place(s, r.to.x, r.to.y);
                } else place(s, r.to.x + (r.to.entry % 5 == 0 ? -8 : r.to.entry % 5 == 4 ? 8 : 0), r.to.y);
            }
            s.words[0] = r.to.frame;
        } else if (r.pen & S::moved) {
            // For the list this reads behind the table of the places.
            const uint16_t frame = screen.half(0x020B73B4 + 8 * uint32_t(int32_t(r.toPlace)));
            if (r.to.frame != s.words[0]) start(r.toPlace == S::inList ? 5 : frame), s.words[0] = r.to.frame;
            r.to.frame = frame;
        } else hideRing(s);
        return true;
    }

    // The way back, which is lit in its last step.
    case 0x020B2DA0: keepCorner(s), s.words[2] = s.words[3] = 0, s.cell = 0x020B6C7C; return true;
    case 0x020B2CBC:
        if (r.step == S::choose) {
            const int x = uint16_t(in.x) - s.words[0], y = uint16_t(in.y) - s.words[1];
            if (!r.pen && ((in.touches() && x >= 0 && x <= 48 && y >= 0 && y < 21) || (in.keys & 2)))
                r.step = S::leave, screen.sound(1, 3);
        } else if (r.step == S::closed && s.words[3] != 1) s.words[3] = 1, play(s, 0x020B6C48);
        return true;
    // Yes and no: the selected answer blinks during its step.
    case 0x020B2E60: case 0x020B2E88:
        s.words[0] = uint16_t(r.placing), s.words[1] = callback == 0x020B2E88;
        if (callback == 0x020B2E88) s.words[2] = 1;
        hide(s);
        return true;
    case 0x020B2DD4:
        if (r.step != s.words[0] || r.answer != s.words[1]) hide(s), s.words[2] = 1;
        else if (s.words[2]) play(s, 0x020B6D00), s.words[2] = 0;
        return true;
    // The box of a message. A refusal goes away with a tap or a key.
    case 0x020B2F2C: s.cell = 0; return true;
    case 0x020B2EB8:
        if (r.message == 1 && (in.anyKey || in.touches())) r.message = 0;
        s.cell = r.message ? 0x020B6CD8 : 0;
        return true;
    default: return false;
    }
}

inline bool runMovingWindow(uint32_t callback, pictures::Window& w, const MovingScreen& r, const MovingHost& host) {
    using namespace pictures;
    const auto& screen = host.screen;
    constexpr unsigned box = 5120;
    // 020B0CEC: the level as three digits on layer 4.
    const auto level = [&](unsigned value) {
        const uint32_t memory = screen.word(0x02089D60);
        const unsigned digits[] = {value / 100, value % 100 / 10, value % 10};
        for (unsigned i = 0; i < 3; ++i) host.move(memory + 4480 + 32 * digits[i], memory + 32 * (w.row + i), 32);
    };
    // 020B0DE0
    const auto name = [&](const MovingScreen::Shown& who) {
        host.clear(w.field2C, 192);
        if (screen.half(who.name)) screen.text(w.field2C, who.name, {2, 192, 1, 0, 0});
        screen.queue(w.field2C, w.target, 192);
    };
    const auto close = [&] {
        host.clear(w.field2C, box);
        screen.queue(w.field2C, w.target, box);
        w.wait = 1, w.script = 0x020B6674;
    };
    const auto& who = r.shown[w.field3C % r.shown.size()];
    switch (callback) {
    case 0x020B0928:
        w.field3C = uint16_t(r.placing), w.field3E = r.shown[r.placing].species, w.size = 0;
        host.icon(w.field3E, w.layer, w.row);
        return true;
    case 0x020B08D4:
        if (w.field3E != who.species) host.icon(who.species, w.layer, w.row), w.field3E = who.species;
        return true;
    case 0x020B0EB8:
        w.field3C = uint16_t(r.placing), w.field3E = r.shown[r.placing].number;
        level(r.shown[r.placing].level);
        return true;
    case 0x020B0E5C:
        if (w.field3E != who.number) level(who.level), w.field3E = who.number;
        return true;
    case 0x020B0F54:
        w.field2C = screen.buffer(192, 0x020BA1A8);
        screen.font(2);
        w.field3C = uint16_t(r.placing), w.field3E = r.shown[r.placing].number;
        name(r.shown[r.placing]);
        return true;
    case 0x020B0EF8:
        if (w.field3E != who.number) name(who), w.field3E = who.number;
        return true;
    // Whether to leave without a fighter, with the two answers in their middle. 020B0834 adds it.
    case 0x020B09D4: {
        const int yes = host.width(0x4C9), no = host.width(0x4CA);
        w.field2C = screen.buffer(box, 0x020BA168);
        screen.message(w.field2C, 0x4C8, {0, 30, 6, 0, 0});
        screen.message(w.field2C, 0x4C9, {0, 30, 6, 44 - yes / 2, 28});
        screen.message(w.field2C, 0x4CA, {0, 30, 6, 164 - no / 2, 28});
        screen.queue(w.field2C, w.target, box);
        return true;
    }
    case 0x020B097C:
        if (!r.message) close();
        return true;
    // Why one cannot move, by the refusal in `placing`. 020B0884 adds it.
    case 0x020B0C10:
        w.field2C = screen.buffer(box, 0x020BA17C);
        screen.message(w.field2C, screen.word(0x020B6684 + 4 * r.placing), {0, 30, 6, 0, 0});
        screen.queue(w.field2C, w.target, box);
        return true;
    case 0x020B0B88:
        if (!r.message || host.input.anyKey || host.input.touches()) close();
        return true;
    default: return false;
    }
}

} // namespace spectrobes::incubator
