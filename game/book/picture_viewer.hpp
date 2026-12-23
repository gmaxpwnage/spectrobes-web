#pragma once

#include <array>
#include <cstdint>

#include "../save/collection.hpp"

// The viewer of the picture book (`Seq_Pict_view_spe`, ARM9 overlay 3, 020A80CC).
// It shows one family of Spectrobes with its colours and custom parts, or the
// special forms. Here is what the buttons do. The 3D models are left to the host:
// only their size and turn are kept.
namespace spectrobes {

// One form of a family (020AA3C4).
struct ViewerForm {
    uint16_t species = 0;
    bool known = false;
    std::array<bool, 3> parts{}, colors{};
    int size = 0;       // 02022E44 shifted right by two: the scale that the model grows to.
    uint8_t facing = 0; // 020B1008 by the species' row, in degrees.
};

// The child, the grown and the evolved form of family `family` (0 to 24). The last
// three families have only one form, which stands in the third place.
// `everything` is the switch at save+0x1BFF that shows every form, colour and part (020AA0D0).
inline std::array<ViewerForm, 3> viewerForms(const Collection& collection, unsigned family, bool everything) {
    std::array<ViewerForm, 3> forms{};
    const bool single = family >= 22;
    for (unsigned i = single ? 2 : 0; i < 3; ++i) {
        auto& form = forms[i];
        form.species = uint16_t(family + 1 + 100 * i);
        // Children have no parts. The last family has none either.
        const bool partsExist = i > 0 && family + 1 < 25;
        // The book opens a single form only when it is known.
        form.known = everything || single || collection.knows(form.species);
        for (unsigned n = 0; n < 3; ++n) {
            form.parts[n] = partsExist && (everything || collection.knowsPart(form.species, n));
            form.colors[n] = everything || collection.knowsColor(form.species, n);
        }
    }
    return forms;
}

struct ViewerInput {
    bool pressed = false; // The pen touched the screen in this frame.
    int x = 0, y = 0;
    bool back = false;            // B, pressed in this frame.
    bool turnLeft = false, turnRight = false; // L and R, held.
};

// What the viewer does in each frame (the steps of 020AFA6C and 020AFA88).
enum class ViewerState : uint8_t {
    changing,   // Brings in the form that the arrows asked for.
    shown,      // Waits for the player.
    leaving,    // Counts 50 frames, then the scene ends.
    partChosen, colorChosen,
    shrinking,  // The model gets smaller before another form comes.
    growing     // The model grows to its size.
};

class FamilyViewer {
public:
    using State = ViewerState;
    static constexpr unsigned wholeFamilies = 22, lastFamily = 24;
    static constexpr int degree = 182, leaveFrames = 50;
    static constexpr int stepSound = 1, backSound = 3;

    // 020AAFF0 and 020A9010, with the buttons of 020A9840.
    FamilyViewer(const std::array<ViewerForm, 3>& forms, unsigned family)
        : forms(forms), family(family) {
        const bool single = family >= wholeFamilies;
        place = single ? 2 : 0;
        color = firstOf(this->forms[place].colors);
        if (single) part = firstOf(this->forms[2].parts);
        if (single || this->forms[0].known) load();
        for (unsigned i = 0; i < 3; ++i) colorButtons[i] = {color, place, state};
        for (auto& button : partButtons) button.lastState = state;
        for (auto& arrow : partArrows) arrow.lastPlace = place, arrow.lastState = state;
    }

    State current() const { return state; }
    unsigned form() const { return place; }
    unsigned shownColor() const { return color; }
    unsigned shownPart() const { return part; }
    // Set while the part turns to the next one that the player knows.
    bool turningPart() const { return flags & (turnOn | turnBack); }
    bool loaded() const { return modelLoaded; }
    int scale() const { return size; }
    int targetScale() const { return target; }
    uint16_t angle() const { return turn; }
    bool leaving() const { return backPressed; }
    int leaveTime() const { return waited; }
    bool closed() const { return done; }
    unsigned rawFlags() const { return flags; }

    // 020A80CC, followed by the buttons in the order they were made. `sound` takes a number.
    template<class Sound>
    void update(const ViewerInput& input, Sound&& sound) {
        if (done) return;
        advance(input);
        for (unsigned i = 0; i < 3; ++i) pressColor(i, input, sound);
        if (family < lastFamily) {
            for (unsigned i = 0; i < 2; ++i) pressPartButton(i, input, sound);
            for (unsigned i = 0; i < 2; ++i) pressPartArrow(i, input, sound);
            turnPart();
        }
        if (family < wholeFamilies)
            for (unsigned i = 0; i < 2; ++i) pressArrow(i, input, sound);
        pressBack(input, sound);
    }

