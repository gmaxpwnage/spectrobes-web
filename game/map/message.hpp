#pragma once

#include "tasks.hpp"

namespace spectrobes::map {

// 020C109C..020C0E10. Four 8x6 timing patterns at 020D1BF4 control
// a wipe made of 4x4-tile blocks. Two high bits reflect the pattern.
struct Wipe {
    struct Block {
        uint8_t state = 0, remaining = 10, delay = 0;
        bool tick() {
            if (!state) return false;
            if (state == 2) return true;
            if (delay) --delay;
            else if (!--remaining) state = 2;
            return false;
        }
    };
    std::array<Block, 48> blocks{};
    using Tiles = std::array<uint16_t, 32 * 24>;

    bool tick(const uint8_t* patterns, uint8_t variant, uint8_t frame) {
        const auto* times = patterns + (variant & 3) * 48;
        bool done = true;
        for (int y = 0; y < 6; ++y) {
            for (int x = 0; x < 8; ++x) {
                auto& block = blocks[y*8 + x];
                const int row = variant & 64 ? y : 5 - y;
                const int column = variant & 128 ? x : 7 - x;
                if (!block.state && times[row*8 + column] == frame) block.state = 1;
                if (!block.tick()) done = false;
            }
        }
        return done;
    }

    void draw(const uint16_t* frames, bool opening, Tiles& out) const {
        for (int i = 0; i < 48; ++i) {
            const int left = (i % 8) * 4, top = (i / 8) * 4;
            const int frame = opening ? 10 - blocks[i].remaining : blocks[i].remaining;
            for (int row = 0; row < 4; ++row)
                std::copy_n(frames + 16*frame + 4*row, 4, out.begin() + 32*(top + row) + left);
        }
    }
};

// FieldMsg, 020BF670. Scene 12 uses the shorter table at 020D5878.
// Other scenes use 020D5A64 and wrap the script with a screen change.
struct Message {
    enum class Step {
        begin, startShade, openShade, resetLight, darken, switchScreens, setup,
        clearFirst, clearSecond, script, graphics, portraits, windows, layers,
        startReveal, reveal, execute, startCover, cover, dropLayers, release,
        restore, restoreShade, closeShade, onReturn, startFade, fade, finish,
        shortRelease, shortRestore
    };
    uint16_t event = 0xffff;
    unsigned step = 0, delay = 0, frame = 0;
    int light = 0;
    uint16_t shade = 0, targetAlpha = 0, alpha = 0;
    bool wantsShade = false;  // +0xE42, from the look ahead at the event
    bool keepShade = false, topScreen = false;
    unsigned variant = 0;
    Wipe wipe;
    bool returned = false;

    // 0209A70C. The overlay polygon uses the previous alpha for this
    // draw, then moves one level toward the requested opacity.
    void advanceShade() {
        if (shade == 1) alpha += (alpha < targetAlpha) - (alpha > targetAlpha);
    }

    Step handler(bool shortRoute) const {
        using S = Step;
        constexpr S field[] = {
            S::begin, S::startShade, S::openShade, S::resetLight, S::darken, S::switchScreens,
            S::clearFirst, S::clearSecond, S::script, S::graphics, S::portraits, S::windows,
            S::layers, S::startReveal, S::reveal, S::execute, S::startCover, S::cover,
            S::dropLayers, S::release, S::restore, S::restoreShade, S::closeShade, S::onReturn,
            S::startFade, S::fade, S::finish
        };
        constexpr S other[] = {
            S::begin, S::setup, S::clearFirst, S::clearSecond, S::script, S::graphics,
            S::portraits, S::windows, S::layers, S::execute, S::shortRelease, S::shortRestore,
            S::onReturn, S::finish
        };
        if (shortRoute) return step < std::size(other) ? other[step] : S::finish;
        return step < std::size(field) ? field[step] : S::finish;
    }

    void brightness(Tasks& tasks) const {
        const int level = std::clamp(light, -16, 16);
        tasks.top = topScreen ? level : 0;
        tasks.bottom = topScreen ? 0 : level;
    }

    // 020BF6F4. A delayed task still writes the brightness shadows.
    template<class Host>
    bool tick(Save& save, Tasks& tasks, uint32_t& layers, Host& host) {
        if (delay) {
            brightness(tasks);
            --delay;
            return true;
        }
        using S = Step;
        const auto action = handler(save.location.scene == 12);
        switch (action) {
            case S::begin:
                if (topScreen) return true;
                ++step;
                if (event == 0xffff) return true;
                if (event != 0xfffe && host.inspect(event)) return true;
                returned = true;
                host.onReturn();
                host.finish();
                return false;
            case S::startShade:
                brightness(tasks);
                frame = 0;
                if (wantsShade) shade = 1, targetAlpha = 0;
                else alpha = 0;
                break;
            case S::openShade:
                brightness(tasks);
                ++frame;
                if (wantsShade) {
                    targetAlpha = frame;
                    if (frame != 17) return true;
                }
                break;
            case S::resetLight:
                light = 0;
                brightness(tasks);
                break;
            case S::darken:
                light = std::max(light - 2, -16);
                brightness(tasks);
                if (light > -16) return true;
                break;
            case S::switchScreens:
                brightness(tasks);
                if (topScreen) return true;
                host.setup();
                save.location.enter(5);
                host.switchScreens();
                brightness(tasks);
                break;
            case S::setup: host.setup(); break;
            case S::clearFirst: host.clearFirst(); break;
            case S::clearSecond: host.clearSecond(); break;
            case S::script: host.loadScript(event); break;
            case S::graphics: host.graphics(); break;
            case S::portraits: host.portraits(); break;
            case S::windows: host.windows(); break;
            case S::layers: layers = 31; break;
            case S::startReveal:
                wipe = {};
                frame = light = 0;
                variant = host.random(256);
                brightness(tasks);
                host.draw(wipe, true);
                break;
            case S::reveal:
                light = 0;
                brightness(tasks);
                if (wipe.tick(host.patterns(), variant, frame++)) ++step;
                host.draw(wipe, true);
                return true;
            case S::execute:
                // The nested script owns the outer step while it runs.
                return host.execute(*this);
            case S::startCover:
                wipe = {};
                frame = 0;
                host.draw(wipe, false);
                break;
            case S::cover:
                if (wipe.tick(host.patterns(), variant, frame++)) {
                    light = -16;
                    brightness(tasks);
                    ++step;
                }
                host.draw(wipe, false);
                return true;
            case S::dropLayers: layers = 1; break;
            case S::release: case S::shortRelease: host.release(action == S::release); break;
            case S::restore: case S::shortRestore: host.restore(action == S::restore); break;
            case S::restoreShade:
                frame = alpha;
                if (!keepShade) { shade = 1; targetAlpha = frame; }
                break;
            case S::closeShade:
                if (!frame) shade = targetAlpha = 0;
                else {
                    --frame;
                    if (!keepShade) {
                        shade = 1;
                        targetAlpha = frame;
                        return true;
                    }
                }
                break;
            case S::onReturn:
                returned = true;
                host.onReturn(); break;
            case S::startFade:
                light = -16;
                frame = 0;
                variant = host.random(256);
                brightness(tasks);
                break;
            case S::fade:
                ++light;
                brightness(tasks);
                ++frame;
                if (light) return true;
                break;
            case S::finish:
                host.finish();
                return false;
        }
        ++step;
        return true;
    }
};

} // namespace spectrobes::map
