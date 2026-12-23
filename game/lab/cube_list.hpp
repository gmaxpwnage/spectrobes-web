#pragma once

// The list of cubes in the ship's lab: a grid that scrolls, in which a cube is
// picked up with the pen and dropped on a button to read it.
// 020BCA0C, scene Seq_CubeList of overlay 6.

#include <algorithm>
#include <cstdint>

namespace spectrobes {

// The host supplies
//   sound(id),
//   pick(cube)             shows a cube's model and title, returns its pages,
//   showTitle(cube), showPage(cube, line), clearText(),
//   tint(Glow, level)      colors the text box, level 0..31 of 32.
class CubeList {
public:
    static constexpr int cubes = 22, columns = 5, cell = 48, linesPerPage = 3;
    static constexpr int pickSound = 1, pageSound = 2, closeSound = 3, emptySound = 4;

    enum class State : uint8_t { opening, arriving, sliding, browsing, unfolding, loading, reading, folding, leaving, fading, closed };
    enum class Glow : uint8_t { boxToBright, pageToBright, pageToBox };

    struct Input {
        int x = 0, y = 0;
        bool down = false; // The pen touches the screen.
        bool back = false; // Button B, in this frame.
    };

    // One bit for each cube the player owns and for each that was never read.
    CubeList(uint32_t found, uint32_t unread)
        : found(found), unread(found & unread), rows(found >> 20 & 3 ? 5 : 4) {}

    template<class Host>
    void update(const Input& input, Host& host) {
        if (state == State::closed) return;
        pressed = input.down && !wasDown;
        released = !input.down && wasDown;
        wasDown = input.down;

        openOrClose(input, host);
        if (state == State::browsing) browse(input, host);
        else if (state == State::reading && pressed && inside(input, 136, 16, 16, 16)) turnPage(host);
        updateText(host);
        slideButton();
        seen = {hovering, gridActive, pageButton, lastPage, held};
        updateModels();
        drawn = {loaded, size, alpha, turn, pose, poseTime, poseTurn, clock, loads};
        if (next != state) enter(next, host);
        scrollGrid(input.y);
    }

    // A color of the text box between two palettes.
    static uint16_t blend(uint16_t from, uint16_t to, int level) {
        unsigned color = 0;
        for (int shift = 0; shift < 15; shift += 5)
            color |= unsigned((from >> shift & 31) * (32 - level) + (to >> shift & 31) * level) / 32 << shift;
        return uint16_t(color);
    }

    State current() const { return fading && state != State::closed ? State::fading : state; }
    int whiteness() const { return white; } // 0..31, of both screens.

    // The grid, in pixels. Its window starts at line 45 and shows three rows.
    int scrolled() const { return scroll; }
    int lowest() const { return (rows - 3) * cell - 10; }
    int thumbY() const { return 47 + 108 * scroll / lowest(); }
    bool marked(int cube) const { return unread >> cube & 1 && !(cube == chosen && bubbleVisible()); }

    // The cube in the player's hand and the bubble with its title.
    int cube() const { return chosen; }
    bool bubbleVisible() const { return held || !gridActive; }
    int bubbleX() const { return atX; }
    int bubbleY() const { return atY; }
    int cubeX() const { return iconX; }
    int cubeY() const { return iconY; }
    bool overButton() const { return hovering; }
    int textStrength() const { return strength; } // 0..16

    int buttonX() const { return closeX; }
    bool buttonBlinks() const { return blinks; } // Since the player asked to leave.
    // What the sprites of the last frame went by: the frame goes on after them.
    struct Shown { bool over = false, browsing = true, page = false, last = false, held = false; };
    const Shown& shown() const { return seen; }
    bool titleReady() const { return titleShown; }
    // The models as the last frame drew them.
    struct Drawn { bool cube = false; int size = 0, alpha = 0; uint16_t turn = 0; int pose = 0, time = 0; uint16_t ringTurn = 0; int stand = 0, ringLoads = 0; };
    const Drawn& models() const { return drawn; } // `ringLoads`: how often the ring was loaded, each time with new models.
    bool pageButtonVisible() const { return pageButton; }
    bool onLastPage() const { return lastPage; }