    // The parts of a frame for a host that runs the buttons with their sprites: the task, then one call for each button.
    enum : uint8_t { turnBack = 0x10, turnOn = 0x20, previous = 0x40, next = 0x80 };
    void advance(const ViewerInput& input) {
        step();
        // 020A8DA4
        if (input.turnLeft) turn = uint16_t(turn - degree);
        else if (input.turnRight) turn = uint16_t(turn + degree);
    }

    static bool inside(const ViewerInput& input, int left, int top, int right, int bottom) {
        return input.pressed && input.x >= left && input.x <= right && input.y >= top && input.y <= bottom;
    }

    // 020AB680. The three colours; a button reacts in the frame after it changed.
    struct ColorButton {
        unsigned lastColor, lastPlace;
        State lastState;
    };
    template<class Sound>
    void pressColor(unsigned i, const ViewerInput& input, Sound& sound) {
        auto& button = colorButtons[i];
        if (forms[place].colors[i]) {
            const bool changed = button.lastColor != color || button.lastPlace != place;
            button.lastColor = color;
            const int left = 32 + 72 * int(i);
            if (!changed && i != color && button.lastState == State::shown && !turningPart() &&
                inside(input, left, 96, left + 55, 127)) {
                color = i;
                state = State::colorChosen;
                sound(stepSound);
            }
        }
        button.lastState = state;
        button.lastPlace = place;
    }

    // 020AC03C, the round buttons beside the model. They sleep (020ABFD8) while
    // the form has fewer than two known parts, and then forget the last state.
    struct PartButton {
        bool awake = true;
        State lastState;
    };
    template<class Sound>
    void pressPartButton(unsigned i, const ViewerInput& input, Sound& sound) {
        auto& button = partButtons[i];
        const bool usable = place != 0 && partsKnown() > 1;
        if (!button.awake) {
            button.awake = usable;
            return;
        }
        if (!usable) {
            button.awake = false;
            return;
        }
        const int left = i == 0 ? 234 : 166;
        if (button.lastState == State::shown && inside(input, left, 64, left + 24, 88)) {
            flags |= i == 0 ? turnOn : turnBack;
            sound(stepSound);
        }
        button.lastState = state;
    }

    // 020AC378, the arrows over the next and the last part. Each one asks whether
    // its part is known only when the form or the turn changes. Asleep (020AC2D0)
    // it only waits for a form with parts.
    struct PartArrow {
        bool awake = true, fresh = true, available = false;
        unsigned lastPlace;
        State lastState;
    };
    template<class Sound>
    void pressPartArrow(unsigned i, const ViewerInput& input, Sound& sound) {
        auto& arrow = partArrows[i];
        const unsigned ahead = i + 1;  // The part after or before the shown one.
        const bool usable = place != 0 && forms[place].known;
        if (!arrow.awake) {
            arrow.awake = usable;
            return;
        }
        if (turningPart()) {
            arrow.fresh = true;
        } else {
            if (arrow.fresh || arrow.lastPlace != place) {
                arrow.available = forms[place].parts[(part + ahead) % 3];
                arrow.fresh = false;
            }
            if (usable) {
                const int middle = i == 0 ? 176 : 240;
                if (arrow.lastState == State::shown && arrow.available &&
                    inside(input, middle - 12, 28, middle + 12, 44)) {
                    flags |= i == 0 ? turnOn : turnBack;
                    sound(stepSound);
                }
            } else {
                arrow.awake = false;
            }
        }
        arrow.lastPlace = place;
        arrow.lastState = state;
    }

    // 020AB970. The part turns one place every twelve frames, past the unknown ones.
    void turnPart() {
        if (!turningPart()) {
            turning.fresh = true;
            return;
        }
        if (turning.fresh) {
            turning = {};
            return;
        }
        if (++turning.ticks <= 3) return;
        if (++turning.steps < 3) {
            turning.ticks = 0;
            return;
        }
        part = (part + (flags & turnOn ? 1 : 2)) % 3;
        if (forms[place].parts[part]) {
            flags &= ~(turnOn | turnBack);
            state = State::partChosen;
        } else {
            turning.steps = turning.ticks = 0;
        }
    }

    // 020AB4DC, the arrows to the other forms of the family.
    template<class Sound>
    void pressArrow(unsigned i, const ViewerInput& input, Sound& sound) {
        const bool possible = i == 0 ? place > 0 : place < 2;
        const int x = i == 0 ? 26 : 134;
        if (state == State::shown && possible && inside(input, x - 16, 4, x + 24, 28)) {
            flags |= i == 0 ? previous : next;
            state = State::shrinking;
            sound(stepSound);
        }
    }

