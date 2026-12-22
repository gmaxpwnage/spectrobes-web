#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// Seq_SpeViewer in overlay 8 (steps at 020B1C00: 020AB020, 020A9C74,
// 020A9C20): a developer's viewer for the models of Spectrobes and Krawl.
// Only the launcher (overlay 10) starts it. The camera keys are
// `steerViewer` in scene_camera.hpp.
//
// The upper screen lists five rows: the sheet (0 Spectrobes, 1 Krawl), the
// entry on that sheet, the motion, the colour and the custom part. Up and
// down pick a row, left and right change it. Select turns the menu off, so
// that the direction keys move the camera instead.
struct ModelViewer {
    enum Row : uint16_t { sheet, entry, motion, color, part };
    enum class Task { fadeIn, waitRelease, browse, fadeOut, done };
    enum class Event {
        reload,  // 020AA1B4: unload the old species, load the new one (TeamDisplay::load in battle/team_display.hpp)
        animate, // 020198A4: advance the clips of the model
        leave    // 02020054
    };
    enum Keys : uint16_t { a = 1, b = 2, select = 4, start = 8, right = 16, left = 32, up = 64, down = 128,
                           r = 256, l = 512 };

    // 020B3384: 69 Spectrobes and 67 Krawl. The second sheet ends in two
    // unused entries.
    static uint16_t species(unsigned sheet, unsigned entry) {
        if (sheet == 0) return uint16_t(entry < 22 ? entry + 1 : entry < 44 ? entry + 79 : entry + 157);
        if (entry < 46) return uint16_t(entry + 1);
        if (entry < 67) return uint16_t(100 * ((entry - 46) / 3 + 1) + (entry - 46) % 3 + 1);
        return 1;
    }
    static unsigned entries(unsigned sheet) { return sheet == 0 ? 69 : 67; }

    // 020AB630: three digits of a number up to 999, with 10 for a blank
    // leading digit. A zero still shows its last digit.
    static std::array<uint16_t, 3> digits(int value) {
        if (value > 999) value = 999;
        std::array<uint16_t, 3> out{uint16_t(value / 100), uint16_t(value % 100 / 10), uint16_t(value % 10)};
        if (out[0] == 0) {
            out[0] = 10;
            if (out[1] == 0) out[1] = 10;
        }
        return out;
    }

    // The viewer at work+0x11BA4, reset by 020AB488.
    uint16_t row = 0;
    std::array<uint16_t, 5> settings{0, 0, 3, 0, 0}; // sheet, entry, motion, color, part
    std::array<uint16_t, 5> applied{0, 0, 3, 0, 0};
    std::array<uint16_t, 3> rotation{};               // the model's turn, copied each frame
    bool paused = false;
    uint16_t delay = 0;

    Task task = Task::fadeIn;
    std::array<int, 2> brightness{31, 31};

    // 020A9F54: shared by the tasks that wait for the pen and for Start.
    template<class Host>
    void inspect(uint16_t held, uint16_t pressed, bool tapped, Host& host) {
        if (settings != applied) {
            host(Event::reload, settings[sheet], species(applied[sheet], applied[entry]),
                 species(settings[sheet], settings[entry]), settings[color], settings[part], settings[motion]);
        }
        applied = settings;
        if (held & select) {
            if (pressed & a) rotation = {}; // 020AAB8C
        } else {
            if (held & l) rotation[1] = uint16_t(rotation[1] + 200);
            else if (held & r) rotation[1] = uint16_t(rotation[1] - 200);
            if (held & a) rotation[0] = uint16_t(rotation[0] + 200);
            else if (held & b) rotation[0] = uint16_t(rotation[0] - 200);
            if (tapped) paused = !paused;
        }
        if (!paused) host(Event::animate, 0, 0, 0, 0, 0, 0);
    }

    // 020AB874, the callback of the menu text. Left and right repeat every
    // five frames while held and wrap around.
    void menu(uint16_t held, uint16_t pressed) {
        if (held & select) return;
        if (pressed & up) {
            if (row) --row;
        } else if (pressed & down) {
            if (row < 4) ++row;
        }
        const int step = held & left ? -1 : held & right ? 1 : 0;
        if (step && !delay) {
            delay = 5;
            const unsigned limit = row == sheet ? 2 : row == entry ? entries(settings[sheet]) : row == motion ? 16 : 3;
            uint16_t& value = settings[row];
            value = uint16_t(step < 0 ? (value ? value - 1 : limit - 1) : (value + 1u >= limit ? 0 : value + 1));
            if (row == sheet) settings[entry] = 0;
        }
        if (delay) --delay;
    }

    static bool fade(std::array<int, 2>& levels, int target) {
        const bool arrived = levels[0] == target && levels[1] == target;
        for (int& level : levels) if (level != target) level += target ? 1 : -1;
        return arrived;
    }

    // One call of 020A9C74. `held` and `pressed` are the visible buttons
    // (02089B70+10 and +14), `penDown` the stylus bit at 02089BA0 and
    // `tapped` bit 2 of 02089BD6.
    template<class Host>
    void update(uint16_t held, uint16_t pressed, bool penDown, bool tapped, Host&& host) {
        switch (task) {
        case Task::fadeIn: // 020A9EB8
            if (fade(brightness, 0)) task = Task::waitRelease;
            break;
        case Task::waitRelease: // 020A9DE8
            inspect(held, pressed, tapped, host);
            if (!penDown) task = Task::browse;
            break;
        case Task::browse: // 020A9DB8
            inspect(held, pressed, tapped, host);
            if (pressed & start) task = Task::fadeOut;
            break;
        case Task::fadeOut: // 020A9E18
            if (fade(brightness, 31)) task = Task::done;
            break;
        case Task::done: break;
        }
        if (task == Task::done) host(Event::leave, 0, 0, 0, 0, 0, 0);
        menu(held, pressed);
    }
};

} // namespace spectrobes
