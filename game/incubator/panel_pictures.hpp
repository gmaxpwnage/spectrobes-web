// The small panels of the incubator (overlay 2): the way back, the question and the answers of the scenes
// for the evolution ("Seq_VR_muta", 020A4AF4), the custom part (020ACA94) and the chamber (020A9FF8 and
// 020A9EF0), the messages over the chamber (020A87DC, 020A8830, 020A887C) and a panel of three digits.
#pragma once

#include "mineral_pictures.hpp"

namespace spectrobes::incubator {

// What the panels read and change of a scene's data. Each scene has its own layout.
struct Panel {
    enum Step : uint8_t { choose = 1, ask = 2, accepted = 3, back = 4, confirmed = 5 };
    uint16_t step = 0;     // +2 as a byte in the evolution, +6 in the chamber
    uint8_t busy = 0;      // +1 in the evolution
    uint8_t leaving = 0;   // +0 in the chamber and with the parts
    uint8_t closed = 0;    // +1 with the parts
    uint16_t kind = 0;     // +0 of the record's own data: which three pictures
    int16_t picture = 0;   // +2 of it
    uint8_t second = 0;    // +3 of it: the lower place of the chamber
    uint32_t choice = 0;   // a small number instead of data
};

struct PanelHost {
    pictures::ScreenHost screen;
    std::function<void()> fadeOut;                                             // 02010A88 with 1
    std::function<void(uint32_t at, unsigned bytes)> erase;                    // 020426A4 with 0
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> show;      // 02042738
    std::function<void(uint32_t to, unsigned bytes)> blank;                    // 02042554 with 0
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> move;      // 02042568
    std::function<void()> dismissed;                                           // clears 020BA428
    pictures::Input input;