    // 020AC594, the way back to the book. It works once.
    template<class Sound>
    void pressBack(const ViewerInput& input, Sound& sound) {
        if (state != State::shown || backPressed) return;
        if (!inside(input, 208, 0, 255, 15) && !input.back) return;
        backPressed = true;
        state = State::leaving;
        sound(backSound);
    }

private:

    static unsigned firstOf(const std::array<bool, 3>& known) {
        for (unsigned i = 0; i < 3; ++i)
            if (known[i]) return i;
        return 0;
    }
    unsigned partsKnown() const {
        unsigned count = 0;
        for (bool known : forms[place].parts) count += known;
        return count;
    }

    // 020AD700: a new model starts small, turned to its own side.
    void load() {
        modelLoaded = true;
        target = forms[place].size;
        size = 0;
        turn = uint16_t(forms[place].facing * degree);
    }

    void step() {
        switch (state) {
        case State::changing:  // 020A8994
            if (flags & next) ++place;
            else if (flags & previous) --place;
            flags &= ~(next | previous);
            color = firstOf(forms[place].colors);
            part = firstOf(forms[place].parts);
            modelLoaded = false;
            if (forms[place].known) load();
            state = State::growing;
            break;
        case State::leaving:  // 020A853C
            if (++waited >= leaveFrames) done = true;
            break;
        case State::partChosen:  // 020A87B8
            state = State::shown;
            break;
        case State::colorChosen:  // 020A8574 loads the model again at its full size, in the same turn.
            modelLoaded = true;
            target = forms[place].size;
            size = target;
            state = State::shown;
            break;
        case State::shrinking:  // 020A8470
            if (modelLoaded) size -= target / 8;
            if (!modelLoaded || size <= 0) {
                if (modelLoaded) size = 0;
                state = State::changing;
            }
            break;
        case State::growing:  // 020A8374
            if (modelLoaded) size += target / 18;
            if (!modelLoaded || size >= target) {
                if (modelLoaded) size = target;
                state = State::shown;
            }
            break;
        case State::shown:
            break;
        }
    }

    std::array<ViewerForm, 3> forms;
    unsigned family;
    State state = State::growing;
    unsigned place = 0, color = 0, part = 0;
    uint8_t flags = 0;
    bool modelLoaded = false, backPressed = false, done = false;
    int size = 0, target = 0, waited = 0;
    uint16_t turn = 0;
    std::array<ColorButton, 3> colorButtons{};
    std::array<PartButton, 2> partButtons{};
    std::array<PartArrow, 2> partArrows{};
    struct {
        bool fresh = false;
        int steps = 0, ticks = 0;
    } turning;
};

// The special forms (020AFA88): up to three models that grow together and turn with L and R.
class SpecialViewer {
public:
    using State = ViewerState;
    static constexpr int degree = FamilyViewer::degree, leaveFrames = FamilyViewer::leaveFrames;

    SpecialViewer(const std::array<bool, 3>& models, int target) : models(models), target(target) {}

    State current() const { return state; }
    int scale(unsigned i) const { return sizes[i]; }
    uint16_t angle(unsigned i) const { return turns[i]; }
    bool leaving() const { return backPressed; }
    int leaveTime() const { return waited; }
    bool closed() const { return done; }

    template<class Sound>
    void update(const ViewerInput& input, Sound&& sound) {
        if (done) return;
        advance(input);
        pressBack(input, sound);
    }

    void advance(const ViewerInput& input) {
        switch (state) {
        case State::changing:  // 020A8360
            state = State::growing;
            break;
        case State::growing:  // 020A827C
            for (unsigned i = 0; i < 3; ++i) {
                if (!models[i]) continue;
                sizes[i] += target / 16;
                if (sizes[i] >= target) sizes[i] = target, state = State::shown;
            }
            break;
        case State::leaving:
            if (++waited >= leaveFrames) done = true;
            break;
        default:
            break;
        }
        // 020A8D04
        for (unsigned i = 0; i < 3; ++i)
            if (models[i] && (input.turnLeft || input.turnRight))
                turns[i] = uint16_t(turns[i] + (input.turnLeft ? -degree : degree));
    }

    // 020AC594
    template<class Sound>
    void pressBack(const ViewerInput& input, Sound&& sound) {
        if (state == State::shown && !backPressed &&
            ((input.pressed && input.x >= 208 && input.x <= 255 && input.y >= 0 && input.y <= 15) || input.back)) {
            backPressed = true;
            state = State::leaving;
            sound(FamilyViewer::backSound);
        }
    }

private:
    std::array<bool, 3> models;
    int target;
    State state = State::growing;
    std::array<int, 3> sizes{};
    std::array<uint16_t, 3> turns{};
    bool backPressed = false, done = false;
    int waited = 0;
};

} // namespace spectrobes
