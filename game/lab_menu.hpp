#pragma once

// The menus of the ship's lab and of the Mobile: entries that stand in a ring,
// of which the one in front can be chosen. A marker on a map shows where it
// leads, and the map scrolls with it. Two scenes of overlay 6 hold a copy of
// the same code: Seq_Labo at 020ABF48 and Seq_Mobile at 020B2334.

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>

namespace spectrobes {

// Entries are numbered from 1, number 0 is the way back.
struct MenuPage {
    static constexpr int leave = 3, nowhere = 7;

    int count;                  // Entries in the ring, 2 or 4.
    std::array<int, 5> place;   // Number of a place on the map, 0 for its middle.
    std::array<int, 5> next;    // The page behind an entry, or `leave`.
    std::array<bool, 5> open;   // The others are refused.
    int turns;                  // By how many entries the ring spins when the page opens,
    int turnsBack;              // and the one before it, on the way back from here.
};

struct MenuPages {
    std::array<MenuPage, 3> pages;
    int glowFrames;  // Until the glow of the entry that was in front is gone.
    bool quietExit;  // No sound of turning when the ring leaves.
};

// 020D19A8, 020D9C40, 020D9E50, 020D9A68 and 020D9C60. Nothing leads to the last page.
inline constexpr MenuPages labPages{{{
    {4, {0, 1, 3, 4, 2}, {3, 3, 3, 3, 1}, {false, true, true, true, false}, 1, 3},
    {4, {0, 1, 3, 4, 2}, {0, 3, 3, 3, 3}, {false, true, true, true, true}, 3, 1},
    {2, {0, 6, 5, 7, 7}, {1, 3, 3, 3, 3}, {}, 0, 0},
}}, 24, false};

// 020D22CC, 020D9FD8, 020DA088, 020D9EB0 and 020D9FEC
inline constexpr MenuPages mobilePages{{{
    {4, {0, 1, 3, 4, 2}, {3, 1, 3, 3, 3}, {false, false, true, true, true}, 1, 3},
    {2, {0, 6, 5, 7, 7}, {0, 3, 3, 3, 3}, {false, true, true, false, false}, 1, 4},
    {},
}}, 32, true};

struct MenuPoint {
    int x = 0, y = 0;
    MenuPoint operator+(MenuPoint b) const { return {x + b.x, y + b.y}; }
    // A sixteenth of the way.
    MenuPoint stepTo(MenuPoint b) const { return {(b.x - x) / 16, (b.y - y) / 16}; }
};

// The host supplies sound(id).
class LabMenu {
public:
    static constexpr int acceptSound = 2, cancelSound = 3, refuseSound = 4, turnSound = 139;
    static constexpr int wayBack = 5;

    using Point = MenuPoint;
    struct Input {
        Point pen;
        bool pressed = false, released = false; // The pen, in this frame.
        bool confirm = false, cancel = false;   // Buttons A and B, in this frame.
        bool left = false, right = false;       // Held.
        unsigned entries = 0;                   // One bit for each entry under the pen.
    };

    enum class Ring : uint8_t { growing, opening, spinning, ready, leaving, closed };

    // `turns` is the one of the page, or `turnsBack` of the page after it.
    LabMenu(const MenuPages& menu, int page, int turns)
        : pages(menu.pages), glowFrames(menu.glowFrames), quietExit(menu.quietExit), current(page), wanted(page), turnsToFront(turns) {
        layOut();
    }

    Ring ring() const { return state; }
    int page() const { return current; }
    // The entry in front, 0 while the ring turns. The marker follows later.
    int front() const { return inFront; }
    int marked() const { return shown; }
    // The entry whose text is visible.
    std::optional<int> described() const { return text; }
    Point marker() const { return mark.at; }
    Point scroll() const { return map.at; }
    uint16_t angle(int entry) const { return angles[unsigned(entry)]; }
    bool pushed(int entry) const { return pushes[unsigned(entry)] != 0; }
    int size() const { return grown; }             // Of the entries, up to `fullSize`.
    static constexpr MenuPoint placeOnMap(int place) { return places[unsigned(place)]; }
    int slide() const { return position; }         // Of the whole ring.
    // After it has closed: the entry that was chosen, or `wayBack`.
    int chosen() const { return *choice; }
    bool decided() const { return choice.has_value(); }  // The ring will not come back.

