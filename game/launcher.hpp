#pragma once

#include <cstdint>
#include <array>

#include "geometry.hpp"

namespace spectrobes {

// The menu of the developers (`Seq_Launcher`, overlay 10), which starts every
// scene of the game directly. Nothing in the released game leads here. Icons of
// 32 pixels stand in rows of eight: the groups of scenes above, the scenes of
// the chosen group below them.
class Launcher {
public:
    struct Input {
        Point pen;
        bool pressed, down;
    };

    static constexpr int none = -1, iconSize = 32, perRow = 8, scenesTop = 64;
    static constexpr int startButton = 15;  // Counted like the scenes, the last icon of their second row.

    explicit Launcher(int groups) : groups(groups) {}

    int group() const { return chosenGroup; }
    int scene() const { return chosenScene; }
    int sceneCount() const { return scenes; }

    // 02096678. Returns whether the chosen scene starts. `countScenes` tells
    // the number of scenes of a group.
    template<class CountScenes>
    bool update(const Input& input, CountScenes&& countScenes) {
        const bool below = input.pen.y >= scenesTop;
        const int icon = input.pen.x / iconSize + (input.pen.y - (below ? scenesTop : 0)) / iconSize * perRow;
        if (input.pressed && below && icon == startButton && chosenGroup != none && chosenScene != none) return true;
        if (!input.down) return false;
        if (below) {
            if (icon < scenes) chosenScene = icon;
        } else if (icon < groups && icon != chosenGroup) {
            chosenGroup = icon;
            chosenScene = none;
            scenes = countScenes(icon);
        }
        return false;
    }

private:
    int groups, scenes = 0;
    int chosenGroup = none, chosenScene = none;
};

// 02096A34. The launcher plays a random piece of music for two minutes at most.
class LauncherMusic {
public:
    static constexpr int pieces = 16;

    // `ticks` is the clock of the DS. It stands in for a random number.
    template<class Host>
    void update(bool playing, uint64_t ticks, Host&& host) {
        --wait;
        if (pausing) {
            if (wait) return;
            host.play(int((ticks + (ticks >> 4)) % pieces));
            wait = 7200;
            pausing = false;
        } else if (!wait || !playing) {
            if (playing) host.fadeOut(120);
            else host.stop();
            wait = playing ? 300 : 180;
            pausing = true;
        }
    }

private:
    bool pausing = true;
    int wait = 30;
};

// Drawing side of 02096678. A group and its scenes use 16-byte entries:
// icon, two text pointers, and either a scene list or the launch address.
struct LauncherDisplay {
    static constexpr uint32_t groups = 0x02097254, iconType = 0x02097504;
    static constexpr uint32_t buildFormat = 0x02097EF4, buildDate = 0x02097F00;

    // 02095DA8. The start button occupies the last group handle.
    template<class Host>
    static int setup(Host& host) {
        host.controller(0x0206E8FC);
        int count = 0;
        while (count < 15) {
            uint32_t cell = host.word(groups + count * 16);
            if (int32_t(cell) <= 0) break;
            host.add(count, iconType, cell, count % 8 * 32, count / 8 * 32);
            ++count;
        }
        host.audio(0);
        host.add(15, iconType, 1, 224, 96);
        return count;
    }

    // 02096F14. The upper nibble selects the palette.
    static constexpr uint16_t highlight(uint16_t attr, bool on) {
        return uint16_t((attr & 0xFFF) | (on ? 0x1000 : 0));
    }