    // The models: the cube with its size in 4096ths, and the ring around it.
    bool cubeLoaded() const { return loaded; }
    int cubeSize() const { return size; }
    int cubeAlpha() const { return alpha; }
    uint16_t cubeTurn() const { return turn; }
    int ringPose() const { return pose; }
    int ringTime() const { return poseTime; } // In 4096ths of a frame.
    uint16_t ringTurn() const { return poseTurn; }
    int standTime() const { return clock; }

private:
    enum class Text : uint8_t { idle, appearing, title, loading, page, vanishing };
    enum class Model : uint8_t { idle, arriving, loading, growing, shrinking, unloading, closing, leaving, gone };
    enum class Play : uint8_t { once = 1, loop, still, backwards };

    static constexpr int speed = 2457; // 0.6 frames of a clip in each frame.
    static constexpr int opened = 0, unfolding = 1, unfolded = 2, resting = 3; // Poses of the ring.
    static constexpr int poseEnd(int pose) { return pose == opened ? 20 * 4096 : 30 * 4096; }

    uint32_t found, unread;
    int rows;
    State state = State::opening, next = State::opening;
    int white = 31;
    bool wasDown = false, pressed = false, released = false;
    bool leaveAsked = false, standClosed = false, fading = false;

    int scroll = 0;
    bool up = false, down = false, bar = false;

    int chosen = 0, pages = 0, page = 0;
    bool held = false, gridActive = true, hovering = false;
    int atX = 0, atY = 0, iconX = 0, iconY = 0;

    Text text = Text::idle;
    int strength = 0;
    bool titleShown = false, pageButton = false, lastPage = false;
    int glow = 0, glowStep = 1, glowWait = 0;

    int closeX = 256, loads = 0;
    bool blinks = false;
    Shown seen;
    Drawn drawn;
    bool buttonMoves = false, buttonComes = false;

    Model model = Model::idle;
    bool loaded = false;
    int size = 0, alpha = 0;
    uint16_t turn = 0, poseTurn = 0;
    int clock = 0, clockSpeed = 0;
    bool ringLoaded = false, ringPlays = false;
    Play play = Play::once, nextPlay = Play::once;
    int pose = opened, nextPose = opened, poseTime = 0, poseSpeed = 0;

    static bool inside(const Input& input, int x, int y, int halfWidth, int halfHeight) {
        return input.x >= x - halfWidth && input.x < x + halfWidth && input.y >= y - halfHeight && input.y < y + halfHeight;
    }

    // 020BD5F8, 020BD44C and 020BD544
    template<class Host>
    void openOrClose(const Input& input, Host& host) {
        if (state == State::opening) {
            if (white) return void(--white);
            state = next = State::arriving;
            model = Model::arriving;
            clockSpeed = speed;
        } else if (fading) {
            if (white == 31) state = next = State::closed;
            else ++white;
        } else {
            if (state == State::browsing && input.back) askToLeave(host);
            if (leaveAsked) {
                leaveAsked = false;
                buttonMoves = false; // It blinks instead.
                blinks = true;
                model = Model::closing;
                setRing(Play::backwards, opened);
            }
            fading = standClosed;
        }
    }

    template<class Host>
    void askToLeave(Host& host) {
        leaveAsked = true;
        next = State::leaving;
        host.sound(closeSound);
    }

