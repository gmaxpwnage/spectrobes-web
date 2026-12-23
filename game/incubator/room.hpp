#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

#include "../core/geometry.hpp"
#include "chamber.hpp"

// The room of a chamber, from which the player reaches everything else (ASUE,
// ARM9 overlay 2, scene 0209F820). They can stroke the two Spectrobes, look at
// one, and lay out the minerals that they brought along. Lengths are in 1/4096.
namespace spectrobes::incubator {

class Room {
public:
    enum class View : uint8_t { overview, status, feeding };
    enum class Step : uint8_t { idle, chosen, stroking, asking, laying };
    // The buttons of the menu. Each one but `status` leads to another scene.
    enum class Choice : uint8_t { none, status, minerals, moving, parts, lights, back };
    enum class Phase : uint8_t { open, evolving, closed };

    // A button slides in from the corner at the lower right, and out again
    // during the other views. Places are in 1/65536 of a pixel.
    struct Button {
        int32_t x = 0, y = 0;
        uint32_t left = 0, speed = 0; // How far it still has to go.
        int direction = 1;
        std::optional<View> seen;

        // 020986C8 with 02098904, 0209898C and 020989CC
        void update(View view) {
            left = left > speed ? left - speed : 0;
            x += int32_t(speed) * direction;
            y += int32_t(speed) * direction;
            if (!left) speed = 0;
            else if (speed && left <= speed * 2) speed = std::max(speed / 2, 4096u);

            if (seen == view) return;
            seen = view;
            const int column = x >> 16, row = y >> 16, distance = std::min(256 - column, 192 - row);
            if (view == View::overview && (column > 224 || row > 160)) slide(32 - distance, -1);
            else slide(distance, 1);
        }

    private:
        void slide(int distance, int toward) {
            left = uint32_t(distance) << 16;
            speed = left / 4;
            direction = toward;
        }
    };

    // One of the minerals that the player brought along.
    struct Mineral {
        enum class State : uint8_t { gone, onTray = 1, held = 3, laid = 4 };
        State state = State::gone;
        Vector3 position{};
        bool onGround = false; // Those on the tray at the top are drawn smaller.
    };

    struct Input {
        bool pressed = false, down = false; // The pen.
        int x = 0, y = 0;
        bool back = false;
        std::optional<uint8_t> partner; // The Spectrobe under the pen,
        std::optional<uint8_t> mineral; // and the mineral, if the pen was just pressed.
        Vector3 nearPoint{};            // Where the view ray of the pen starts.
    };

    // `feeding` after the choice of the minerals. The last two buttons only
    // come with events 317 and 321.
    Room(bool feeding, const std::array<uint8_t, 5>& tray, bool hasParts, bool hasLights)
        : shown(feeding ? View::feeding : View::overview), current(feeding ? Step::laying : Step::idle) {
        for (unsigned i = 0; i < 5; ++i)
            if (tray[i]) minerals[i].state = Mineral::State::onTray;
        constexpr struct { int x, y; } corners[] = {{192, 192}, {224, 192}, {256, 192}, {256, 128}, {256, 160}};
        for (unsigned i = 0; i < 5; ++i) {
            if ((i == 3 && !hasParts) || (i == 4 && !hasLights)) continue;
            auto& button = buttons[i].emplace();
            button.x = corners[i].x << 16, button.y = corners[i].y << 16;
        }
    }

    View view() const { return shown; }
    Step step() const { return current; }
    Phase phase() const { return state; }
    // Where the player goes once the phase is `closed`. `none` is the evolution.
    Choice choice() const { return wanted; }
    // The one whose status is shown, or who evolves.
    std::optional<uint8_t> partner() const { return selected; }
    // Who can be picked now, one bit each.
    uint8_t candidates() const { return current == Step::asking ? mask : 0; }
    // Time goes by twice as fast for someone who is stroked.
    bool strokes(uint8_t partner) const { return stroked && touched == partner; }
    int frames() const { return count; }

    // A mineral changes the one who has eaten it (0209B784).
    template<class Host>
    void evolve(uint8_t who, Host& host) {
        selected = who;
        host.sound(evolutionSound);
        host.express(who, chosenFeeling);
        state = Phase::evolving;
        count = 0;
    }

