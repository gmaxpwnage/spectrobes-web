// The briefing before the first battle of the story (scene 27, overlay 1, 020BEB7C and 020BF100): what it loads and its frame.
// Its rules are in game/map/briefing.hpp.
#pragma once

#include "briefing.hpp"
#include "field_save.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class BriefingScreen : public Screen {
public:
    BriefingScreen(Console& c, Storage& s) : console((c.begin(1, {0, 1, -1}), c)), storage(s), spriteHost(c.spriteHost()), sprites(128), save(field_save::read(s)) {
        // 020BED50
        upper.control = 0x00B11350, upper.layers = {0x0004, 0x0105, 0x0204, 0x0304};
        lower.control = 0x00B11F50, lower.layers = {0x4006, 0x0207, 0x8304, 0x8505};
        upper.blend = lower.blend = 0x0040;
        c.placeLayers(upper, lower);
        show();

        // 020BE898
        load(0x567, 12), load(0x567, 13), load(0x56A, 1), load(0x56A, 3);
        constexpr uint32_t moving[]{0x020D4F0C, 0x020D4F00, 0x020D4EAC, 0x020D4EC4, 0x020D4EB8, 0x020D4EDC};
        for (unsigned i = 0; i < parts.size(); ++i) parts[i] = add(0x07000400, i == 5 ? 108 : 128, i == 5 ? 79 : 96, moving[i]);
        for (const uint32_t still : {0x020D4EF4u, 0x020D4EA0u, 0x020D4EE8u, 0x020D4ED0u, 0x020D4F18u}) add(0x07000000, 128, 96, still);

        // 020BE220
        constexpr unsigned files[][2]{{0x569, 0}, {0x569, 2}, {0x568, 4}, {0x568, 8}, {0x56B, 15}, {0x56B, 19}, {0x56D, 14}, {0x56C, 18}, {0x56F, 21}, {0x56E, 20}};
        for (const auto& [file, slot] : files) load(file, slot);
        c.textPalette(0, 2, 2);
        c.text.names = {}, c.text.ink = c.text.previous = 2;  // 02021694
        c.text.spacing[0] = 2;
        std::memset(c.memory.at(lines, linesSize), 0, linesSize);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        input = in;
        const auto next = rules.tick(save, *this);
        for (unsigned i = 0; i < parts.size(); ++i) parts[i]->x = rules.x[i];
        show();
        console.blank();
        if (next == map::Target::none) return true;
        field_save::write(storage, save);
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? lower : upper; }

    // What the rules ask for
    unsigned pressed() const { return input.newKeys; }
    bool touch() const { return input.pressed; }
    void draw() {
        for (unsigned i = 0; i < parts.size(); ++i) parts[i]->x = rules.x[i];
        console.runSprites(sprites, spriteHost);
    }
    void sound(unsigned number) { console.sound(1, number); }
    void text(unsigned number, int width, int height) {
        screens::ScreenHost::Text t;
        t.columns = 26, t.rows = 6, t.y = 3;
        (void)width, (void)height;  // the box of the text, 208 by 48, is the canvas itself
        const uint32_t canvas = console.memory.allocate(linesSize);
        std::memset(console.memory.at(canvas, linesSize), 0, linesSize);
        console.write(canvas, console.message(number), t);
        console.memory.copy(canvas, lines, linesSize);
    }

private:
    static constexpr uint32_t lines = 0x06204000 + 0x5800, linesSize = 26 * 6 * 32;

    Console& console;
    Storage& storage;
    sprites::Host spriteHost;
    std::vector<sprites::Sprite> sprites;
    std::array<sprites::Sprite*, 6> parts{};
    ScreenRegisters upper, lower;
    map::Save save;
    map::Briefing rules;
    Input input;

    void load(unsigned file, unsigned to) {
        const auto data = Console::unpack(Console::need(console.localized, file));
        console.memory.write(console.slot(to), data.data(), uint32_t(data.size()));
    }
    sprites::Sprite* add(uint32_t screen, int x, int y, uint32_t record) {
        auto* s = spectrobes::sprites::addSprite(sprites, screen, x, int16_t(y), record, 0, spriteHost);
        if (!s) throw std::runtime_error("The briefing has too many sprites.");
        return s;
    }
    void show() {
        const auto level = [](int value) { return uint16_t(value > 0 ? 0x4000 | value : value < 0 ? 0x8000 | -value : 0); };
        upper.brightness = level(rules.top), lower.brightness = level(rules.bottom);
        const auto pixels = [](int value) { return uint16_t((value >> 12) & 511); };
        lower.offsets = {pixels(rules.scrollX), 0, 0, 0, 0, pixels(rules.scrollY), 0, pixels(rules.scrollY)};
    }
};

} // namespace app