    // 020BD6B0. A cube that is picked up or let go in the very frame in which B
    // is pressed takes the place of the closing models: the original hangs then.
    template<class Host>
    void browse(const Input& input, Host& host) {
        if (pressed && inside(input, 236, 16, 28, 12)) askToLeave(host);
        if (held && titleShown) {
            hovering = input.down && inside(input, 24, 16, 16, 16);
            if (released && inside(input, 24, 16, 16, 16)) {
                next = State::unfolding;
                gridActive = false;
                host.sound(pageSound);
                iconX = atX - 16;
                iconY = atY - 20;
            }
        }
        if (pressed && inside(input, 251, 42, 6, 4)) up = true;
        if (pressed && inside(input, 249, 184, 4, 4)) down = true;
        if (pressed && inside(input, 251, 113, 6, 66)) bar = true;
        if (!input.down) bar = false;

        if (input.down && held) {
            iconX = input.x - 16;
            iconY = input.y - 16;
        }
        if (pressed && input.x >= 0 && input.x <= 238 && input.y >= 45 && input.y <= 190) {
            const int column = input.x / cell, row = (input.y - 45 + scroll) / cell;
            if (found >> (row * columns + column) & 1) pick(column, row, host);
            else host.sound(emptySound);
        }
        if (released && held) {
            held = false;
            if (gridActive) letGo(host);
        }
    }

    // 020BDA90. Scrolls until the whole bubble can be seen.
    template<class Host>
    void pick(int column, int row, Host& host) {
        chosen = row * columns + column;
        atY = 81 + row * cell - scroll;
        if (atY < 69) {
            scroll -= 69 - atY;
            atY = 69;
        } else if (atY > 160) {
            scroll = std::min(scroll + atY - 160, lowest());
            atY = 160;
        }
        atX = 24 + column * cell + (column == 0 ? 16 : column == columns - 1 ? -16 : 0);
        iconX = atX - 16;
        iconY = atY - 20;
        host.sound(pickSound);
        pages = host.pick(chosen);
        held = true;
        text = Text::appearing;
        model = Model::loading;
    }

    template<class Host>
    void letGo(Host& host) {
        host.clearText();
        titleShown = false;
        text = Text::vanishing;
        model = Model::shrinking;
    }

    // 020BD710
    template<class Host>
    void turnPage(Host& host) {
        ++page;
        host.sound(pageSound);
        if (page < pages) {
            if (page == pages - 1) lastPage = true;
            text = Text::page;
        } else {
            next = State::folding;
            unread &= ~(1u << chosen);
        }
    }

    // 020BFEA4
    template<class Host>
    void updateText(Host& host) {
        switch (text) {
        case Text::idle:
            if (state == State::unfolding) updateGlow(Glow::boxToBright, host);
            else if (state == State::reading) updateGlow(Glow::pageToBright, host);
            break;
        case Text::appearing:
            strength += 2;
            if (strength == 16) {
                titleShown = true;
                text = Text::title;
            }
            break;
        case Text::title:
            host.showTitle(chosen);
            text = Text::idle;
            break;
        case Text::loading:
            text = Text::page;
            next = State::reading;
            break;
        case Text::page:
            host.showPage(chosen, page * linesPerPage);
            text = Text::idle;
            break;
        case Text::vanishing:
            strength -= 2;
            if (strength == 0) {
                glow = 63;
                updateGlow(Glow::pageToBox, host);
                text = Text::idle;
                next = State::sliding;
                buttonComes = true;
            }
            break;
        }
    }

    // 020C06F8. Slower the brighter the box is.
    template<class Host>
    void updateGlow(Glow colors, Host& host) {
        static constexpr int frames[]{0, 0, 1, 3};
        if (++glowWait >= frames[glow / 16]) {
            glowWait = 0;
            glow += glowStep;
            if (glow > 63) {
                glow = 63;
                if (state == State::reading) glowStep = -1;
            } else if (glow < 0) {
                glow = 0;
                glowStep = 1;
            }
        }
        host.tint(colors, glow / 2);
    }

    // 020BF904. The button of the way back makes room for the text.
    void slideButton() {
        if (!buttonMoves) return;
        closeX += buttonComes ? -12 : 12;
        if (buttonComes && closeX < 208) {
            closeX = 208;
            buttonMoves = false;
            next = State::browsing;
        } else if (!buttonComes && closeX > 256) {
            closeX = 256;
            buttonMoves = false;
        }
    }

