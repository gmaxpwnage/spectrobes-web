#pragma once

#include <array>
#include <cstdint>

// The communication menu (`Seq_WLMenu`, ASUE ARM9 overlay 7, scene 020A7440).
// Three models stand on a ring; the player turns it and picks the one in front.
// The scene runs a program of steps (020CBD60): each step is called once a frame
// until it moves on. This is the program at 020E57E8.
namespace spectrobes {

class CommunicationMenu {
public:
    enum class Step : uint8_t { setup, fadingIn, resetting, choosing, waiting, leaving, finished };
    // What the player chose. `back` leaves for the scene at 02074F38, `chosen`
    // starts the program at 020E5740 with the model in front.
    enum Result : int { undecided = -1, back = 0, chosen = 1 };
    static constexpr unsigned none = 3; // No model.
    // The models stand back at depth 0x2333; a touched one comes forward.
    static constexpr int normalDepth = 0x2333, pressedDepth = 0x1B33;
    static constexpr int radius = 0x5333, turnFrames = 15, leaveWait = 40;
    static constexpr int acceptSound = 2, backSound = 3, turnSound = 139;

    struct Input {
        bool pressed = false, released = false, held = false; // The pen.
        int x = 0, y = 0;         // Where it is (02089BD4+16).
        int lastX = 0, lastY = 0; // Where it was in the frame before, for a release.
        bool accept = false, back = false;      // A and B, pressed in this frame.
        bool right = false, left = false;       // Held.
    };

