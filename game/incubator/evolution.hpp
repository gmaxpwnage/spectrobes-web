#pragma once

// A partner who changes: the player rubs it until it glows, then it evolves,
// or takes on another color or part. 020A5C00, scene Seq_VR_muta of overlay 2.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <utility>

namespace spectrobes::incubator {

struct Dot {
    int x = 0, y = 0;
};

// Rubbing uncovers a second picture of the partner below the first one, with a
// round brush along the way of the pen.
namespace glow {

constexpr bool covers(Dot at) { return at.x >= 91 && at.x <= 165 && at.y >= 40 && at.y <= 160; }

// 020A6C1C. Calls `dab` for each pixel of the line, in the direction in which
// its longer side grows.
template<class Dab>
void stroke(Dot a, Dot b, Dab&& dab) {
    const int width = std::abs(a.x - b.x), height = std::abs(a.y - b.y);
    const bool wide = width > height;
    if (wide ? a.x > b.x : a.y > b.y) std::swap(a, b);
    const int longer = std::max(width, height), shorter = std::min(width, height);
    const int side = (wide ? a.y < b.y : a.x < b.x) ? 1 : -1;
    for (int i = 0, rest = longer / 2; i <= longer; ++i) {
        if (covers(a)) dab(a);
        rest -= shorter;
        const bool aside = rest < 0;
        if (aside) rest += longer;
        a.x += wide ? 1 : aside ? side : 0;
        a.y += wide ? aside ? side : 0 : 1;
    }
}

// 020A6E9C. A square of eight pixels without the outermost three of each corner.
template<class Pixel>
void dab(Dot center, Pixel&& pixel) {
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const bool corner = (x < 2 || x > 5) && (y < 2 || y > 5);
            const bool edge = x == 0 || x == 7 || y == 0 || y == 7;
            if (!corner || !edge) pixel(Dot{center.x - 4 + x, center.y - 4 + y});
        }
    }
}

// 020A6FC0. One pixel of the picture that shows (tiles of layer 5, map 15) takes the color of the hidden one (tiles of layer 7,
// map 17), of which a tile can be turned over. The tables 020B613C and 020B6154 turn the place within a tile.
// `half(layer, cell)` reads the maps, `tile(layer, byte)` and `set(byte, value)` the tiles, with two pixels in each byte.
template<class Half, class Tile, class Set>
void reveal(Dot at, Half&& half, Tile&& tile, Set&& set) {
    const unsigned x = unsigned(at.x), y = unsigned(at.y), cell = (x / 8 + y / 8 * 32) & 0xFFFF;
    const uint16_t shown = half(15, cell), hidden = half(17, cell);
    const bool across = hidden & 0x400, down = hidden & 0x800;
    const unsigned inX = across ? 7 - x % 8 : x % 8, inY = down ? 7 - y % 8 : y % 8;
    const unsigned to = (shown & 0x3FFu) * 32 + y % 8 * 4 + x % 8 / 2;
    const unsigned color = tile(7, (hidden & 0x3FFu) * 32 + inY * 4 + inX / 2) >> (inX % 2 * 4) & 15;
    const unsigned old = tile(5, to);
    set(to, uint8_t(x % 2 ? (old & 0x0F) | color << 4 : (old & 0xF0) | color));
}

} // namespace glow

// The host supplies sound(id), music(id), spark(index, dot), dab(dot),
// change() and tell(). `change` applies the change to the chamber and shows the
// new look, while the screens are white. `tell` writes what has changed.
class Evolution {
public:
    template<class Host>
    explicit Evolution(Host& host) { host.sound(startSound); }

    static constexpr int startSound = 148, rubbedSound = 145, closeSound = 2, changeMusic = 53;
    static constexpr int sparks = 4;

    enum class Step : uint8_t { arriving, rubbing, pausing, whitening, revealing, turning, telling, leaving, closed };

    struct Input {
        // The pen as the hardware reports it, in this frame and the one before.
        bool down = false, wasDown = false;
        Dot pen, before;
        bool confirm = false; // Button A or a tap.
        bool any = false;     // Any button or a tap.
    };

    Step step() const { return current; }
    // Both screens, from 0 to 31: white on the way to the change, or else black.
    int cover() const { return covered; }
    bool hintVisible() const { return hint != Hint::hidden; }
    // The partner and the screen tremble sideways when the player stops too early,
    // two frames to each side.
    int tremble() const { return !trembled ? 0 : trembled / 2 % 2 ? -1 : 1; }
    uint16_t angle() const { return turned; }

