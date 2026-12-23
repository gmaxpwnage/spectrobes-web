// What the choice of a light and that of a custom part share (overlay 2): models that go around, the button for the way back
// and the question. The ring is in game/incubator/ring_menu.hpp, the buttons in panel_pictures.hpp.
#pragma once

#include "../game/incubator/panel_pictures.hpp"
#include "../game/incubator/ring_menu.hpp"
#include "../game/incubator/ring_pictures.hpp"
#include "incubator_screen.hpp"

namespace app {

class RingScreen : public IncubatorScreen {
protected:
    using Pictures = incubator::RingPictures;
    using Ring = incubator::RingMenu;
    using Step = incubator::Panel;
    struct Point { int x = 0, y = 0; };
    enum class Task { fadeIn, choose, fadeOut };
    static constexpr uint8_t turnFrames = 12;

    std::vector<sprites::Sprite> sprites = std::vector<sprites::Sprite>(16);
    sprites::Host host;
    incubator::PanelHost pictures;
    incubator::Panel state;
    Ring ring;
    Task task = Task::fadeIn;
    int waited = 0;

    RingScreen(Console& c, Storage& s, uint32_t texels, uint32_t colors, uint8_t entries) : IncubatorScreen(c, s, texels, colors), host(c.spriteHost()), ring(entries, turnFrames) {
        auto& m = c.memory;
        auto& h = pictures.screen;
        h.half = [&m](uint32_t at) { return m.half(at); };
        h.word = [&m](uint32_t at) { return m.word(at); };
        h.sound = [this](unsigned handle, unsigned number) { console.sound(handle, number); };
        host.callback = [this](uint32_t callback, sprites::Sprite& s) {
            if (callback == 0x0201D2F4 || callback == 0x0201D2F8) return;
            state.choice = s.data;
            if (!incubator::runPanelSprite(callback, s, state, pictures)) throw std::runtime_error("The incubator has a sprite with an unknown callback: " + std::to_string(callback));
        };
    }
    void begin(PartnerView::Scene kind, const std::array<int, 7>& files, uint32_t cameraSetup) {
        lower.control = 0x11F08, lower.brightness = 0x401F;
        console.placeLayers(lower, {});
        for (unsigned i = 0; i < files.size(); ++i) console.put(Console::need(console.localized, unsigned(files[i])), console.slot(unsigned(Pictures::slots[i])));
        world.camera = *sceneCamera(2, cameraSetup, world.angles);
        world.aim();
        panel.emplace(console, save, kind);
        panel->registers.brightness = 0x401F;
    }
    void add(const std::vector<Pictures::Placement>& list) {
        for (const auto& p : list)
            if (!sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, p.data, host)) throw std::runtime_error("The incubator has too many sprites.");
    }

    virtual void accept() { console.sound(1, 2), state.step = Step::ask; }
    virtual void step(const Input&) = 0;
    // Where a touch hits the ring, counted from the front
    virtual std::optional<uint8_t> touched(int x, int y) const = 0;

    // The task, then the sprites. False once the scene is over.
    bool run(const Input& in) {
        console.clearSprites();
        auto& now = pictures.input;
        now = {};
        if (in.touching) pens = {Point{in.x, in.y}, pens[0]};
        now.pen = uint16_t((in.touching ? 1 : 0) | (in.pressed ? 4 : 0) | (in.released ? 8 : 0));
        now.x = int16_t(pens[0].x), now.y = int16_t(pens[0].y), now.keys = in.newKeys;
        bool on = true;
        switch (task) {
            case Task::fadeIn:
                if (fade(-1)) task = Task::choose;
                break;
            case Task::choose: step(in); break;
            case Task::fadeOut: on = !fade(1);
        }
        console.runSprites(sprites, host);
        panel->frame();
        ring.advance();
        return on;
    }
    void turn(const Input& in) {
        Ring::Input now;
        now.pen = in.released ? Ring::Pen::up : in.pressed ? Ring::Pen::down : in.touching ? Ring::Pen::move : Ring::Pen::none;
        now.x = pens[0].x, now.y = pens[0].y, now.movedX = pens[0].x - pens[1].x;
        ring.sound = [this](int number) { console.sound(1, unsigned(number)); };
        now.left = in.keys & Input::left, now.right = in.keys & Input::right, now.accept = in.newKeys & Input::a;
        if (ring.decide(now, [this](int x, int y) { return touched(x, y); }) == Ring::Event::accepted) accept();
    }

private:
    std::array<Point, 2> pens{};
};

} // namespace app
