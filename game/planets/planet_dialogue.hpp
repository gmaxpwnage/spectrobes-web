// A conversation on the planet selection (overlay 1, from 020B2350). It is the field's (020BF6F4) on its shorter route:
// one screen, no wipe, and the 3D goes on behind it.
#pragma once

#include "../map/field_save.hpp"
#include "../map/map_dialogue.hpp"
#include "../console/storage.hpp"

namespace app {

class PlanetDialogue : public MapDialogue {
public:
    std::function<void()> palettes, restored;  // 020B23CC and 020B243C, which the planet screen gives along

    PlanetDialogue(Console& c, Storage& s, AngleTables& a) : MapDialogue(c), console(c), storage(s), table(a) {
        scene.scripts.emplace();
        scene.scripts->overlay = {c.memory.at(0x020957E0, 0x44000), 0x44000};
        scene.scripts->localized = c.localized;
        scene.font = map::DialogueFont::load(c.common);
        scene.pack = c.common;
    }

    bool running() const { return active; }
    // The main part of the display has the box and its text, from the step that loads the script on
    bool onShow() const { return shown; }
    // Where the text is. Its layers keep the planet screen's place until the maps are empty.
    std::optional<std::array<uint16_t, 2>> scroll() const { return placed ? std::optional(textScroll) : std::nullopt; }
    uint32_t nextSprite() const { return active && scene.commands ? screens.cursor[0] : Console::shadowSprites; }

    void begin(uint16_t event) {
        save = field_save::read(storage);
        scene.commands.reset(), scene.message = {}, scene.message.event = event;
        active = true;
    }
    // `main` and `other` are the brightness of both parts of the display.
    void tick(const Input& in, int32_t& main, int32_t& other) {
        if (!active) return;
        input = in;
        scene.tasks.top = main, scene.tasks.bottom = other;
        active = scene.updateMessage(save, *this);
        main = scene.tasks.top, other = scene.tasks.bottom;
        field_save::write(storage, save);
    }

    // What the recovered conversation asks for
    bool flag(unsigned id) const { return save.flag(id); }
    unsigned random(unsigned limit) { return console.random(limit); }
    bool confirm() const { return input.newKeys & Input::a; }
    bool toggle() const { return input.newKeys & (Input::left | Input::right); }
    bool touch(int& x, int& y) const { return x = input.x, y = input.y, input.pressed; }
    bool inspect(int event) {
        map::FieldCommands ahead;
        ahead.scripts = *scene.scripts;
        const auto seen = ahead.inspect(unsigned(event), save, *this);
        if (!seen) throw std::runtime_error("The script of an event is damaged.");
        return seen->visible;
    }
    void loadScript(int) { shown = true, placed = false; }  // 020C0AF0
    // 020C0940 without the pictures of the other screen
    void portraits() { load(39, 0x060191A0), load(51, 0x05000140), load(18, 0x06406000); }
    void windows() { textScroll = {}, placed = true, MapDialogue::windows(); }
    void switchScreens() {}
    void release(bool) {}
    void restore(bool) { console.textPalette(0, 1, 15); }  // 020BFC68
    void onReturn() { palettes(); }
    void finish() { shown = false, restored(); }

private:
    Console& console;
    Storage& storage;
    AngleTables& table;
    map::Scene scene;
    map::Save save;
    Input input;
    std::array<uint16_t, 2> textScroll{};
    bool active = false, shown = false, placed = false;

    bool renamed() const override { return save.flag(159); }
    void scrollText(int x, int y) override { textScroll = {uint16_t(x & 511), uint16_t(y & 511)}; }
    AngleTables& angles() override { return table; }
};

} // namespace app