    template<class Host>
    static bool update(Launcher& menu, const Launcher::Input& input, Host& host) {
        const int oldGroup = menu.group(), oldScene = menu.scene(), oldCount = menu.sceneCount();
        const auto entries = [&](int group) { return host.word(groups + 16 * group + 12); };
        const bool start = menu.update(input, [&](int group) {
            const uint32_t list = entries(group);
            int count = 0;
            while (count < 24 && int32_t(host.word(list + 16 * count)) > 0) ++count;
            return count;
        });
        const int group = menu.group(), scene = menu.scene();
        if (start) {
            host.launch(host.word(entries(group) + 16 * scene + 12));
            return true;
        }
        auto labels = [&](uint32_t entry, int y) {
            host.text(8, y, host.word(entry + 4));
            host.text(8, y + 8, host.word(entry + 8));
        };
        if (group != oldGroup) {
            if (oldGroup >= 0) host.select(true, oldGroup, false);
            host.select(true, group, true);
            for (int i = 0; i < oldCount; ++i) host.remove(i);
            const auto list = entries(group);
            for (int i = 0; i < menu.sceneCount(); ++i)
                host.add(i, iconType, host.word(list + 16 * i), 32 * (i % 8), 64 + 32 * (i / 8));
            host.clear(false, 0, 128, 256, 16);
            labels(groups + 16 * group, 128);
            host.clear(true, 0, 96, 256, 32);
        } else if (scene != oldScene) {
            if (oldScene >= 0) host.select(false, oldScene, false);
            host.select(false, scene, true);
            host.clear(false, 0, 152, 256, 32);
            labels(entries(group) + 16 * scene, 152);
        }
        host.build(0, 0, buildFormat, buildDate);
        return false;
    }
};

// Overlay 10, LauncherIcon. The scale has twelve fractional bits.
struct LauncherIcon {
    int retiring = 0, delay = 0, scaleX = 0, scaleY = 0;

    // 02096CF8 supplies a template to the resident sprite constructor.
    struct Setup {
        uint16_t flags, x, y, priority, cell;
    };
    Setup reset(uint16_t flags, int bank, int cell, int x, int y) {
        *this = {};
        return {uint16_t((flags & ~60) | ((bank & 15) << 2)), uint16_t(x + 16),
                uint16_t(y + 16), 2, uint16_t(cell)};
    }
    void remove() { retiring = 1; } // 02096F08

    // 02096C64. The last zero-scale update still runs the sprite script.
    bool step() {
        if (retiring == 0) {
            if (delay < 8) ++delay;
            else if (scaleX < 4096) scaleX += 512, scaleY += 512;
        } else if (retiring == 1) {
            if (scaleX <= 0) return false;
            scaleX -= 512;
            scaleY -= 512;
        }
        return true;
    }

    // 02096D80. A zero scale suppresses the part pointer but keeps the count.
    struct Draw {
        uint16_t flags;
        int count = 0;
        uint32_t parts = 0;
    };
    template<class Matrix, class Half>
    Draw draw(uint16_t flags, int screen, bool loaded, uint32_t cells, int index,
              Matrix matrix, Half half) const {
        Draw result{uint16_t(flags & ~0x3E3)};
        if (scaleX != 4096 || scaleY != 4096) {
            const int slot = matrix(screen, scaleX, scaleY);
            result.flags |= 1 | ((slot & 31) << 5);
        }
        if (loaded && cells && index >= 0) {
            result.count = half(cells + 8 * index + 2);
            if (scaleX && scaleY) result.parts = cells + 2 * half(cells + 8 * index);
        }
        return result;
    }
};

// Launcher sequence dispatcher (02095B94). Setup and release can both run
// with an empty work pointer. A pending transfer keeps the work alive.
struct LauncherSequence {
    enum class Phase { setup, frame, release };
    static constexpr int workSize = 0x1615C;
    bool allocated = false, leaving = false;
    std::array<uint16_t, 4> keys{};
    uint32_t target = 0;

    template<class Host>
    void dispatch(Phase phase, Host& host) {
        if (phase == Phase::setup) { // 02095BD4
            if (!allocated) {
                host.allocate(workSize);
                allocated = true;
            }
            leaving = false;
            keys = {};
            target = 0;
            host.clearWork();
            host.resources();
            LauncherDisplay::setup(host);
            host.ready();
        } else if (phase == Phase::frame) { // 02095C5C
            keys = host.keys();
            host.input();
            for (int screen : {0, 1}) host.reset(screen);
            for (int screen : {0, 1}) host.begin(screen);
            host.run();
            if (host.finished()) leaving = true;
            if (leaving) host.change(target);
            else {
                host.sprites();
                for (int screen : {0, 1}) host.end(screen);
                for (int screen : {0, 1}) host.submit(screen);
            }
        } else if (allocated) { // 02095D3C
            while (host.pending()) {
                if (!host.canDrain()) return;
                host.drain();
            }
            host.shutdown();
            allocated = false;
        }
    }

    // 02096B38 and 02096B6C.
    template<class Host>
    static void fade(bool out, Host& host) {
        host.brightness(0, out ? -32 : 0, 2048);
        if (!host.fading()) host.next();
    }
};

} // namespace spectrobes
