#pragma once

#include "awakening.hpp"
#include <algorithm>

namespace spectrobes::excavation {

// The save holds 99 records. Empty slots still occupy space on the scroll bar.
struct FossilCarousel {
    static constexpr int capacity = 99;
    using Inventory = std::array<Awakening::Record, capacity>;
    struct Input {
        uint16_t x = 0, y = 0;
        bool tap = false, held = false, left = false, right = false, cancel = false;
    };
    enum class Event {
        cancel, confirm, showHint, hintSound, interpolate, loadRecord,
        refreshSlots, refreshBar, refreshPreview, refreshLabels, refreshDetails, moved
    };
    enum class Request { none, confirm, cancel };

    int16_t current = 0, target = 0, direction = 0, speed = 1;
    int16_t progress = 0, ticks = 0, queued = 0, hintTicks = 0;
    int16_t startX = 0, startY = 0, hit = -1, holdTicks = 0;
    uint16_t scroll = 0;
    int previewX = 384, labelX = 384;
    bool hintHidden = false;

    static int wrap(int index) { return (index + capacity) % capacity; }

    // 020A9988. Check the seven sprites first because the background
    // region underneath them also accepts touches.
    int hitTest(int x, int y, const Inventory& records) const {
        constexpr int left[] = {-16, 24, 64, 112, 160, 200, 240};
        for (int i = 0; i < 7; ++i) {
            const int top = i % 2 ? 104 : 68;
            if (x >= left[i] && x < left[i] + 32 && y >= top && y < top + 32)
                return records[wrap(current + i - 3)].id ? i : 7;
        }
        if (x < 256 && y >= 56 && y < 144) return 7;
        if (x >= 30 && x < 228 && y >= 164 && y < 176) return 8;
        if (x >= 222 && x < 254 && y >= 2 && y < 34) return 9;
        if (x >= 2 * current + 14 && x <= 2 * current + 46 && y >= 176 && y <= 192)
            return 10;
        return -1;
    }

    void jump(int x) {
        target = int16_t(std::clamp((x - 30) / 2, 0, capacity - 1));
        direction = 0;
        speed = 4;
    }

    // 020A9448 and 020A91B4. A horizontal key consumes the touch event.
    // B can cancel on the same tick as a direction change.
    template<class Run>
    bool readInput(Input in, const Inventory& records, Request& request, Run& run) {
        if (direction != 0) return true;
        const bool move = in.left || in.right;
        if (move) {
            ticks = 0;
            speed = 1;
            direction = in.right ? -1 : 1;
            target = int16_t(wrap(target + direction));
        }
        if (in.cancel) {
            run(Event::cancel);
            request = Request::cancel;
            ticks = 0;
        }
        if (move) return true;
        if (in.tap) {
            startX = in.x;
            startY = in.y;
            hit = int16_t(hitTest(in.x, in.y, records));
            if (hit >= 0 && hit < 7 && hit != 3) {
                target = int16_t(wrap(target + hit - 3));
                direction = hit < 3 ? -1 : 1;
                speed = 1;
            } else if (hit == 3) {
                holdTicks = 0;
            } else if (hit == 8) {
                jump(in.x);
            } else if (hit == 9) {
                run(Event::cancel);
                request = Request::cancel;
                ticks = 0;
            }
        } else if (in.held && hit == 3) {
            ++holdTicks;
            if (in.x < 104 || in.x > 152) hit = -1;
            else if (startY - in.y >= 24 && records[current].id) {
                request = Request::confirm;
                run(Event::confirm);
            }
        } else if (in.held && hit == 10) {
            jump(in.x);
        }
        return in.tap;
    }

    // 020A8B84 stops showing the tutorial after three successful awakenings.
    template<class Run>
    Request input(Input in, const Inventory& records, int successes, Run& run) {
        Request request = Request::none;
        const bool busy = readInput(in, records, request, run);
        if (successes < 3) {
            if (busy) {
                if (hintTicks > 60) hintHidden = true;
                hintTicks = 0;
            } else if (hintTicks <= 60 && ++hintTicks == 60) {
                hintHidden = false;
                run(Event::showHint);
                run(Event::hintSound);
            }
        }
        return request;
    }

    template<class Run>
    void refresh(bool jumped, Run& run) {
        run(Event::loadRecord);
        run(Event::refreshSlots);
        run(Event::refreshBar);
        run(Event::refreshPreview);
        if (!jumped) run(Event::refreshLabels);
        run(Event::refreshDetails);
        if (jumped) run(Event::refreshLabels);
    }

    // 020A8C70. A normal move advances every fourth frame. A scroll-bar
    // jump updates the whole display immediately, with a different draw order.
    template<class Run>
    void advance(const Inventory& records, Run& run) {
        if (queued) {
            target = int16_t(wrap(current + direction));
            speed = queued > 2 ? 2 : 1;
        }
        if (current != target) {
            if (speed == 4) {
                scroll -= 40 * (target - current);
                current = target;
                run(Event::moved);
                refresh(true, run);
                if (queued) --queued;
            } else {
                if (++ticks < 4) return;
                ticks = 0;
                progress += speed;
                scroll -= 10 * direction * speed;
                if (progress < 4) {
                    run(Event::interpolate);
                } else {
                    current = int16_t(wrap(current + direction));
                    refresh(false, run);
                    progress = 0;
                    if (queued) --queued;
                    if (!queued && current == target) {
                        direction = 0;
                        run(Event::moved);
                    }
                }
            }
        }
        const bool visible = records[current].id && !direction;
        previewX = visible ? 128 : 384;
        labelX = visible ? 96 : 384;
    }
};

} // namespace spectrobes::excavation
