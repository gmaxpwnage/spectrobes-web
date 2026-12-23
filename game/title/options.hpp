#pragma once

#include "calibration.hpp"

namespace spectrobes::title {

// The sensitivity slider is drawn with 16 pairs of animated sprites.
// A pulse spreads to the next pair halfway through its eight ticks.
struct Slider {
    struct Pulse {
        uint16_t depth = 0;
        int8_t direction = 0, remaining = 0;
        int leftFrame = 0, rightFrame = 1;
    };
    std::array<Pulse, 16> pulses{};
    // Which sprites of each pair got a new animation in this tick: 1 when the picture on the screen has had its time, 2 at once
    std::array<std::array<uint8_t, 2>, 16> restarted{};
    bool animating = false, dragging = false;
    uint16_t limit = 0;
    int x = 68, y = 83;
    int leftY = 256, rightY = 95;
    int previousX = 255;
    unsigned gain = 0;

    static constexpr int minimum = 68, maximum = 188, spacing = 40;

    // 0209C444
    template<class Service>
    void impulse(int index, int direction, Service& service) {
        if (index < 0 || index >= int(pulses.size())) return;
        animating = true;
        limit = 5;
        auto& pulse = pulses[index];
        pulse = {1, int8_t(direction), 8, direction > 0 ? 2 : 0, direction > 0 ? 1 : 3};
        restart(index);
        service(Action::sound, 1, direction > 0 ? 5 : 6);
    }

    // 0209C270 walks left to right in place. A rightward neighbor
    // receives its first tick immediately. A leftward one waits a frame.
    void animate(bool down) {
        bool active = false;
        for (int i = 0; i < int(pulses.size()); ++i) {
            auto& pulse = pulses[i];
            if (pulse.remaining <= 0) continue;
            active = true;
            --pulse.remaining;
            if (!pulse.remaining) {
                restart(i);
                pulse.leftFrame = 0;
                pulse.rightFrame = 1;
                continue;
            }
            const int neighbor = i + pulse.direction;
            if (pulse.remaining != 4 || neighbor <= 0 || neighbor >= 16 || pulse.depth >= limit)
                continue;
            auto& next = pulses[neighbor];
            restart(neighbor);
            next.depth = uint16_t(std::min(5, pulse.depth + 1));
            next.direction = pulse.direction;
            next.remaining = 8;
            next.leftFrame = pulse.direction > 0 ? next.depth * 2 : 0;
            next.rightFrame = pulse.direction > 0 ? 1 : next.depth * 2 + 1;
        }
        if (!active) {
            if (!down) highlight();
            animating = false;
        }
    }

    void highlight() {
        auto& pair = pulses[gain*5];
        pair.leftFrame = pair.rightFrame = -1;
        restart(int(gain)*5, 2);
    }

    // 0209BB90 uses the knob position at frame entry for snapping.
    template<class Service>
    void tick(Input input, Service& service) {
        const int oldX = x;
        const int dx = input.pen.x - x, dy = input.pen.y - (y+12);
        if (input.touched && dx >= -14 && dx < 14 && dy >= -14 && dy < 14) {
            dragging = true;
            clearHighlight();
            leftY = rightY = 256;
        }
        if (dragging && input.down) {
            y = 85;
            if (input.pen.x >= minimum && input.pen.x <= maximum) x = input.pen.x;
            const int distance = input.pen.x - previousX;
            if (distance >= 8 || distance <= -8) {
                impulse((x - 54) / 8 - 1, distance > 0 ? 1 : -1, service);
                previousX = input.pen.x;
            }
        }
        if (input.released) {
            gain = unsigned((oldX - minimum + spacing/2) / spacing);
            service(Action::setGain, gain);
            x = minimum + spacing * int(gain);
            highlight();
        }
        if (!dragging && !animating) {
            const int direction = input.pressed & 16 ? 1 : input.pressed & 32 ? -1 : 0;
            const int next = oldX + direction * spacing;
            if (direction && next >= minimum && next <= maximum) {
                clearHighlight();
                impulse(int(gain)*5, direction, service);
                x += direction * spacing;
                gain = unsigned(int(gain) + direction);
                service(Action::setGain, gain);
            }
            leftY = x == minimum ? 256 : 95;
            rightY = x == maximum ? 256 : 95;
        }
        if (animating) animate(input.down);
        if (!input.down) dragging = false;
    }

private:
    void restart(int index, uint8_t how = 1) {
        for (auto& side : restarted[index]) side |= how;
    }
    void clearHighlight() {
        auto& pair = pulses[gain*5];
        pair.leftFrame = 0;
        pair.rightFrame = 1;
        restart(int(gain)*5, 2);
    }
};

struct Options {
    enum Phase : uint8_t { inactive, open, edit, close };
    Calibration calibration;
    Slider slider;
    unsigned savedGain = 0;
    uint16_t flashes = 0, ticks = 0;
    bool closing = false;
    int closeFrame = 0;

    // 0209B6F0 runs the settings handler first, then the microphone.
    template<class Service>
    void tick(Menu& menu, Input input, Service& service) {
        switch (menu.options) {
            case open:
                savedGain = slider.gain;
                slider.x = Slider::minimum + int(savedGain)*Slider::spacing;
                slider.y = 83;
                slider.leftY = slider.rightY = 95;
                slider.highlight();
                closing = false;
                ticks = flashes = 0;
                calibration.visible = false;
                service(Action::openCalibration);
                menu.options = edit;
                break;
            case edit:
                if (closing) flash(menu);
                else editGain(input, service);
                break;
            case close:
                service(Action::closeCalibration);
                menu.options = inactive;
                menu.prompt.stage = Menu::Stage::shrink;
                if (savedGain != slider.gain) {
                    service(Action::saveGain, 128);
                    menu.request = 4;
                } else service(Action::restoreMenu);
                break;
            case inactive: break;
        }
        calibration.tick(slider.gain, service);
    }

private:
    // 0209C850. Eleven four-frame flashes precede cleanup.
    void flash(Menu& menu) {
        ++ticks;
        if (flashes > 10) {
            closeFrame = 0;
            flashes = 0;
            menu.options = close;
            if (calibration.phase == Calibration::listen)
                calibration.phase = Calibration::stop;
        } else if (ticks >= 4) {
            closeFrame = flashes++ % 2;
            ticks = 0;
        }
    }

    template<class Service>
    void editGain(Input input, Service& service) {
        if (input.touched) {
            const auto pen = input.pen;
            if (pen.x >= 208 && pen.x < 256 && pen.y >= 0 && pen.y < 24) {
                service(Action::sound, 1, 2);
                closing = true;
            }
            if (pen.x >= 80 && pen.x < 176 && pen.y >= 152 && pen.y < 184)
                calibration.toggle(service);
        }
        if (!input.down && (input.pressed & 1)) {
            service(Action::sound, 1, 2);
            closing = true;
        }
        slider.tick(input, service);
    }
};

} // namespace spectrobes::title