    template<class Host>
    void update(const Input& input, Host& host) {
        switch (current) {
        case Step::arriving: // 020A6258
            if (uncovering()) hint = Hint::opening, advance();
            break;
        case Step::rubbing: // 020A6168
            if (hint == Hint::hidden && rub(input, host)) host.sound(rubbedSound), advance();
            settle();
            break;
        case Step::pausing: // 020A6120
            // Meant to last for 60 frames, but its counter still holds the 720 of the hint.
            advance();
            break;
        case Step::whitening: // 020A6030
            if (covering()) host.change(), host.music(changeMusic), advance();
            break;
        case Step::revealing: // 020A5F84
            if (uncovering()) advance();
            break;
        case Step::turning: // 020A5F48
            if (input.confirm) host.tell(), advance();
            turn();
            break;
        case Step::telling: // 020A5F04
            if (input.confirm) host.sound(closeSound), advance();
            turn();
            break;
        case Step::leaving: // 020A61B8
            if (covering()) advance();
            break;
        case Step::closed: return;
        }
        waitForHint(input);
    }

private:
    static constexpr int whole = 31;
    static constexpr int hintFrames = 720, longestRub = 1800, shortestRub = 12, wayToRub = 32, trembleFrames = 8;
    enum class Hint : uint8_t { hidden, opening, open };
    enum class Touch : uint8_t { none, rubbing, trembling };

    Step current = Step::arriving;
    Hint hint = Hint::hidden;
    Touch touch = Touch::none;
    int covered = whole, hintLeft = 0, trembled = 0, spark = 0;
    uint16_t turned = 0;

    // Since the pen came down: the last corner of its way, and how far it went
    // over the partner.
    struct Rub {
        Dot corner;
        int frames = 0, way = 0;
    } rubbed;

    void advance() { current = Step(uint8_t(current) + 1); }
    void turn() { turned = uint16_t(turned + 182); }

    bool uncovering() {
        if (!covered) return true;
        --covered;
        return false;
    }
    bool covering() {
        if (covered == whole) return true;
        ++covered;
        return false;
    }

    // 020A89A4. The hint stays for twelve seconds, or until the player reacts.
    void waitForHint(const Input& input) {
        if (hint == Hint::hidden) return;
        if (hint == Hint::opening) hintLeft = hintFrames, hint = Hint::open;
        else --hintLeft;
        if (!hintLeft || input.any) hint = Hint::hidden;
    }

    // 020A66E4
    template<class Host>
    void glitter(Dot at, Host& host) {
        spark = (spark + 1) % sparks;
        host.spark(spark, at);
    }

    // 020A631C. True when the player has rubbed enough.
    template<class Host>
    bool rub(const Input& input, Host& host) {
        if (input.wasDown) {
            follow(input.before, host);
            if (input.down) glow::stroke(input.pen, input.before, [&](Dot at) { host.dab(at); });
            if (rubbed.way > wayToRub) return !input.down || rubbed.frames >= shortestRub;
            if (!input.down) {
                rubbed = {};
                if (touch == Touch::rubbing) touch = Touch::trembling, trembled = 0;
            }
        } else if (input.down) {
            rubbed.corner = input.pen;
            if (input.pen.x >= 91 && input.pen.x <= 165 && input.pen.y >= 32 && input.pen.y <= 160) {
                glitter(input.pen, host);
                touch = Touch::rubbing;
            }
        }
        return false;
    }

    // 020A7190. Looks at the pen every other frame.
    template<class Host>
    void follow(Dot at, Host& host) {
        if (rubbed.frames == longestRub) {
            rubbed = {};
            return;
        }
        const int x = at.x - rubbed.corner.x, y = at.y - rubbed.corner.y;
        if (rubbed.frames++ % 2 || (std::abs(x) <= 4 && std::abs(y) <= 4)) return;
        rubbed.corner = at;
        if (!glow::covers(at)) return;
        rubbed.way += int(std::sqrt(x * x + y * y));
        glitter(at, host);
    }

    // 020A65E0
    void settle() {
        if (touch == Touch::rubbing) return;
        if (touch == Touch::trembling && trembled < trembleFrames) {
            ++trembled;
            return;
        }
        trembled = 0;
        touch = Touch::none;
    }
};

} // namespace spectrobes::incubator
