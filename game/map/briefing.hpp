#pragma once

#include "transition.hpp"
#include <algorithm>

namespace spectrobes::map {

// Scene 27. The six sprites use 16.16 coordinates. Background scroll
// offsets are independent of the sprite positions.
struct Briefing {
    enum class Task { fadeIn, input, fadeOut, done };
    enum class Page { first, slide, scroll, print, last };
    Task task = Task::fadeIn;
    Page page = Page::first;
    int top = 16, bottom = 16;
    unsigned elapsed = 0;
    int scrollX = 0, scrollY = -1048576;
    std::array<int, 6> x{8388608, 8388608, 8388608, 8388608, 8388608, 7077888};
    std::array<uint16_t, 6> remaining{15, 15, 15, 15, 15, 15};

    // 020BF100 advances the animation before dispatching the top task.
    // A press can dismiss the final page on its first visible frame.
    template <class Host>
    Target tick(Save& save, Host& host) {
        if (task == Task::done) return Target::none;
        animate(host);
        switch (task) {
        case Task::fadeIn: {
            const int previous = top;
            top = step(top, false);
            bottom = step(bottom, false);
            if (!previous) task = Task::input;
            break;
        }
        case Task::input: {
            const bool button = host.pressed() & 1;
            const bool touch = host.touch();
            if (button || touch) {
                if (page == Page::first) {
                    page = Page::slide;
                    host.sound(2);
                } else if (page == Page::last) {
                    task = Task::fadeOut;
                    host.sound(2);
                }
            }
            host.draw();
            break;
        }
        case Task::fadeOut: {
            const int previous = top;
            top = step(top, true);
            bottom = step(bottom, true);
            if (previous >= 16 || previous <= -16) {
                task = Task::done;
                save.location.enter(15);
                return Target::battle;
            }
            break;
        }
        case Task::done:
            break;
        }
        return Target::none;
    }

private:
    // 020BF2C4 / 020BF3C0. Only the old top brightness gates the pop.
    static int step(int level, bool out) {
        int delta = out ? (level < 0 ? -1 : 1) : (level < 0) - (level > 0);
        return std::clamp(level + delta, -16, 16);
    }

    // 020BE3E8, 020BF4B4. Stagger the later sprites by two frames.
    template <class Host>
    void animate(Host& host) {
        auto approach = [](int& value, int target, unsigned ticks) {
            value += (target - value) / std::max(1, int(ticks / 2));
        };
        if (page == Page::slide) {
            for (unsigned i = 0; i < x.size(); ++i) {
                if (i && elapsed <= i * 2) continue;
                if (remaining[i]) {
                    approach(x[i], i == 5 ? -9699328 : -8388608, remaining[i]);
                    if (i == 5) approach(scrollX, 1048576, remaining[i]);
                    --remaining[i];
                } else if (i == 5) {
                    page = Page::scroll;
                    remaining[0] = 10;
                }
            }
            ++elapsed;
        } else if (page == Page::scroll) {
            if (remaining[0]) {
                approach(scrollY, 0, remaining[0]);
                --remaining[0];
            } else
                page = Page::print;
        } else if (page == Page::print) {
            host.text(1296, 208, 48);
            page = Page::last;
        }
    }
};

} // namespace spectrobes::map
