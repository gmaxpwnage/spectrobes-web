#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "../core/geometry.hpp"
#include "../core/quaternion.hpp"

namespace spectrobes {

// The puzzle of the story with a ball inside a ring (`Seq_P6_Evt`, overlay 0).
// The pen rolls the ball or turns the ring. Both carry a third of the turn over
// to the machine around them. It opens the more, the further its x axis points
// to the left. Held open long enough, it swings into place, and the camera
// approaches for the end of the scene.
class AlignmentPuzzle {
public:
    // The steps in the order of a solved puzzle. `giveUp` leaves it early.
    enum class State {
        fadingIn, turning, opened, open, snapping, snapped, settling, resting, approaching, arrived, showing,
        ending, storing, giveUp, fadingOut, left
    };
    enum class Grip { none, ball, ring };
    // Selects the pictures and whether the machine follows the pen.
    enum class Look { closed, open, solved };

    struct Input {
        Point now, before;             // Of the pen. Without a touch they keep the last position.
        bool pressed, released;
        bool nowInvalid, beforeInvalid;  // Positions the touch screen was not sure about.
        bool back, select;             // Newly pressed.
    };

    struct Camera { Vector3 eye, target; };

    static constexpr int rollSound = 50, openSound = 51, backSound = 2, solvedFlag = 0x269;
    static constexpr int white = 31, degree = 4096;

    // The lengths of the two opening clips in frames.
    AlignmentPuzzle(int machineFrames, int ballFrames, RadianTable angles)
        : machineLength(machineFrames), ballLength(ballFrames), angles(angles) {}

    State current() const { return state; }
    Grip grip() const { return held; }
    Look look() const { return shown; }
    const Quaternion& ball() const { return ballTurn; }
    // The host tilts the ring by a quarter turn around x before this rotation.
    const Quaternion& ring() const { return ringTurn; }
    const Quaternion& machine() const { return machineTurn; }
    const Camera& camera() const { return view; }
    int machineClip() const { return machineTime; }
    int ballClip() const { return ballTime; }
    int whiteness() const { return brightness; }
    int palette() const { return colors; }           // One of eight. The glow changes every eight frames.
    int scroll() const { return background; }        // Of the picture behind the machine.
    bool buttonLit() const { return buttonOn; }
    bool gaveUp() const { return leftEarly; }        // The scene returns to the place it came from.

    template<class Host>
    void update(const Input& input, Host&& host) {
        switch (state) {
        case State::fadingIn:
            if (!brightness) state = State::turning;
            else --brightness;
            break;

        case State::turning:
            turn(input, host);
            aim();
            if (aligned) state = State::opened;
            checkBack(input, host);
            glow();
            break;

        case State::opened:
            openFrames = 0;
            shown = Look::open;
            aim();
            host.stopSound(rollSound);
            host.sound(openSound);
            state = State::open;
            break;

        case State::open:
            turn(input, host);
            aim();
            checkBack(input, host);
            glow();
            if (aligned) {
                if (++openFrames > 130) state = State::snapping;
                if (input.select) state = State::fadingOut;
            } else {
                // The pen moved it too far. This also overrides the way out.
                state = State::turning;
                host.stopSound(openSound);
                shown = Look::closed;
                aim();
            }
            break;

        case State::snapping:
            // The original also computes a twentieth of the way for a smooth
            // turn, but then replaces it by the goal.
            glow();
            machineTurn = Quaternion::around({0, 4096, 0}, 180 * degree);
            machineTurn.normalize();
            shown = Look::solved;
            start(State::snapped);
            break;

        case State::snapped:
            glow();
            if (++frames > 20) state = State::settling;
            break;

        case State::settling:
            glow();
            aim();
            start(State::resting);
            break;

        case State::resting:
            glow();
            if (++frames >= 150) state = State::approaching;
            break;

        case State::approaching:
            start(State::arrived);
            break;

        case State::arrived:
            background += 2;
            if (frames >= 30) state = State::showing;
            else ++frames;
            approach(view.eye, {-946, 1764, -1131});
            approach(view.target, {-1856, -36, 0});
            break;

        case State::showing:
            start(State::ending);
            break;

        case State::ending:
            // Two hundred frames, and three for steps without any effect.
            if (++frames > 203) state = State::storing;
            break;

        case State::storing:
            host.setFlag(solvedFlag);
            state = State::fadingOut;
            break;

        case State::giveUp:
            ++frames;
            glow();
            buttonOn = frames / 5 % 2;
            if (frames == 30) state = State::fadingOut;
            break;

        case State::fadingOut:
            if (brightness < white) {
                ++brightness;
            } else {
                host.leave();
                state = State::left;
            }
            break;

        case State::left:
            break;
        }
    }

private:
    static constexpr int fullTurn = 360 * degree;

    void start(State next) {
        frames = 0;
        state = next;
    }