    uint32_t tiles(uint32_t layer, unsigned tile) const { return screen.word(0x02089CF0 + 28 * layer) + 32 * tile; }
};

inline constexpr pictures::Placement evolutionPanel[] = {
    // 020A4AF4
    {pictures::Placement::sprite, screens::upper, 216, 0, 0x020B992C},
    {pictures::Placement::sprite, screens::upper, 184, 120, 0x020B9944},
    {pictures::Placement::sprite, screens::upper, 160, 160, 0x020B9998, 0, 8},
    {pictures::Placement::sprite, screens::upper, 128, 112, 0x020B9950},
    {pictures::Placement::sprite, screens::upper, 128, 112, 0x020B9938},
    {pictures::Placement::sprite, screens::upper, 128, 98, 0x020B99CC},
    {pictures::Placement::sprite, screens::upper, 4, 109, 0x020B9980},
    {pictures::Placement::sprite, screens::upper, 4, 133, 0x020B9980, 0, 1},
    {pictures::Placement::sprite, screens::upper, 4, 157, 0x020B9980, 0, 2},
    {pictures::Placement::sprite, screens::upper, 24, 110, 0x020B99A4, 0, 10},
    {pictures::Placement::sprite, screens::upper, 24, 134, 0x020B9974, 0, 10},
    {pictures::Placement::sprite, screens::upper, 24, 158, 0x020B995C, 0, 10},
    {pictures::Placement::sprite, screens::upper, 128, 98, 0x020B99C0},
};
inline constexpr pictures::Placement partPanel[] = {
    // 020ACA94
    {pictures::Placement::sprite, screens::upper, 216, 0, 0x020B9C3C},
    {pictures::Placement::sprite, screens::upper, 152, 160, 0x020B9C54},
    {pictures::Placement::sprite, screens::upper, 220, 128, 0x020B9C48, 0, 8},
    {pictures::Placement::sprite, screens::upper, 4, 109, 0x020B9C94},
    {pictures::Placement::sprite, screens::upper, 4, 133, 0x020B9C94, 0, 1},
    {pictures::Placement::sprite, screens::upper, 4, 157, 0x020B9C94, 0, 2},
    {pictures::Placement::sprite, screens::upper, 24, 110, 0x020B9C70, 0, 5340},
    {pictures::Placement::sprite, screens::upper, 24, 134, 0x020B9CA0, 0, 5340},
    {pictures::Placement::sprite, screens::upper, 24, 158, 0x020B9CAC, 0, 5340},
};
inline constexpr pictures::Placement chamberPanel[] = {
    // 020A9FF8
    {pictures::Placement::sprite, screens::upper, 216, 0, 0x020B9B34},
    {pictures::Placement::sprite, screens::upper, 192, 112, 0x020B9B58},
    {pictures::Placement::sprite, screens::upper, 21, 3, 0x020B9B4C, 0, 4948},
    {pictures::Placement::sprite, screens::upper, 8, 24, 0x020B9B40, 0, 4872},
};
// 020A9EF0: two names of the chamber and the one that it follows, then its number if there is one.
inline constexpr pictures::Placement chamberWindows[] = {
    {pictures::Placement::window, 4, 0, 64, 0x020B9B64, 0, 4900},
    {pictures::Placement::window, 4, 0, 72, 0x020B9B64, 0, 4924},
    {pictures::Placement::window, 4, 0, 80, 0x020B9B7C, 0, 4948},
    {pictures::Placement::window, 4, 0, 89, 0x020B9B70, 0, 4948},
};

namespace pictures {
// The button for the way back is 48 by 21 pixels (020A56B0, 020AB264, 020AD7E8).
inline bool goesBack(const Sprite& s, const Input& in) {
    const int x = uint16_t(in.x) - s.words[0], y = uint16_t(in.y) - s.words[1];
    return (in.touches() && x >= 0 && x < 48 && y >= 0 && y < 21) || (in.keys & 2);
}
inline bool hits(const Sprite& s, const Input& in) {
    const auto x = uint16_t(in.x), y = uint16_t(in.y);
    return x >= s.field38 && x <= s.field38 + 64 && y >= s.field3C && y <= s.field3C + 32;
}
inline void turnOff(Sprite& s) { hide(s), s.wait = 0; }
} // namespace pictures

inline bool runPanelSprite(uint32_t callback, pictures::Sprite& s, Panel& r, const PanelHost& host) {
    using namespace pictures;
    const auto& screen = host.screen;
    const auto& in = host.input;
    const auto lineOf = [&](unsigned line, uint32_t kinds, uint32_t cells) {
        const uint32_t at = kinds + 3 * r.kind + line;
        s.words[0] = uint16_t(line);
        s.cell = screen.entry(cells, uint8_t(screen.half(at & ~1u) >> (at & 1 ? 8 : 0)));
    };
    switch (callback) {
    // Back, in the evolution, the chamber and with the parts.
    case 0x020A57C4: case 0x020AB36C: case 0x020AD924:
        keepCorner(s);
        if (callback != 0x020A57C4) s.words[2] = 0;
        s.words[3] = 0;
        s.cell = callback == 0x020A57C4 ? 0x020B5140 : callback == 0x020AB36C ? 0x020B63FC : 0x020B6564;
        return true;
    case 0x020A570C: case 0x020AB2C0:
        if (r.step != Panel::choose || s.words[3] == 1 || (callback == 0x020A570C && r.busy) || !goesBack(s, in)) return true;
        play(s, callback == 0x020A570C ? 0x020B5128 : 0x020B63E4);
        s.words[3] = 1, r.step = Panel::back;
        if (callback == 0x020AB2C0) r.leaving = 1;
        screen.sound(1, 3);
        return true;
    case 0x020AD844:
        if (r.closed) return true;
        if (s.words[3] == 1) {
            if (++s.words[2] == 30) r.closed = 1, host.fadeOut();
        } else if (!r.leaving && goesBack(s, in)) {
            play(s, 0x020B654C);
            r.leaving = 1, s.words[3] = 1;
            screen.sound(1, 3);
        }
        return true;

    // The button that starts the evolution. A tap next to it means no.
    case 0x020A5958: case 0x020AB51C:
        s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t(s.y >> 16);
        s.words[0] = 0, s.cell = 0;
        if (callback == 0x020A5958) turnOff(s);
        return true;
    case 0x020A57F4:
        if (r.step == Panel::accepted) return true;
        if (r.step != Panel::ask) return turnOff(s), s.words[0] = 0, true;
        s.cell = 0x020B5178;
        {
            // The keys only count from the second frame on, and B wins.
            const bool keys = !in.touches() && s.words[0];
            const bool yes = in.touches() ? hits(s, in) : keys && (in.keys & 1), no = in.touches() ? !yes : keys && (in.keys & 2);
            if (yes) r.step = Panel::accepted, play(s, 0x020B51B8), screen.sound(1, 2);
            if (no) r.step = 0, screen.sound(1, 3);
        }
        s.words[0] = 1;
        return true;
    // The same in the chamber, where the keys count at once.
    case 0x020AB3D0: {
        if (r.step != Panel::accepted) return true;
        s.cell = 0x020B650C;
        if (s.words[0]) return true;
        const bool yes = in.touches() ? hits(s, in) : in.keys & 1, no = in.touches() ? !yes : (in.keys & 2) != 0;
        if (yes) play(s, 0x020B6514), s.words[0] = 1, r.step = Panel::confirmed, screen.sound(1, 2);
        if (no) s.cell = 0, r.step = 0, screen.sound(1, 3);
        return true;
    }
    // Two effects that run while the question is open.
    case 0x020A59F8: case 0x020A5A7C: s.words[0] = 0, s.wait = 0, s.script = idle; return true;
    case 0x020A5990: case 0x020A5A14:
        if (r.step != Panel::ask && r.step != Panel::accepted) turnOff(s), s.words[0] = 1;
        else if (s.words[0]) play(s, callback == 0x020A5990 ? 0x020B5700 : 0x020B5658), s.words[0] = 0;
        return true;
    case 0x020A5BD0: play(s, 0x020B6098); return true;
    case 0x020A5BE8: play(s, 0x020B6038); return true;

    // A title, and three lines with a sign and a text.
    case 0x020A5A98: case 0x020A5AB4: s.cell = screen.word(0x020B99B0 + 4 * r.picture); return true;
    case 0x020AD958: case 0x020AD974: s.cell = screen.word(0x020B9C60 + 4 * r.picture); return true;
    case 0x020AD990: return true;
    case 0x020AD994: s.cell = 0x020B65AC; return true;
    case 0x020A5BB8: s.cell = screen.entry(0x020B9968, r.choice); return true;
    case 0x020ADA8C: s.cell = screen.entry(0x020B9C7C, r.choice); return true;
    case 0x020A5AD0: lineOf(s.words[0], 0x020B58D8, 0x020B998C); return true;
    case 0x020A5B7C: lineOf(0, 0x020B58D8, 0x020B998C); return true;
    case 0x020A5B40: lineOf(1, 0x020B58D8, 0x020B998C); return true;
    case 0x020A5B04: lineOf(2, 0x020B58D8, 0x020B998C); return true;
    case 0x020AD9A4: lineOf(s.words[0], 0x020B6604, 0x020B9C88); return true;
    case 0x020ADA50: lineOf(0, 0x020B6604, 0x020B9C88); return true;
    case 0x020ADA14: lineOf(1, 0x020B6604, 0x020B9C88); return true;
    case 0x020AD9D8: lineOf(2, 0x020B6604, 0x020B9C88); return true;
    // Which of the two in the chamber it is about. The second one blinks.
    case 0x020AB3A0:
        if (r.second) play(s, 0x020B6494);
        else s.cell = 0x020B6434;
        return true;
    default: return false;
    }
}

// 02097170: three digits for one of several values. A setup finds the value and the digit in `value`.
inline bool runDigit(uint32_t callback, pictures::Sprite& s, uint8_t value, const pictures::ScreenHost& host) {
    auto& shown = s.bytes48[0];
    const auto digit = [&] {
        const uint32_t at = 0x020B7478 + 3 * shown + s.bytes48[1];
        const unsigned cell = uint8_t(host.half(at & ~1u) >> (at & 1 ? 8 : 0));
        s.cell = host.word(0x020B7454 + 4 * (cell - 1));
    };
    switch (callback) {
    // The original divides by 4 instead of 3. The first frame puts that right.
    case 0x02095FA0: shown = value / 4, s.bytes48[1] = value % 3, digit(); return true;
    case 0x02095F54:
        if (shown != value) shown = value, digit();
        return true;
    case 0x02095F30: shown = value, s.cell = host.entry(0x020B7460, shown); return true;
    case 0x02095F04:
        if (shown != value) shown = value, s.cell = host.entry(0x020B7460, shown);
        return true;
    default: return false;
    }
}

// The names of the chamber and the number behind them. `text` is where the name is, and `number`
// is what the panel shows for the chosen place.
inline bool runPanelWindow(uint32_t callback, pictures::Window& w, uint32_t text, unsigned number, const PanelHost& host) {
    const auto& screen = host.screen;
    const uint32_t to = host.tiles(w.layer, w.row);
    // 020AB7A0. A text that starts with 16 is empty.
    const auto name = [&] {
        host.erase(w.field2C, 256);
        if (screen.half(text) != 16) screen.text(w.field2C, text, {2, 8, 1, 0, 0});
        host.show(w.field2C, to, 256);
    };
    // 020AB6A4: two digits, the first one only if it is not zero.
    const auto digits = [&] {
        const uint16_t values[] = {uint16_t(number / 10 ? number / 10 | 16 : 0), uint16_t(number % 10 | 16), 0xFFFF};
        host.erase(w.field2C, 64);
        screen.insertNumber(values, 3);
        screen.text(w.field2C, 0, {2, 2, 1, 0, 0});
        host.show(w.field2C, to, 64);
    };
    switch (callback) {
    case 0x020AB654: case 0x020AB5F4: w.field2C = screen.buffer(256, 0x020B9BA0), name(); return true;
    case 0x020AB5BC: name(); return true;
    case 0x020AB568: w.field2C = screen.buffer(64, 0x020B9B88), digits(); return true;
    case 0x020AB544: digits(); return true;
    default: return false;
    }
}

// A message over the chamber, which `open` closes when it becomes 0. The names in it were set before.
inline bool runChamberMessage(uint32_t callback, pictures::Window& w, uint8_t open, const PanelHost& host) {
    constexpr unsigned bytes = 4480;
    const uint32_t to = host.tiles(4, w.row);
    const auto start = [&](unsigned message, uint32_t tag) {
        w.field2C = host.screen.buffer(bytes, tag);
        host.screen.message(w.field2C, message, {0, 30, 6, 0, 0});
        host.move(w.field2C, to, bytes);
    };
    switch (callback) {
    case 0x020A8B18: start(0x4C0, 0x020B9A88); return true;
    case 0x020A8C24: start(0x4C2, 0x020B9A88); return true;
    case 0x020A8D44: start(0x4C1, 0x020B9A9C); return true;
    case 0x020A8AB8: case 0x020A8BC4: case 0x020A8CD4:
        if (open) return true;
        host.blank(w.field2C, bytes);
        host.move(w.field2C, to, bytes);
        w.wait = 1, w.script = 0x020B6370;
        if (callback == 0x020A8CD4) host.dismissed();
        return true;
    default: return false;
    }
}

} // namespace spectrobes::incubator