    std::array<std::optional<Button>, 5> buttons;
    std::array<Mineral, 5> minerals;

    // Once per frame. `feelings` are those of the two walkers. The host has
    //   sound(id), voice(partner) and express(partner, feeling)
    template<class Host>
    void update(const Input& input, const Chamber& chamber, const std::array<uint8_t, 2>& feelings, Host& host) {
        if (state == Phase::closed) return;
        for (auto& button : buttons)
            if (button) button->update(shown);
        if (state == Phase::evolving) { // 0209EF94
            if (++count > 100) state = Phase::closed;
            return;
        }
        const auto button = pressedButton(input);
        stroked = false;
        // Nobody can leave while a mineral lies on the ground.
        const bool tidy = std::all_of(minerals.begin(), minerals.end(), [](auto& m) { return m.state <= Mineral::State::onTray; });
        if (shown == View::feeding) letGo();

        Outcome outcome = Outcome::none;
        switch (current) {
        case Step::idle: outcome = idle(input, button, chamber, feelings, host); break;
        case Step::chosen: outcome = wait(chamber); break;
        case Step::stroking: stroke(input, chamber, feelings, host); break;
        case Step::asking: outcome = ask(input); break;
        case Step::laying: lay(input, tidy, host); break;
        }
        lastFeelings = feelings;
        if (shown == View::feeding) {
            place(input);
            // The meal is over.
            if (std::all_of(minerals.begin(), minerals.end(), [](auto& m) { return m.state == Mineral::State::gone; })) {
                show(View::overview);
                return;
            }
        }
        if (outcome == Outcome::evolve) { // 0209F2E8
            host.sound(evolutionSound);
            host.express(*selected, chosenFeeling);
            state = Phase::evolving;
            count = 0;
        } else if (outcome == Outcome::done) {
            finish(host);
        }
    }

private:
    enum class Outcome { none, done, evolve };
    static constexpr int move = 2, cancel = 3, refuse = 4, statusSound = 144, evolutionSound = 156;
    static constexpr uint8_t wantsToEvolve = 5, chosenFeeling = 6;

    View shown;
    Step current;
    Phase state = Phase::open;
    Choice wanted = Choice::none;
    std::optional<uint8_t> selected;
    uint8_t mask = 0, touched = 0;
    std::array<uint8_t, 2> lastFeelings{255, 255};
    int count = 0;
    bool stroked = false;
    bool holding = false; // A mineral, since the pen was pressed.

    static bool grown(const Chamber& chamber, unsigned i) {
        if (!chamber.partners[i]) return false;
        const auto species = chamber.partners[i]->record.species;
        return species >= 100 && species != 225;
    }

    // 0209B188
    static bool possible(Choice choice, const Chamber& chamber) {
        if (choice == Choice::status || choice == Choice::minerals) return chamber.partners[0] || chamber.partners[1];
        return choice != Choice::parts || grown(chamber, 0) || grown(chamber, 1);
    }

    Choice pressedButton(const Input& input) const {
        if (input.back) return Choice::back;
        if (!input.pressed) return Choice::none;
        auto inside = [&](int x, int y, int width, int height) {
            return input.x >= x && input.x < x + width && input.y >= y && input.y < y + height;
        };
        if (inside(208, 0, 48, 24)) return Choice::back;
        if (shown != View::overview) return Choice::none;
        for (unsigned i = 0; i < buttons.size(); ++i) {
            const auto& button = buttons[i];
            if (button && inside(button->x >> 16, button->y >> 16, 32, 32)) return Choice(i + 1);
        }
        return Choice::none;
    }

    template<class Host>
    void choose(Choice choice, Host& host) {
        current = Step::chosen;
        wanted = choice;
        count = 0;
        host.sound(choice == Choice::back ? cancel : move);
    }