    // For the pictures.
    enum class Panel : uint8_t { showing, starting, moving, closing, closed };
    Panel panelStep() const { return panel; }
    int way() const { return slideDirection; }           // Which way the ring left last.
    int pushDepth(int entry) const { return pushes[unsigned(entry)]; }
    int slot(int entry) const { return slots[unsigned(entry)]; }
    bool turning() const { return turn != Turn::starting; }
    bool folding() const { return exit == Exit::folding; }
    bool pressing() const { return pressesName; }        // The name of the entry is held down.
    bool cursorRuns() const { return usable; }
    // What happened in the last update.
    struct Marks {
        bool turns = false, settles = false, chooses = false, blinks = false, closes = false;
        Panel panel = Panel::showing;                    // What it did, and what it saw then:
        bool pressed = false, turning = false;
        Ring ring = Ring::growing;
        int way = 1;                                     // The map moves the way the ring left last.
        int glows = none, fades = none, darkens = none;  // Entries whose glow comes, goes or is gone.
    };
    const Marks& marks() const { return happened; }

    static constexpr int fullSize = 0x4999;

    template<class Host>
    void update(const Input& input, Host& host) {
        happened = {};
        control(input, host);
        happened.way = slideDirection;
        moveMap();
        movePanel(input, host);
        moveRing(input, host);
        if (fadeRuns) fade -= fadeStep;
        if (!--pictureLeft) pictureLeft = pictureFrames;
    }

private:
    static constexpr int none = 5, undecided = 255;
    static constexpr int turnSpeed = 1820; // Ten degrees per frame.
    static constexpr int resting = -36864, frontAngle = 270;
    // 020D1970 and 020D1890
    static constexpr std::array<Point, 8> places{{{128, 96}, {64, 144}, {192, 144}, {64, 48}, {192, 48}, {128, 144}, {128, 48}}};
    static constexpr std::array<Point, 8> scrolls{{{128, 160}, {192, 112}, {64, 112}, {192, 208}, {64, 208}, {128, 112}, {128, 208}}};

    struct Glide {
        Point at, step;
        // True when it has arrived.
        bool move(Point to) {
            at = at + step;
            if (std::abs(at.x - to.x) > std::abs(step.x) || std::abs(at.y - to.y) > std::abs(step.y)) return false;
            at = to;
            return true;
        }
    };
    enum class Map : uint8_t { resting, starting, moving };
    enum class Turn : uint8_t { starting, turning, done };
    enum class Exit : uint8_t { away, folding, folded, changed };

    std::array<MenuPage, 3> pages;
    int glowFrames;
    bool quietExit;
    int current, wanted;
    int turnsToFront;
    std::optional<int> choice, text;

    // What the player did last.
    bool confirmed = false, goesBack = false, holdsButton = false;
    bool cancelled = false, turnedAway = false;
    int blinks = 0;
    static constexpr int pictureFrames = 4;
    int pictureLeft = 2;  // Of the button at the top, whose first picture comes a frame after the menu.

    // The marker, always by way of the middle.
    Panel panel = Panel::showing;
    Glide mark{places[0], {}};
    int shown = 0;
    bool usable = false;    // Not before the marker has moved once.
    bool atOnce = false;
    int waited = 0;
    Map mapState = Map::resting;
    Glide map{scrolls[0], {}};

    Ring state = Ring::growing;
    int inFront = 0;
    std::array<int, 5> slots{};          // 0 is in front.
    std::array<uint16_t, 5> angles{};
    std::array<int, 5> pushes{};
    int ringAngle = 0, framesPerEntry = 0;
    int grown = 0, backdrop = 0;

    // A turn of the ring.
    Turn turn = Turn::starting;
    int framesLeft = 0, speed = 0, direction = 0, rounds = 0, steps = 0;
    int nextFront = 0;
    int wish = 0;           // Where the entry under the pen would go: 1, -1, or 0 if it is in front.
    bool settles = false;
    bool holdsEntry = false;
    int pressedEntry = 0;
    Point pressedAt{undecided, undecided};

    // The glow of the entry that was in front.
    int glowing = none, fading = none, fade = 0, fadeStep = 1;
    bool fadeStarts = false, fadeRuns = false;

    Exit exit = Exit::away;
    int slideDirection = 1, position = resting;
    bool arrived = true;
    bool pressesName = false;
    Marks happened;

    const MenuPage& menu() const { return pages[unsigned(current)]; }
    int place(int entry) const { return menu().place[unsigned(entry)]; }

