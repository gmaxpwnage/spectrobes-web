// The sprites of the title's page for the microphone (overlay 6, 0209B744 to 0209C94C): the slider with its sixteen pairs of
// marks, the button that starts to listen, and the bar that shows how loud it is. The rules are in game/title/options.hpp.
#pragma once

#include <array>
#include <functional>

#include "../graphics/sprite_list.hpp"
#include "options.hpp"
#include "../console/console.hpp"

namespace app {

class MicrophonePage {
public:
    using Sprite = sprites::Sprite;
    using Add = std::function<Sprite*(int x, int y, uint32_t look)>;

    // 0209B78C
    MicrophonePage(Console& c, title::Slider& slider, const Add& add) : console(c) {
        for (uint32_t i = 0; i < parts.size(); ++i) {
            const uint32_t place = 0x020D91D0 + 4 * i;
            parts[i] = add(int16_t(console.memory.half(place)), int16_t(console.memory.half(place + 2)), console.memory.word(0x020D9140 + 4 * i));
        }
        amount = add(50, 4, 0x020D89B8), showGain(slider.gain);
        heading = add(4, 4, 0x020D8AC0);
        exit = add(208, 0, 0x020D8994);
        for (uint32_t i = 0; i < 2; ++i) lamps[i] = add(36 + 184 * int(i), 48, console.memory.word(0x020CBCDC + 4 * i));
        for (int i = 0; i < 2; ++i) ends[i] = add(10 + 220 * i, 122, 0x020D8B44);
        for (auto*& s : covers) s = add(512, 114, 0x020D89E8);
        meter = add(0, 114, 0x020D8A54);
        button = add(80, 152, 0x020D8A90);
        place(slider);
    }

    // After the rules of each frame
    void update(title::Options& options, bool ends) {
        place(options.slider);
        if (options.closing && (options.ticks || options.flashes || ends)) {  // 0209C850
            if (options.flashes || ends) exit->cell = console.memory.word(0x020D885C + 4 * uint32_t(options.closeFrame));
            exit->wait = 2;
        }
        const auto& call = options.calibration;
        if (listening && call.phase == title::Calibration::listen) {  // 0209C94C
            for (size_t i = 0; i < covers.size(); ++i) {
                const auto [x, width] = call.masks[i];
                covers[i]->x = x * 65536;
                if (width) play(*covers[i], width == 32 ? 0x020CC298 : width == 16 ? 0x020CC1B8 : width == 8 ? 0x020CC2A8 : console.memory.word(0x020D8CFC + 4 * uint32_t(width)));
            }
        }
        listening = call.phase == title::Calibration::listen;
        if (!call.visible)
            for (auto* s : lamps) s->flags |= 1;
    }

    void showGain(unsigned gain) { play(*amount, console.memory.word(0x020D8B88 + 4 * gain)); }

    // 0209C160
    void toggle(bool on) {
        play(*button, on ? 0x020CC4A0 : 0x020CC488);
        for (auto* s : ends) s->script = on ? 0x020CCECC : 0x020CCEA4;
        if (!on)
            for (auto* s : covers) s->x = 512 << 16;
    }

    // 0209C504
    void close() {
        const auto remove = [](Sprite* s) { s->y = 256 << 16, s->flags |= 2; };
        for (auto* s : parts) remove(s);
        for (auto* s : lamps) remove(s);
        for (auto* s : {exit, heading, amount, meter, button}) remove(s);
        for (auto* s : ends) remove(s);
        for (auto* s : covers) remove(s), s->flags = 2;
    }

private:
    Console& console;
    std::array<Sprite*, 36> parts{};  // the track, the knob, the arrows to its right and left, the marks
    std::array<Sprite*, 2> lamps{}, ends{};
    std::array<Sprite*, 8> covers{};
    Sprite *amount = nullptr, *heading = nullptr, *exit = nullptr, *meter = nullptr, *button = nullptr;
    bool listening = false;

    static void play(Sprite& s, uint32_t script) { s.script = script, s.wait = 1; }

    void place(title::Slider& slider) {
        parts[1]->x = slider.x * 65536, parts[1]->y = slider.y * 65536;
        parts[2]->x = (slider.x + 10) * 65536, parts[2]->y = slider.rightY * 65536;
        parts[3]->x = (slider.x - 10) * 65536, parts[3]->y = slider.leftY * 65536;
        for (size_t i = 0; i < slider.pulses.size(); ++i)
            for (size_t side = 0; side < 2; ++side) {
                auto& how = slider.restarted[i][side];
                if (!how) continue;
                const int frame = side ? slider.pulses[i].rightFrame : slider.pulses[i].leftFrame;
                auto& s = *parts[4 + 2 * i + side];
                s.script = frame < 0 ? 0x020CDB10 : console.memory.word(0x020D8E68 + 4 * uint32_t(frame));
                if (how & 2) s.wait = 1;
                how = 0;
            }
    }
};

} // namespace app