    // 020BE0CC
    void updateModels() {
        switch (model) {
        case Model::arriving:
            if (clock >= 30 * 4096 && !ringLoaded) {
                setRing(Play::once, opened);
                nextPlay = Play::still;
                nextPose = resting;
            }
            if (clock >= 45 * 4096) {
                clock = 45 * 4096;
                clockSpeed = 0;
                model = Model::idle;
                next = State::sliding;
                buttonComes = true;
            }
            break;
        case Model::loading: // One that is still shrinking passes on its size.
            if (!loaded) size = 0;
            loaded = true;
            model = Model::growing;
            break;
        case Model::growing:
            ++alpha;
            size += 273;
            if (size > 4096) size = 4096, alpha = 31;
            if (alpha >= 31) alpha = 31, model = Model::idle;
            break;
        case Model::shrinking:
            size -= 273;
            if (size < 273) size = 0;
            alpha = std::max(alpha - 1, 0);
            if (alpha == 0) model = Model::unloading;
            break;
        case Model::unloading:
            loaded = false;
            model = Model::idle;
            break;
        case Model::closing:
            model = Model::leaving;
            break;
        case Model::leaving:
            if (poseTime <= 15 * 4096) clockSpeed = -2 * speed;
            if (poseTime <= 2 * speed) {
                poseTime = 0;
                ringPlays = false;
            }
            if (clock <= 2 * speed) {
                clock = clockSpeed = 0;
                standClosed = true;
                model = Model::gone;
            }
            break;
        case Model::idle:
        case Model::gone:
            break;
        }
        if (loaded) turn = uint16_t(turn + 182);
        changePose();
        if (pose != opened) poseTurn = uint16_t(poseTurn + 182);
        clock += clockSpeed;
        if (ringPlays) poseTime += poseSpeed;
        if (play == Play::loop && poseTime >= 31 * 4096) poseTime = 0;
    }

    // 020BE63C
    void changePose() {
        if (!ringLoaded || (play == Play::loop && nextPose == pose)) return;
        // A clip that ran backwards past its start begins again.
        if (poseTime + speed >= 0 && poseTime + speed < poseEnd(pose)) return;
        if (nextPose == pose && play != Play::backwards) {
            nextPlay = Play::loop;
            nextPose = unfolded;
        }
        setRing(nextPlay, nextPose);
    }

    // 020BEDAC
    void setRing(Play how, int which) {
        ringLoaded = true;
        ++loads;
        pose = nextPose = which;
        play = nextPlay = how;
        poseTime = 0;
        poseSpeed = speed;
        ringPlays = how != Play::still;
        if (how == Play::backwards) {
            poseTime = poseEnd(which);
            poseSpeed = -2 * speed;
        }
        if (which == unfolded) {
            next = State::loading;
            pageButton = true;
        }
        if (which == opened) poseTurn = 0;
    }

    // 020BD244
    template<class Host>
    void enter(State entered, Host& host) {
        state = entered;
        switch (state) {
        case State::sliding:
            buttonMoves = true;
            break;
        case State::browsing:
            gridActive = true;
            pageButton = lastPage = false;
            page = 0;
            break;
        case State::unfolding:
            glow = 0;
            glowStep = 2;
            setRing(Play::once, unfolding);
            buttonMoves = true;
            buttonComes = false;
            break;
        case State::loading:
            text = Text::loading;
            break;
        case State::reading:
            glow = 63;
            glowStep = -1;
            break;
        case State::folding:
            letGo(host);
            setRing(Play::still, resting);
            break;
        default:
            break;
        }
    }

    // 020BCF38
    void scrollGrid(int penY) {
        const int offset = scroll % cell;
        if (up) scroll = std::max(scroll - (offset ? offset : cell), 0);
        if (down) scroll = std::min(scroll + cell - offset, lowest());
        if (bar) {
            const int along = std::clamp(penY, 59, 167) - 59;
            scroll = along * (rows - 3) * cell / (rows == 4 ? 135 : 120);
        }
        up = down = false;
    }
};

} // namespace spectrobes