    // 020ACD08
    template<class Host>
    void control(const Input& input, Host& host) {
        const bool busy = panel != Panel::showing || mapState != Map::resting || !usable || turn != Turn::starting || fading != none;
        if (busy) return text.reset();
        text = shown;
        if (!cancelled && !goesBack) {
            if (holdsButton) holdButton(input);
            else if (input.pressed && onButton(input.pen) && !confirmed) holdsButton = pressesName = true;
        }
        if (!confirmed) {
            if (input.cancel) return cancel(host);
            if (goesBack) {
                goesBack = false;
                panel = Panel::closing;
                atOnce = true;
                slideDirection = -1;
                return;
            }
        }
        if (!cancelled && !goesBack) {
            if (input.confirm && shown) confirmed = true;
            if (confirmed) choose(host);
        }
        confirmed = false;
    }

    template<class Host>
    void cancel(Host& host) {
        cancelled = true;
        turnedAway = false;
        host.sound(cancelSound);
    }

    template<class Host>
    void choose(Host& host) {
        const int next = menu().next[unsigned(shown)];
        if (next == MenuPage::leave && !menu().open[unsigned(shown)]) return host.sound(refuseSound);
        if (next == MenuPage::leave) {
            choice = shown;
        } else {
            wanted = next;
            turnsToFront = pages[unsigned(next)].turns;
        }
        host.sound(acceptSound);
        host.sound(acceptSound); // The original asks for it twice, too.
        panel = Panel::closing;
        happened.chooses = true;
        waited = 0;
    }

    // The button below the ring with the name of the entry in front.
    static bool onButton(Point pen) { return pen.x >= 64 && pen.x < 192 && pen.y >= 152 && pen.y < 192; }

    // 020AD030. Pulling the pen out of it to one side turns the ring.
    void holdButton(const Input& input) {
        if (input.released) {
            holdsButton = pressesName = false;
            if (onButton(input.pen)) confirmed = true, pushes[unsigned(pressedEntry)] = 0;
            else settles = true;
        } else if (input.pen.x > 192 || input.pen.x < 64) {
            holdsButton = pressesName = false;
            wish = input.pen.x > 128 ? -1 : 1;
            turnBy(wish, 1);
        }
    }

    void turnBy(int way, int entries) {
        direction = way;
        steps = entries;
        rounds = 1;
        speed = turnSpeed;
        framesLeft = framesPerEntry * entries;
    }

    // 020B167C
    void moveMap() {
        switch (mapState) {
        case Map::resting:
            if (shown != inFront) mapState = Map::starting;
            break;
        case Map::starting:
            map.step = place(shown) ? map.at.stepTo(scrolls[0]) : scrolls[0].stepTo(scrolls[unsigned(place(inFront))]);
            mapState = Map::moving;
            break;
        case Map::moving:
            if (map.move(scrolls[unsigned(place(shown))]))
                mapState = !place(shown) && place(inFront) ? Map::starting : Map::resting;
            break;
        }
    }

    // 020B0078
    template<class Host>
    void movePanel(const Input& input, Host& host) {
        constexpr int closingFrames = 21;
        happened.panel = panel, happened.pressed = pressesName;
        switch (panel) {
        case Panel::showing:
            if (shown != inFront) panel = Panel::starting;
            if (usable && input.pressed && input.pen.x >= 200 && input.pen.x < 256 && input.pen.y >= -2 && input.pen.y < 22)
                cancel(host);
            break;
        case Panel::starting:
            if (place(shown)) {
                mark.step = mark.at.stepTo(places[0]);
                shown = 0;
            } else {
                mark.step = places[0].stepTo(places[unsigned(place(inFront))]);
                shown = inFront;
            }
            usable = true;
            panel = Panel::moving;
            break;
        case Panel::moving:
            if (!mark.move(places[unsigned(place(shown))])) break;
            if (place(shown)) panel = Panel::showing;
            else if (place(inFront)) panel = Panel::starting;
            break;
        case Panel::closing:
            if (!atOnce && waited++ < closingFrames) break;
            panel = choice ? Panel::closed : Panel::showing;
            if (!atOnce) leave(1);
            happened.closes = true;
            atOnce = false;
            break;
        case Panel::closed: break;
        }
        happened.turning = turning();
        if (cancelled) blink();
    }

    // 020B02A4. The button at the top blinks, while the ring already leaves.
    void blink() {
        happened.blinks = true;
        if (blinks > 10) {
            blinks = 0;
            pictureLeft = 1;
            goesBack = true;
            cancelled = false;
        } else if (pictureLeft == 1) {
            ++blinks;
        }
        if (blinks != 1 || turnedAway) return;
        leave(-1);
        turnedAway = true;
        if (menu().next[0] == MenuPage::leave) {
            choice = wayBack;
        } else {
            turnsToFront = menu().turnsBack;
            wanted = menu().next[0];
        }
    }

