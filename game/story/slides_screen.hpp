// The slides about cleaning fossils (Seq_FossExp, overlay 0, 02098FA8 and 02099108). Their order and times are in
// game/story/fossil_slides.hpp.
#pragma once

#include "fossil_slides.hpp"
#include "../console/screen.hpp"

namespace app {

class SlidesScreen : public Screen {
public:
    explicit SlidesScreen(Console& c) : console((c.begin(0, {0, -1, -1}), c)), list(60), spriteHost(c.spriteHost()) {
        main.control = 0x811850, other.control = 0x811130;  // 02099DC4
        main.layers = other.layers = {0x2004, 0x2205, 0x2406, 0x2607};
        main.blend = 0x2000, main.brightness = other.brightness = 0x4010;
        c.placeLayers(main, other);
        c.blank();
    }
    bool frame(const Input& in) override {
        console.clearSprites();
        const int picture = rules.picture(), text = rules.text();
        const bool arrow = rules.arrow();
        rules.update(in.pressed || in.newKeys & Input::a, *this);
        if (++frames == 1) console.sound(0, 5);
        if (frames == 2) load();
        if (rules.picture() != picture) show(shown, Rules::looks[unsigned(rules.picture())], 0x07000400, Rules::pictureX, Rules::pictureY);
        if (rules.text() != text) write(unsigned(rules.text()));
        if (rules.layersShown()) main.control |= 0x1E00;
        if (rules.arrow() && !arrow) show(pointer, Rules::arrowLook, 0x07000000, Rules::arrowX, Rules::arrowY);
        if (!rules.arrow() && arrow) pointer->flags |= 2;
        main.brightness = other.brightness = uint16_t(0x4000 | rules.whiteness());
        sprites::settle(list), sprites::runList(list, spriteHost), console.drawSprites(list);
        console.blank();
        return !rules.finished();
    }
    const ScreenRegisters& registers(bool second) const override { return second ? other : main; }
    bool mainBelow() const override { return true; }

    void sound(int number) { console.sound(1, unsigned(number)); }
    void leave() {}

private:
    using Rules = FossilSlides;
    static constexpr uint32_t textBytes = 0x8000;

    Console& console;
    Rules rules;
    ScreenRegisters main, other;
    std::vector<sprites::Sprite> list;
    sprites::Host spriteHost;
    sprites::Sprite *shown = nullptr, *pointer = nullptr;
    uint32_t text = 0;
    unsigned frames = 0;

    void load() {  // 02099B60 and 02099BBC
        for (const auto& [file, slot] : {std::pair{105u, 3u}, {101u, 13u}, {103u, 1u}, {100u, 12u}, {31u, 8u}, {54u, 18u}, {48u, 2u}, {104u, 0u}, {102u, 4u}, {108u, 15u}, {107u, 16u}, {106u, 17u}})
            console.loadPacked(file, slot);
        const auto colors = Console::unpack(Console::need(console.common, 48));
        console.memory.write(0x05000540, colors.data(), uint32_t(colors.size()));
        text = console.memory.allocate(textBytes);
        console.text.spacing = {}, console.text.names = {}, console.text.ink = console.text.previous = 2;
        send();
    }
    void send() { console.queue.push_back({text, console.slot(5) + 0x3000, textBytes}); }
    void write(unsigned number) {  // 0209A030
        std::memset(console.memory.at(text, textBytes), 0, textBytes);
        const auto line = console.message(number);
        console.write(text, line, {0, 32, 32, Rules::textX(console.text.measure(line.data(), 0)), Rules::textY});
        send();
    }
    void show(sprites::Sprite*& s, uint32_t look, uint32_t screen, int x, int y) {
        if (s && s->active) sprites::configureSprite(*s, screen, x, int16_t(y), look, spriteHost);
        else s = sprites::addSprite(list, screen, x, int16_t(y), look, 0, spriteHost);
    }
};

} // namespace app