    // 0209C2A4, the first of five steps.
    template<class Host>
    Outcome idle(const Input& input, Choice button, const Chamber& chamber, const std::array<uint8_t, 2>& feelings, Host& host) {
        if (button != Choice::none) {
            if (possible(button, chamber)) choose(button, host);
            else host.sound(refuse);
        } else if (input.partner) {
            current = Step::stroking;
            touched = *input.partner;
            count = 1;
            if (feelings[touched] == wantsToEvolve && shown == View::overview && input.pressed) {
                selected = touched;
                return Outcome::evolve;
            }
        } else if (shown == View::status && input.pressed) {
            choose(Choice::back, host);
        }
        return Outcome::none;
    }

    // For the status and the parts the player has to pick one of the two.
    Outcome wait(const Chamber& chamber) {
        ++count;
        if (wanted == Choice::status || wanted == Choice::parts) {
            current = Step::asking;
            mask = wanted == Choice::status ? 3 : uint8_t(grown(chamber, 0) | grown(chamber, 1) << 1);
            return Outcome::none;
        }
        return count == 30 ? Outcome::done : Outcome::none;
    }

    // After 15 frames on the same Spectrobe it shows its mood.
    template<class Host>
    void stroke(const Input& input, const Chamber& chamber, const std::array<uint8_t, 2>& feelings, Host& host) {
        if (!input.partner) return rest();
        if (touched != *input.partner) {
            touched = *input.partner;
            count = 1;
            return;
        }
        if (++count <= 15) return;
        if (feelings[touched] != lastFeelings[touched]) host.voice(touched);
        host.express(touched, uint8_t(uint8_t(chamber.partners[touched]->mood) + 1));
        stroked = true;
    }

    Outcome ask(const Input& input) {
        if (!input.pressed) return Outcome::none;
        if (input.partner && mask >> *input.partner & 1) {
            selected = *input.partner;
            return Outcome::done;
        }
        rest();
        return Outcome::none;
    }

    void rest() {
        current = Step::idle;
        wanted = Choice::none;
        count = 0;
    }

    void letGo() {
        for (auto& mineral : minerals)
            if (!holding && mineral.state == Mineral::State::held)
                mineral.state = mineral.onGround ? Mineral::State::laid : Mineral::State::onTray;
    }

    template<class Host>
    void lay(const Input& input, bool tidy, Host& host) {
        if (holding) {
            holding = input.down;
            return;
        }
        if (input.mineral) {
            minerals[*input.mineral].state = Mineral::State::held;
            holding = true;
        } else if (tidy && pressedButton(input) == Choice::back) {
            choose(Choice::back, host);
        }
    }

    // 0209B2AC
    void place(const Input& input) {
        constexpr int trayHeight = 244736, trayDepth = 64 * 4096;
        for (int i = 0; i < 5; ++i) {
            auto& mineral = minerals[unsigned(i)];
            if (mineral.state == Mineral::State::onTray) {
                mineral.position = {i * 14336 - 28672, trayHeight, trayDepth};
            } else if (mineral.state == Mineral::State::laid) {
                mineral.position.y = std::max(mineral.position.y - 4096, 0);
            } else if (mineral.state == Mineral::State::held && holding) {
                mineral.onGround = input.x < 70 || input.x >= 186 || input.y >= 24;
                mineral.position = mineral.onGround ? groundUnder(input) : Vector3{(input.x - 128) * 672, trayHeight, trayDepth};
            }
        }
    }

    // 0209AA8C. An approximation instead of a cut with the ground.
    static Vector3 groundUnder(const Input& input) {
        constexpr int edge = 48 * 4096;
        const int row = std::clamp(input.y, 24, 98), from = 192 - row;
        return {std::clamp(input.nearPoint.x * from / 192, -edge, edge), 29 * 4096,
                std::clamp(input.nearPoint.z - input.nearPoint.y * 3 / 2, -edge, edge)};
    }

    // 0209EE24 and 0209EB98
    void show(View view) {
        shown = view;
        rest();
        if (view == View::overview) selected.reset();
    }

    template<class Host>
    void finish(Host& host) {
        if (shown == View::status) {
            show(View::overview);
        } else if (shown == View::overview && wanted == Choice::status) {
            host.sound(statusSound);
            show(View::status);
        } else {
            state = Phase::closed;
        }
    }
};

} // namespace spectrobes::incubator