    void leave(int way) {
        state = Ring::leaving;
        turn = Turn::starting;
        exit = Exit::folding;
        slideDirection = way;
    }

    // 020ADAB4
    template<class Host>
    void moveRing(const Input& input, Host& host) {
        happened.ring = state;
        switch (state) {
        case Ring::growing: { // 020AE798
            backdrop += 74;
            grown += fullSize / 16;
            const bool done = backdrop >= 1187 && grown >= fullSize;
            backdrop = std::min(backdrop, 1187);
            grown = std::min(grown, fullSize);
            if (done) state = Ring::opening, slideDirection = 1;
            break;
        }
        case Ring::opening: // 020AE874
            layOut();
            grown = fullSize;
            stop();
            state = Ring::spinning;
            break;
        case Ring::spinning: spin(host); break;
        case Ring::ready: follow(input, host); break;
        case Ring::leaving: goAway(host); break;
        case Ring::closed: break;
        }
    }

    // 020AFCA0. Four entries stand beside the front at first.
    void layOut() {
        const int count = menu().count;
        ringAngle = count == 2 ? frontAngle : frontAngle - 180 / count;
        framesPerEntry = 65536 / count / turnSpeed;
        for (int i = 1; i <= count; ++i) slots[unsigned(i)] = i - 1;
        placeEntries();
        grown = 0;
        pushes = {};
        glowing = fading = none;
        fadeStarts = fadeRuns = false;
        nextFront = inFront;
    }
    void placeEntries() {
        for (int i = 1; i <= menu().count; ++i)
            angles[unsigned(i)] = uint16_t(ringAngle * 182 - 65536 / menu().count * slots[unsigned(i)]);
    }

    // 020AF10C
    void stop() {
        pressedAt = {undecided, undecided};
        pushes[unsigned(pressedEntry)] = 0;
        pressedEntry = 0;
        direction = steps = speed = rounds = 0;
        settles = holdsEntry = false;
        turn = Turn::starting;
    }

    // 020AE630
    template<class Host>
    void spin(Host& host) {
        if (turn != Turn::done && !framesLeft) {
            if (ringAngle != frontAngle) {
                wish = 1;
                turnBy(1, turnsToFront);
                framesLeft -= framesPerEntry / 2;
            } else if (turnsToFront == 1) {
                steps = wish = speed = 0;
                framesLeft = 1;
            } else {
                wish = -1;
                turnBy(-1, turnsToFront - 1);
                framesLeft = (framesLeft - framesPerEntry / 2) * 2;
            }
            inFront = 1;
        }
        if (framesLeft > 0) turnRing(host);
        if (turn != Turn::done) return;
        state = Ring::ready;
        turn = Turn::starting;
    }

    template<class Host>
    void turnRing(Host& host) {
        if (turn == Turn::starting) { // 020ADA4C
            fading = glowing;
            fade = glowFrames;
            fadeRuns = false;
            wish = undecided;
            nextFront = inFront;
            inFront = 0;
            pressesName = false;
            happened.turns = true;
            turn = Turn::turning;
            if (!quietExit || framesLeft != 1) host.sound(turnSound);
        } else if (turn == Turn::turning) { // 020AD918
            const int round = menu().count * framesPerEntry;
            if (rounds >= 2 && framesLeft == round) {
                speed = turnSpeed * --rounds;
                framesLeft += round;
                steps += menu().count;
            }
            for (auto& angle : angles) angle = uint16_t(angle - speed * direction);
            if (--framesLeft) return;
            turn = Turn::done;
            arrive();
        }
    }

    // 020AD774. Which entry stands in front now.
    void arrive() {
        ringAngle = frontAngle;
        settles = fadeStarts = true;
        for (int i = 0; i < steps % menu().count; ++i) {
            nextFront -= direction < 0 ? -1 : 1;
            if (nextFront > menu().count) nextFront = 1;
            if (nextFront < 1) nextFront = menu().count;
        }
        inFront = nextFront;
    }

    // 020AFAEC
    void settle() {
        const int count = menu().count;
        happened.settles = true;
        for (int i = 1; i <= count; ++i) {
            auto& slot = slots[unsigned(i)];
            slot = ((slot + direction * steps) % count + count) % count;
            if (slot) continue;
            if (glowing == i) {
                fading = none;
                fadeStarts = fadeRuns = false;
            }
            if (ringAngle == frontAngle) glowing = happened.glows = i;
        }
        placeEntries();
        stop();
    }

