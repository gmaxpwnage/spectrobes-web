// The light of a chamber (Seq_VR_light, overlay 2, 020A4888 and 020A3FA4).
#pragma once

#include "ring_screen.hpp"

namespace app {

class LightsScreen : public RingScreen {
public:
    LightsScreen(Console& c, Storage& s) : RingScreen(c, s, 0x20000, 0x8000, 4) {
        lower.layers = {0x2002, 0x3000, 0x1101, 0x1203};  // 020A5168
        begin(PartnerView::lights, Pictures::lightFiles, 0x020A4F14);
        auto& l = world.surroundings.lights;  // 020A4E98
        l[0].direction = {0, 0, -4096}, l[1].direction = {0, 4096, 4096}, l[2].direction = {4096, 0, 0}, l[3].direction = {-4096, 0, 0};
        for (unsigned i = 0; i < 4; ++i) {  // 020A4DBC
            auto files = Pictures::lightModel(int(i));
            files.clips = {none, none, none, none};
            load(lights[i], files);
        }
        add(Pictures::lightSprites());
        c.sound(1, 148);
        c.blank();
    }
    bool frame(const Input& in) override {
        const bool on = run(in);
        for (unsigned i = 0; i < 4; ++i) {  // 020A428C
            const auto shown = Pictures::light(ring.position(i, Ring::lights, world.angles), ring.held() == uint8_t(i));
            lights[i].place = shown.place, lights[i].size = shown.size;
        }
        drawModels(3);
        console.blank();
        if (!on) panel->leave();
        return on;
    }

private:
    static constexpr int pause = 32;
    std::array<Figure, 4> lights;

    std::optional<uint8_t> touched(int x, int y) const override { return Ring::lightAt(x, y); }
    void step(const Input& in) override {  // 020A4078
        switch (state.step) {
            case 0: state.step = Step::choose; break;
            case Step::choose: turn(in), state.picture = int16_t(state.kind = ring.front()); break;
            case Step::accepted:
                if (++waited < pause) break;
                panel->chamber.light = save.state[0x15C8 + panel->number] = ring.front();  // 020981B8
                task = Task::fadeOut;
                break;
            case Step::back:
                if (++waited >= pause) task = Task::fadeOut;
                break;
            default: break;
        }
    }
};

} // namespace app
