#pragma once

// The choice of the language, before the title of a cartridge without a save.
// 020C984C, scene Seq_LangSet of overlay 6.

#include <array>
#include <cstdint>

namespace spectrobes {

enum class Language : uint8_t { english, french, german, italian, spanish };

// The host supplies sound(id) and save(), which returns true once the language is stored.
class LanguageScreen {
public:
    static constexpr int languages = 5, one = 1 << 16; // Places are in 65536ths of a pixel.
    static constexpr int acceptSound = 2, refuseSound = 3, savedSound = 8;

    enum class State : uint8_t { opening, choosing, blinking, gathering, asking, answering, returning, saving, leaving, closed };

    struct Input {
        int x = 0, y = 0;
        bool down = false, pressed = false; // The pen: now, and for the first frame.
        bool accept = false;                // Button A, in this frame.
        bool change = false;                // Left or right, in this frame.
    };
    struct Place {
        int x, y;
    };

    // With a save the screen only appears for a player who holds L and up.
    static bool appears(bool saved, bool forced) { return !saved || forced; }

    LanguageScreen(Language language, bool saved) : mustSave(saved), chosen(int(language)) {
        int corner = 0;
        for (int i = 0; i < languages; ++i) at[unsigned(i)] = i == chosen ? middle : corners[unsigned(corner++)];
    }

    template<class Host>
    void update(const Input& input, Host& host) {
        fadeOrSave(host);
        slide();
        updateButtons(input, host);
        if (state == State::answering) answer(input, host);
        if (next != state) enter(next);
    }

    State current() const { return state; }
    Language language() const { return Language(chosen); }
    int whiteness() const { return white; } // 0..31, of both screens.

    // The upper left corner of a button; the one of the language is 120 by 40 pixels, the others 104 by 32.
    Place button(int i) const { return at[unsigned(i)]; }
    bool titleVisible() const { return title; }
    int titleY() const { return titleAt; }

    bool questionVisible() const { return question; }
    bool yes() const { return choice; }
    int questionScroll() const { return panel; }       // 208 hidden, 256 in view.
    int backgroundScroll() const { return background; } // 256..272

private:
    static constexpr Place middle{68 * one, 76 * one}, raised{68 * one, 60 * one};
    static constexpr Place grown{76 * one, 64 * one}, shrunk{76 * one, 80 * one}; // A button between the two sizes.
    static constexpr std::array<Place, 4> corners{{{12 * one, 16 * one}, {142 * one, 16 * one}, {12 * one, 144 * one}, {142 * one, 144 * one}}};
    static constexpr int blinkFrames = 39;

    bool mustSave;
    State state = State::opening, next = State::opening;
    int white = 31, wait = 0;

    int chosen, before = 0;
    std::array<Place, languages> at{}, from{}, to{};
    std::array<bool, languages> moving{};

    bool title = true, question = false, choice = true;
    int titleAt = 75, panel = 208, background = 256, panelGoal = 208, backgroundGoal = 256;

    static bool inside(const Input& input, int left, int top, int width, int height) {
        return input.x >= left && input.x < left + width && input.y >= top && input.y < top + height;
    }
    static void approach(int& value, int goal, int step) {
        if (value < goal) value += step;
        else if (value > goal) value -= step;
    }

    template<class Host>
    void fadeOrSave(Host& host) {
        switch (state) {
        case State::opening:
            if (white) --white;
            else next = State::choosing;
            break;
        case State::saving:
            if (mustSave) {
                if (!host.save()) break;
                host.sound(savedSound);
            }
            next = State::leaving;
            break;
        case State::leaving:
            if (white == 31) next = State::closed;
            else ++white;
            break;
        default:
            break;
        }
    }

    // 020CB4A0
    void slide() {
        approach(background, backgroundGoal, 1);
        approach(panel, panelGoal, 4);
        if (state == State::asking && panel == panelGoal) next = State::answering;
    }