    // 020AEFD4
    void fadeOut(int end) {
        if (fading == none) return;
        if (fadeStarts) {
            fade = glowFrames;
            fadeStep = state == Ring::leaving ? 2 : 1;
            fadeRuns = true;
            fadeStarts = false;
            happened.fades = fading;
        } else if (fade <= end) {
            happened.darkens = fading;
            fading = none;
            fadeRuns = false;
        }
    }

    // 020AE9AC
    template<class Host>
    void follow(const Input& input, Host& host) {
        if (settles) settle();
        const bool free = panel == Panel::showing && mapState == Map::resting && fading == none && turn == Turn::starting;
        if (free && !goesBack && !holdsButton && !cancelled) {
            if (input.pressed) press(input);
            if (framesLeft <= 0 && !rounds) {
                if (holdsEntry) pull(input.pen);
                else if (input.left || input.right) turnBy(wish = input.left ? 1 : -1, 1);
            }
            if (input.released && framesLeft <= 0 && holdsEntry) release(input.pen);
        } else if (holdsButton && !holdsEntry) {
            push(pressedEntry = shown);
            holdsEntry = true;
        }
        fadeOut(1);
        if (framesLeft > 0) turnRing(host);
    }

    void push(int entry) { ++pushes[unsigned(entry)]; }

    void press(const Input& input) {
        for (int i = 1; i <= menu().count; ++i) {
            if (!(input.entries >> i & 1)) continue;
            push(i);
            pressedEntry = i;
            pressedAt = input.pen;
            holdsEntry = true;
            const int angle = angles[unsigned(i)];
            if (angle == ringAngle * 182) wish = 0;
            else if (angle < 0x3FFC || angle > 0xBFF4) wish = 1;
            else if (angle < 0xBFF4) wish = -1;
            if (!wish) pressesName = true;
        }
    }

    // Pulling an entry sideways. The original meant to turn the ring further
    // for a longer pull, but a quick one of 70 pixels and more has no effect.
    void pull(Point pen) {
        const int way = pen.x - pressedAt.x, far = std::abs(way);
        if (far <= 35) return;
        rounds = 1 - far / 140;
        speed = turnSpeed * rounds;
        framesLeft = framesPerEntry * (1 - far / 70);
        steps = rounds * (1 - far / 70);
        direction = (way > 0) == (pen.y > 72) ? -1 : 1;
    }

    void release(Point pen) {
        if (std::abs(pen.x - pressedAt.x) > 20 || std::abs(pen.y - pressedAt.y) > 20) {
            settles = true, pressesName = false;
        } else if (!wish) {
            confirmed = settles = true, pressesName = false;
        } else if (wish != undecided) {
            const int slot = slots[unsigned(pressedEntry)];
            turnBy(wish, wish < 0 ? slot : menu().count - slot);
        }
    }

    // 020AE288. The ring slides out on one side and in again on the other.
    template<class Host>
    void goAway(Host& host) {
        constexpr int rightEdge = 4096, leftEdge = -262144;
        if (exit == Exit::folding) fold(host);
        else if (exit == Exit::away) change();
        if (state == Ring::closed) return;

        position += slideDirection * 4915 * (position <= -98304 ? 2 : 1);
        const bool left = slideDirection < 0;
        if (arrived && (left ? position < leftEdge : position > rightEdge)) {
            exit = Exit::away;
            if (choice) return;
            position = left ? rightEdge : leftEdge;
            arrived = false;
        } else if (!arrived && (left ? position <= resting : position >= resting)) {
            position = resting;
            arrived = true;
            layOut();
            state = Ring::growing;
        }
    }

    // 020AE0A0. The glow has to go first.
    template<class Host>
    void fold(Host& host) {
        if (turn == Turn::starting) {
            framesLeft = 1;
            if (ringAngle != frontAngle) {
                fading = glowing = none;
            } else if (menu().count != 2) {
                wish = direction = steps = rounds = 1;
                speed = 0;
            }
            fadeStarts = true;
        }
        if (turn != Turn::done) turnRing(host);
        else fadeOut(2);
        if (turn == Turn::done && fading == none) exit = Exit::folded;
        inFront = 0;
    }

    // 020AE540
    void change() {
        backdrop = std::max(backdrop - 1184, 0);
        grown = std::max(grown - 0x4990, 0);
        if (backdrop || grown) return;
        current = wanted;
        if (choice) state = Ring::closed;
        else exit = Exit::changed;
    }
};

} // namespace spectrobes