    // `sinCos` is the cartridge's table of 4096 sine and cosine pairs. `saved`
    // is the model chosen last time (save+0x1948); the brightness of both screens
    // fades from the given values.
    CommunicationMenu(const int16_t* sinCos, unsigned saved, int topBrightness, int bottomBrightness)
        : sinCos(sinCos), saved(saved), brightness{topBrightness, bottomBrightness} {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    unsigned front() const { return shown; }
    unsigned target() const { return wanted; }
    bool turning() const { return inTurn; }
    uint16_t ring() const { return angle; }
    int turnFramesLeft() const { return turnLeft; }
    int turnPosition() const { return position; }
    int turnEnd() const { return end; }
    // The models that the drawing grows and shrinks in this frame.
    unsigned growing() const { return grow; }
    unsigned shrinking() const { return shrink; }
    int depth(unsigned model) const { return depths[model]; }
    bool touching() const { return touch; }
    bool turnedOnce() const { return turned; }
    unsigned touched() const { return touchedModel; }
    int leaveTimer() const { return timer; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    unsigned savedChoice() const { return saved; }
    // Where model `i` stands, x and y in 1/4096 (020C9DA4). The depth is apart.
    std::array<int, 2> place(unsigned model) const {
        const uint16_t at = uint16_t(angle + (int(model) << 16) / 3);
        const int16_t* pair = sinCos + 2 * (at >> 4);
        return {scaled(pair[0]), -scaled(pair[1])};
    }

    // `host` has sound(number) and project(x, y, z, int& screenX, int& screenY).
    template<class Host>
    void update(const Input& input, Host&& host) {
        if (current == Step::finished) return;
        forward = false;
        switch (current) {
        case Step::setup:  // 020C94B4
            shown = saved % 3;
            wanted = 0;
            angle = uint16_t((int((3 - shown) % 3) << 16) / 3);
            grow = shown, shrink = none;
            depths.fill(normalDepth);
            forward = true;
            break;
        case Step::fadingIn:  // 020C9F04
            if (!brightness[0] && !brightness[1]) forward = true;
            for (int& level : brightness)
                if (level) --level;
            break;
        case Step::resetting:  // 020C9368
            grow = none;
            forward = true;
            break;
        case Step::choosing:
            choose(input, host);
            break;
        case Step::waiting:  // 020C8E1C: after B the menu waits before it fades.
            if (outcome != back) {
                forward = true;
            } else if (timer > 0) {
                --timer;
            } else {  // 020C9E58
                if (brightness[0] == 31 && brightness[1] == 31) forward = true;
                for (int& level : brightness)
                    if (level < 31) ++level;
            }
            break;
        case Step::leaving:  // 020C8CE8
            saved = shown;
            forward = true;
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
    }

private:
    static int scaled(int16_t value) { return int((int64_t(value) * radius + 2048) >> 12); }

    template<class Host>
    bool hit(unsigned model, int x, int y, Host& host) const {
        // 020C9CE0: the box between two corners of the model on the screen.
        const auto [px, py] = place(model);
        int left, top, right, bottom;
        host.project(px - 8192, py, depths[model] + 8192, left, top);
        host.project(px + 8192, py, depths[model] - 8192, right, bottom);
        return x >= left && x < right && y >= top && y < bottom;
    }

    // 020C93A4. The ring takes the shorter way, a third of a turn for each model.
    template<class Host>
    void startTurn(unsigned to, Host& host) {
        wanted = to;
        grow = to;
        shrink = shown;
        turned = true;
        inTurn = true;
        turnLeft = turnFrames;
        position = angle;
        int forwards = int(shown) - int(to), backwards = int(to) - int(shown);
        if (forwards < 0) forwards += 3;
        if (backwards < 0) backwards += 3;
        end = forwards <= backwards ? position + (forwards << 16) / 3 : position - (backwards << 16) / 3;
        host.sound(turnSound);
    }
    unsigned before() const { return shown == 0 ? 2 : shown - 1; }
    unsigned after() const { return (shown + 1) % 3; }

    template<class Host>
    void leave(Host& host) {
        host.sound(backSound);
        timer = leaveWait;
        outcome = back;
        forward = true;
    }
    template<class Host>
    void accept(Host& host) {
        host.sound(acceptSound);
        outcome = chosen;
        forward = true;
    }

    // 020C8E6C
    template<class Host>
    void choose(const Input& input, Host& host) {
        grow = shrink = none;
        if (inTurn) {
            if (--turnLeft > 0) {
                position += (end - position) / turnLeft;
                angle = uint16_t(position);
            } else {
                shown = wanted;
                inTurn = false;
            }
            return;
        }
        bool busy = false;
        if (input.back) {
            leave(host);
        } else if (input.pressed) {
            if (input.x >= 208 && input.y < 24) {
                leave(host);
            } else {
                for (unsigned i = 0; i < 3 && !busy; ++i) {
                    if (!hit(i, input.x, input.y, host)) continue;
                    depths[i] = pressedDepth;
                    touch = true;
                    touchedModel = i;
                    startX = input.x, startY = input.y;
                    busy = true;
                }
            }
        } else if (touch) {
            busy = true;
            const bool nearY = input.y > startY - 35 && input.y < startY + 35;
            if (input.released) {
                depths[touchedModel] = normalDepth;
                touch = false;
                // A tap: the pen came up near where it went down.
                if (input.lastX > startX - 50 && input.lastX < startX + 50 && input.lastY > startY - 35 &&
                    input.lastY < startY + 35) {
                    if (touchedModel == shown) accept(host);
                    else startTurn(touchedModel, host);
                }
            } else if (input.held) {
                // A drag of more than 50 pixels turns the ring; below y = 80 the other way round.
                int way = input.x > startX + 50 && nearY ? 1 : input.x < startX - 50 && nearY ? -1 : 0;
                if (way && input.y < 80) way = -way;
                if (way) {
                    depths[touchedModel] = normalDepth;
                    startTurn(way > 0 ? before() : after(), host);
                    touch = false;
                }
            }
        }
        if (busy) return;
        if (input.accept) accept(host);
        else if (input.right) startTurn(before(), host);
        else if (input.left) startTurn(after(), host);
    }

    const int16_t* sinCos;
    unsigned saved;
    std::array<int, 2> brightness;
    Step current = Step::setup;
    Result outcome = undecided;
    bool forward = false, touch = false, turned = false, inTurn = false;
    unsigned shown = 0, wanted = 0, grow = none, shrink = none, touchedModel = 0;
    uint16_t angle = 0;
    int turnLeft = 0, position = 0, end = 0, timer = 0, startX = 0, startY = 0;
    std::array<int, 3> depths{normalDepth, normalDepth, normalDepth};
};

} // namespace spectrobes