    // 020CAA64
    template<class Host>
    void updateButtons(const Input& input, Host& host) {
        switch (state) {
        case State::choosing:
            if (wait) --wait;
            else if (input.pressed) choose(input, host);
            break;
        case State::blinking:
            if (--wait == 0) gather();
            break;
        case State::gathering:
            if (arrived()) next = State::asking;
            break;
        case State::returning:
            if (wait) {
                --wait;
                spread();
            } else if (arrived()) {
                title = true;
                next = State::choosing;
            }
            break;
        default:
            break;
        }
    }

    // 020CADA4
    template<class Host>
    void choose(const Input& input, Host& host) {
        for (int i = 0; i < languages; ++i) {
            const Place& place = at[unsigned(i)];
            const bool large = i == chosen;
            if (!inside(input, place.x / one, place.y / one, large ? 120 : 104, large ? 40 : 32)) continue;
            before = chosen;
            chosen = i;
            title = false;
            wait = blinkFrames;
            next = State::blinking;
            host.sound(acceptSound);
            return;
        }
    }

    // 020CAC78. The chosen button comes to the middle, the others leave the
    // screen; the one that was there goes where the chosen one has been.
    void gather() {
        const Place start = at[unsigned(chosen)];
        from = at;
        for (int i = 0; i < languages; ++i) {
            Place& goal = to[unsigned(i)];
            goal = i == before ? start : at[unsigned(i)];
            goal.x += 3 * (goal.x - middle.x);
            goal.y += 3 * (goal.y - middle.y);
        }
        if (before != chosen) at[unsigned(before)] = shrunk;
        to[unsigned(chosen)] = before == chosen ? raised : grown;
        moving.fill(true);
        titleAt = 60;
        backgroundGoal = 272;
        next = State::gathering;
    }

    // 020CA634
    void spread() {
        from = at;
        for (int i = 0; i < languages; ++i) {
            const Place& place = at[unsigned(i)];
            to[unsigned(i)] = i == chosen ? middle : corners[(place.x > middle.x) + 2u * (place.y > middle.y)];
        }
        moving.fill(true);
        titleAt = 76;
        backgroundGoal = 256;
    }

    // 020CAFCC. A sixteenth of the way in each frame, until the goal is passed.
    static bool glide(int& value, int start, int goal) {
        const int step = (goal - start) / 16;
        value += step;
        if (step > 0 ? value <= goal : step < 0 && value >= goal) return false;
        value = goal;
        return true;
    }

    bool arrived() {
        bool all = true;
        for (unsigned i = 0; i < languages; ++i) {
            if (!moving[i]) continue;
            const bool x = glide(at[i].x, from[i].x, to[i].x), y = glide(at[i].y, from[i].y, to[i].y);
            moving[i] = !(x && y);
            if (moving[i]) all = false;
            else if (state == State::gathering && int(i) == chosen) at[i] = raised; // Now in its large size.
        }
        return all;
    }

    // 020CA178
    template<class Host>
    void answer(const Input& input, Host& host) {
        bool accepted = false;
        if (!input.down) {
            if (input.accept) accepted = true;
            else if (input.change) choice = !choice;
        } else if (input.pressed) {
            const bool onYes = inside(input, 51, 165, 48, 20), onNo = inside(input, 163, 165, 48, 20);
            if (!onYes && !onNo) return;
            accepted = choice == onYes;
            choice = onYes;
        }
        if (!accepted) return;
        host.sound(choice ? acceptSound : refuseSound);
        next = choice ? State::saving : State::returning;
    }

    // 020C9D10
    void enter(State entered) {
        state = entered;
        switch (state) {
        case State::choosing:
            wait = 1;
            break;
        case State::asking:
            choice = true;
            panelGoal = 256;
            break;
        case State::answering:
            question = title = true;
            break;
        case State::returning:
            question = title = false;
            panelGoal = 208;
            wait = 1;
            break;
        default:
            break;
        }
    }
};

} // namespace spectrobes
