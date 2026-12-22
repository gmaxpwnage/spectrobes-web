#pragma once

#include <array>
#include <cstdint>

// Seq_TeamSelMB, overlay 7 (steps at 020E03E8: start 020CF618, frame
// 020CE264, ends 020CDF80 and 020CDF08). The team is shown before a battle
// of a course and, for a course, the screen asks whether to start. This file
// covers the start, the question, the way out and the exits. The team display
// itself (020CE874 and the sprite callbacks from 020D0F00) is not reconstructed.
namespace spectrobes {

class CourseTeam {
public:
    // The scene argument, kept at work+0x12A78 (020D0634).
    enum Mode : uint32_t { course = 1, linked = 2 };
    // Local tasks, by their handlers.
    enum class Task : uint8_t {
        display,   // 020CE79C, the team and its sprites
        decide,    // 020CE6FC
        question,  // 020CE4B0
        wait,      // 020CE464
        fade,      // 020CE3C4
        fadeIn,    // 020CE7D8, the first task
        release,   // 020CE7A8, the second
    };
    enum class Sound : uint8_t { move = 1, accept = 2, cancel = 3 };
    enum class Exit : uint8_t { battle, title, back };

    static constexpr uint32_t battleScene = 0x02074E0C, titleScene = 0x02074650, backScene = 0x020748A8;
    static constexpr uint32_t abortScene = 0x02074614;  // 020CDF08
    static constexpr uint16_t shown = 0x100, buttons = 0x10;  // bits of `flags`

    struct Input {
        bool tap = false;    // 02089BD6 bit 2
        bool held = false;   // 02089BA0 bit 0, the pen still down
        int16_t x = 0, y = 0;  // 02089BFC and 02089BFE
        uint16_t pressed = 0;  // 02089B7E
    };

    // Halfwords at work+0x11BA4: flags at +0, timer at +6, cursor at +48.
    uint16_t flags = 0;
    int16_t timer = 0, cursor = 0;
    Task task = Task::fadeIn;
    uint32_t mode;

    explicit CourseTeam(uint32_t mode) : mode(mode) {}

    // One frame of the current task. `brightness` holds the two display
    // registers (02089C7C and 02089CEC). `play` takes a Sound, `ask` draws the
    // question, `finish` ends the screen (02010B1C) and `setup` places the
    // team's sprites once the pen is lifted (020CFD00).
    template <class Play, class Ask, class Finish, class Setup>
    void step(const Input& input, std::array<uint16_t, 2>& brightness, Play&& play, Ask&& ask, Finish&& finish,
              Setup&& setup) {
        switch (task) {
        case Task::fadeIn:
            if (darken(brightness)) task = Task::release;
            break;
        case Task::release:
            if (!input.held) {
                setup();
                task = Task::display;
            }
            break;
        case Task::display:
            break;
        case Task::decide:
            if (mode == course) {
                ask();
                task = Task::question;
            } else {
                start();
            }
            break;
        case Task::question:
            question(input, play);
            break;
        case Task::wait:
            timer = int16_t(timer - 1);
            if (!timer) task = Task::fade;
            break;
        case Task::fade:
            fade(brightness, finish);
            break;
        }
    }

    // 020CE264: a linked game that has lost its partner fades out at once
    // and leaves through the third step (02010B30).
    bool abandon(bool lost) {
        if (mode != linked || !lost) return false;
        task = Task::fade;
        return true;
    }

    // 020CDF80. A course fills the opponents from its table: `entry(course, i)`
    // gives the four bytes of entry i of course `course` (table 020E91D8).
    // Courses from 7 on read the first one. The three species go to
    // save+0x1080, +0x1084 and +0x1088 and the last byte to save+0x109C.
    template <class Entry>
    Exit leave(uint8_t courseId, uint8_t cleared, Entry&& entry, std::array<uint16_t, 3>& opponents, uint16_t& group) const {
        if (mode == course) {
            const std::array<uint8_t, 4> row = entry(courseId < 7 ? courseId : 0, cleared);
            for (int i = 0; i < 3; ++i) opponents[i] = row[i];
            group = row[3];
            return Exit::battle;
        }
        return mode == linked ? Exit::title : Exit::back;
    }

private:
    void start() {
        flags |= shown;
        timer = 40;
        task = Task::wait;
    }

    static bool hit(const Input& input, int x, int y) {  // 020D0BC8
        return input.x >= x && input.x <= x + 40 && input.y >= y && input.y <= y + 20;
    }

    template <class Play>
    void answer(Play&& play) {
        if (!cursor) {
            play(Sound::accept);
            start();
        } else {
            play(Sound::cancel);
            flags &= uint16_t(~buttons);
            task = Task::display;
        }
    }

    // 020CE4B0. Yes at (75, 166) and No at (148, 166). The first tap on a
    // button only moves the cursor there. A tap anywhere skips the keys.
    template <class Play>
    void question(const Input& input, Play&& play) {
        if (input.tap) {
            for (int16_t button : {0, 1}) {
                if (!hit(input, button ? 148 : 75, 166)) continue;
                if (cursor == button) {
                    answer(play);
                } else {
                    play(Sound::move);
                    cursor = button;
                }
                return;
            }
            return;
        }
        if (input.pressed & 32) {
            if (cursor == 1) {
                play(Sound::move);
                cursor = 0;
            }
        } else if (input.pressed & 16) {
            if (cursor == 0) {
                play(Sound::move);
                cursor = 1;
            }
        }
        if (input.pressed & 1) answer(play);
    }

    // 020CE7D8. Both screens step back from white, with the same loss of
    // bits as `fade`. Returns true on the frame both start at zero.
    static bool darken(std::array<uint16_t, 2>& brightness) {
        std::array<uint16_t, 2> level{};
        for (int i = 0; i < 2; ++i) {
            level[i] = brightness[i] & 31;
            brightness[i] &= 0xC000;
        }
        const bool done = !level[0] && !level[1];
        for (int i = 0; i < 2; ++i) {
            if (level[i]) --level[i];
            brightness[i] |= level[i];
        }
        return done;
    }

    // 020CE3C4. Both screens brighten by one step a frame. The other bits of
    // the registers, except the mode in bits 14 and 15, are cleared.
    template <class Finish>
    static void fade(std::array<uint16_t, 2>& brightness, Finish&& finish) {
        std::array<uint16_t, 2> level{};
        for (int i = 0; i < 2; ++i) {
            level[i] = brightness[i] & 31;
            brightness[i] &= 0xC000;
        }
        if (level[0] == 31 && level[1] == 31) finish();
        for (int i = 0; i < 2; ++i) {
            if (level[i] < 31) ++level[i];
            brightness[i] |= level[i];
        }
    }
};

} // namespace spectrobes
