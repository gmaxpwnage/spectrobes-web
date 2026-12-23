#pragma once

// The status screen of the Mobile: the player and the seven Spectrobes of the
// team, with a model of the one that was tapped. 020B7B08, scene
// Seq_MobStatus of overlay 6.

#include <array>
#include <cstdint>

namespace spectrobes {

// The host supplies sound(id), showModel(slot) and showGear(gear).
class MobileStatus {
public:
    static constexpr int player = 0, child = 1, slots = 8; // Slot 1 is the first of the team.
    static constexpr int selectSound = 1, closeSound = 3, pictureFrames = 4;

    struct Input {
        int x = 0, y = 0;
        bool pressed = false;                       // The pen, in this frame.
        bool back = false;                          // Button B, in this frame.
        bool shoulder = false, shoulderHeld = false; // L or R.
    };

    // Whether the team has someone in each place, and which of its three gloves the player owns. `pictureLeft` is how
    // many frames the picture of the button still has.
    MobileStatus(const std::array<bool, slots - 1>& team, const std::array<bool, 3>& gear, int pictureLeft = pictureFrames)
        : team(team), gear(gear), pictureLeft(pictureLeft) {}

    int shown() const { return slot; }
    int shownGear() const { return glove; }
    bool detailsVisible() const { return details; }
    bool modelVisible() const { return modelLoaded; }
    bool closed() const { return state == State::closed; }
    bool decided() const { return state >= State::closing; }
    bool leaving() const { return state == State::leaving; }
    int blinked() const { return blinks; }

    template<class Host>
    void update(const Input& input, Host& host) {
        if (state == State::closing) state = State::closed;
        if (input.back) close(host);
        if (input.pressed && state == State::open) select(input);
        showDetails(input);
        if (slot != selected) host.sound(selectSound);
        if (state == State::leaving) blink();
        else if (state == State::open && input.pressed && onBack(input)) close(host);
        moveModel(input, host);
        if (slot != selected) {
            slot = selected;
            modelLoaded = false;
            mustLoad = true;
            step = Details::hiding;
        }
        if (!--pictureLeft) pictureLeft = pictureFrames;
    }

private:
    enum class State : uint8_t { open, leaving, closing, closed };
    enum class Details : uint8_t { waiting, showing, hiding };

    std::array<bool, slots - 1> team;
    std::array<bool, 3> gear;
    State state = State::open;
    int slot = player, selected = player, glove = 0;

    bool modelLoaded = true, mustLoad = false;

    Details step = Details::waiting;
    bool details = false, armed = false;

    // The button at the top blinks ten times before the screen closes.
    int pictureLeft, blinks = 0;

    bool occupied(int i) const { return i == player || team[unsigned(i - 1)]; }
    static bool onBack(const Input& input) { return input.x >= 200 && input.x < 256 && input.y >= 0 && input.y < 24; }

    template<class Host>
    void close(Host& host) {
        if (state != State::open) return;
        state = State::leaving;
        host.sound(closeSound);
    }

    // 020B8558. Two columns with four fields each.
    void select(const Input& input) {
        for (int i = 0; i < slots; ++i) {
            const int x = i % 2 ? 192 : 64, y = 44 + i / 2 * 40;
            if (input.x < x - 60 || input.x >= x + 60 || input.y < y - 20 || input.y >= y + 20) continue;
            if (occupied(i)) selected = i;
            return;
        }
    }

    // 020BAE70. A text about a grown Spectrobe, as long as L or R is held.
    void showDetails(const Input& input) {
        switch (step) {
        case Details::waiting:
            if (input.shoulder) armed = true;
            if (input.shoulderHeld) {
                if (armed && !details) step = Details::showing;
            } else if (details) {
                step = Details::hiding;
            }
            break;
        case Details::showing:
            details = slot > child && occupied(slot);
            step = Details::waiting;
            break;
        case Details::hiding:
            details = armed = false;
            step = Details::waiting;
            break;
        }
    }

    void blink() {
        if (blinks == 10) {
            blinks = 0;
            state = State::closing;
        } else if (pictureLeft == 1) {
            ++blinks;
        }
    }

    // 020B8A98
    template<class Host>
    void moveModel(const Input& input, Host& host) {
        if (mustLoad || (!input.shoulder && !modelLoaded)) {
            mustLoad = false;
            modelLoaded = true;
            if (slot == player) glove = 0;
            host.showModel(slot);
        } else if (input.shoulder && slot == player) {
            nextGear(host);
        } else if (input.shoulder && slot != child) {
            modelLoaded = false; // It appears again in the next frame.
        }
    }

    template<class Host>
    void nextGear(Host& host) {
        const int before = glove;
        do glove = (glove + 1) % 3;
        while (glove != before && !gear[unsigned(glove)]);
        if (glove == before) return;
        host.sound(selectSound);
        host.showGear(glove);
    }
};

} // namespace spectrobes