    // 02097B38
    template<class Host>
    void turn(const Input& input, Host&& host) {
        const Point fromCentre{input.now.x - 128, input.now.y - 96};
        if (input.pressed) {
            const int distance = fromCentre.x * fromCentre.x + fromCentre.y * fromCentre.y;
            held = distance < 33 * 33 ? Grip::ball : distance < 53 * 53 ? Grip::ring : Grip::none;
            return;
        }
        if (input.released) held = Grip::none;
        if (input.released || input.nowInvalid || input.beforeInvalid) return;
        if (held == Grip::ball) roll({input.now.x - input.before.x, input.now.y - input.before.y}, host);
        if (held == Grip::ring) spin(fromCentre, {input.before.x - 128, input.before.y - 96}, host);
    }

    // Two degrees for every pixel, around the axis across the pen's way.
    template<class Host>
    void roll(Point way, Host&& host) {
        const int x = way.x * 4096, y = way.y * 4096;
        int angle = 2 * Quaternion::fixedRoot(fixedProduct(x, x) + fixedProduct(y, y));
        if (angle > fullTurn) angle -= fullTurn;
        if (angle > 7 * degree) rumble(host);
        // The cosine of the quarter turn is not quite zero in the table.
        const auto shift = [](int64_t value) { return int(value >> 12); };
        constexpr int sine = -4096, cosine = -6;
        const auto axis = normalizedVector(
            {shift(int64_t(x) * cosine - int64_t(y) * sine), shift(int64_t(x) * sine + int64_t(y) * cosine), 0});
        apply(ballTurn, axis, angle);
    }

    template<class Host>
    void spin(Point now, Point before, Host&& host) {
        const auto direction = [&](Point p) {
            const auto unit = normalizedVector({p.x, p.y, 0});
            return angles.direction(unit.y, unit.x);
        };
        const int radians = int16_t(direction(now) - direction(before));
        int angle = fixedProduct(Quaternion::fixedRatio(180 * degree, 0x3243), radians);
        if (angle < 0) angle += fullTurn;
        if (angle > fullTurn) angle -= fullTurn;
        const int degrees = angle / degree;
        if (std::abs(degrees > 180 ? degrees - 360 : degrees) > 2) rumble(host);
        apply(ringTurn, {0, 0, -4096}, angle);
    }

    void apply(Quaternion& part, Vector3 axis, int angle) {
        part.turn(Quaternion::around(axis, angle));
        part.normalize();
        // A third of the shorter way.
        const int third = angle <= fullTurn / 2 ? angle / 3 : fullTurn - (fullTurn - angle) / 3;
        machineTurn.turn(Quaternion::around(axis, third));
        machineTurn.normalize();
    }

    // 02097F08. The sound is not started again while it plays.
    template<class Host>
    void rumble(Host&& host) {
        if (shown == Look::closed && !host.playing(rollSound)) host.sound(rollSound);
    }

    // 02097924. The clips stay in their last frame, but only follow while closed.
    void aim() {
        const int x = normalizedVector(machineTurn.matrix()[0]).x;
        const auto time = [x](int length) {
            const int end = length * 4096 - 1;
            const auto rest = end - (int64_t(end) * (x + 4096) >> 13) + 1;
            return int(uint64_t(rest) < uint64_t(end) ? rest : end - 1);
        };
        aligned = time(machineLength) > machineLength * 4096 - 1 - 1200;
        if (shown != Look::closed) return;
        machineTime = time(machineLength);
        ballTime = time(ballLength);
    }

    // 02097880. The button reacts to the position alone.
    template<class Host>
    void checkBack(const Input& input, Host&& host) {
        if (held != Grip::none) return;
        const bool onButton = input.now.x >= 208 && input.now.x <= 256 && input.now.y <= 24;
        if (!onButton && !input.back) return;
        leftEarly = true;
        host.sound(backSound);
        start(State::giveUp);
    }

    void glow() {
        if (++glowFrames < 8) return;
        glowFrames = 0;
        colors = (colors + 1) % 8;
    }

    // 020973DC. The last step covers whatever is left.
    void approach(Vector3& point, Vector3 goal) const {
        const int rest = std::max(30 - frames, 1);
        point.x += (goal.x - point.x) / rest;
        point.y += (goal.y - point.y) / rest;
        point.z += (goal.z - point.z) / rest;
    }

    State state = State::fadingIn;
    Grip held = Grip::none;
    Look shown = Look::closed;
    Quaternion ballTurn, ringTurn, machineTurn;
    Camera view{{-614, 0, -3686}, {-614, 0, 0}};
    int machineLength, ballLength;
    RadianTable angles;
    int machineTime = 0, ballTime = 0, brightness = white;
    int frames = 0, openFrames = 0, glowFrames = 0, colors = 0, background = 0;
    bool aligned = false, buttonOn = false, leftEarly = false;
};

} // namespace spectrobes
