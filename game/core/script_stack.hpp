#pragma once

#include <array>
#include <cstdint>

// The script stack of the ARM9 (ASUE 02011B44 to 02011D90), which the Wi-Fi
// scene of overlay 11 runs on. A script is a table of callbacks, and a level of
// the stack holds a script and the place in it. A callback stays in place until
// it asks for the next one. Its result says how the frame goes on.
namespace spectrobes {

struct ScriptStack {
    static constexpr unsigned depth = 15;
    static constexpr uint16_t empty = 0xFFFF;
    enum Result : int {
        wait = 0,       // The next frame goes on from the level's place.
        leave = 1,      // The script is over; the level below goes on in the next frame.
        proceed = 2     // Go on within this frame.
    };
    struct Level {
        uint32_t script = 0;
        uint16_t step = 0;
    };

    std::array<Level, depth> levels{};
    uint16_t level = empty;                           // +120
    uint16_t shownLevel = empty, shownStep = empty;   // +122 and +124: the callback that ran last.
    bool moved = false;                               // +132: the callback has changed the script already.
    bool overflow = false;                            // The game halts (02041C90), as after a second move.

    void next() {  // 02011B44
        if (moved) overflow = true;
        ++levels[level].step;
    }
    void jump(uint32_t script) {  // 02011C50
        if (level == empty) level = 0;
        moved = true;
        levels[level] = {script, 0};
    }
    void call(uint32_t script) {  // 02011B8C: runs before the rest of the current script.
        if (uint16_t(level + 1) >= depth) {
            overflow = true;
            return;
        }
        moved = true;
        levels[++level] = {script, 0};
    }
    void insert(uint32_t script) {  // 02011BDC: runs once the current script is over.
        if (level == empty) level = 0;
        if (level + 1u >= depth) {
            overflow = true;
            return;
        }
        levels[level + 1] = levels[level];
        levels[level++] = {script, 0};
    }
    void drop() {  // 02011B78
        if (level) --level;
    }
    void unwind(uint16_t to) { level = to; }  // 02011B70

    // 02011C88. One frame; false once the last script is over. `host` has
    // callback(script, step), which runs an entry and returns its Result.
    template<class Host>
    bool run(Host&& host) {
        if (level == empty) return false;
        for (;;) {
            if (shownLevel != level || shownStep != levels[level].step) {
                shownLevel = level;
                shownStep = levels[level].step;
            }
            moved = false;
            const int result = host.callback(levels[level].script, levels[level].step);
            if (result == proceed) continue;
            if (result != leave) return true;
            if (!level) return false;
            --level;
            return true;
        }
    }
};

} // namespace spectrobes
