// The picture book in the app: the hosts that game/book/book_scene.hpp asks for.
#pragma once

#include "book_scene.hpp"
#include "../console/screen.hpp"

namespace app {

inline book::SceneHost bookHost(Console& c) {
    book::SceneHost h;
    h.placeLayers = [&c](const auto& top, const auto& bottom) { c.placeLayers(top, bottom); };
    auto& m = c.memory;
    auto& s = h.pictures.screen;
    s.buffer = [&m](unsigned bytes, uint32_t) { return m.allocate(bytes); };
    s.write = [&m](uint32_t to, const uint16_t* values, unsigned count) { while (count--) m.writeHalf(to, *values++), to += 2; };
    s.copy = [&m](uint32_t to, uint32_t from, unsigned bytes) { m.copy(from, to, bytes); };
    s.text = [&c](uint32_t buffer, uint32_t from, const auto& t) { c.write(buffer, Console::line([&](unsigned i) { return c.memory.half(from + 2 * i); }), t); };
    s.message = [&c](uint32_t buffer, unsigned id, const auto& t) {
        const auto from = Console::need(c.localized, id);
        c.write(buffer, Console::line([&](unsigned i) { return from.contains(2 * i, 2) ? from.half(2 * i) : uint16_t(0xFFFF); }), t);
    };
    s.queue = [&c](uint32_t from, uint32_t to, unsigned bytes) { c.queue.push_back({from, to, bytes}); };
    s.half = [&m](uint32_t at) { return m.half(at); };
    s.word = [&m](uint32_t at) { return m.word(at); };
    h.pictures.fill = [&m](uint32_t value, uint32_t to, unsigned bytes) { m.fillWords(value, to, bytes); };
    h.pictures.move = [&m](uint32_t from, uint32_t to, unsigned bytes) { m.copyWords(from, to, bytes); };
    h.pictures.tint = [&m](uint32_t cell, unsigned palette) {
        for (unsigned part = 1; part <= 4; ++part) m.writeHalf(cell + 6 * part, uint16_t(palette << 12 | (m.half(cell + 6 * part) & 0xFFF)));
    };
    h.pictures.name = [&c](uint16_t form, uint32_t to) { c.put(Console::need(c.localized, 0x5C7, 1024 * form, 1024), to); };
    h.pictures.icon = [&c](book::BookHost::Icons kind, uint16_t id, uint32_t to) {
        if (kind == book::BookHost::form) c.put(Console::need(c.common, 0x79E, 512 * speciesTableRow(id), 512), to);
        else c.put(Console::need(c.common, 0x79A, 512 * c.memory.half(0x0206F11C + 2 * id), 512), to);
    };
    h.pictures.title = [&c](unsigned from, uint32_t layer, unsigned tile) {
        c.put(Console::need(c.localized, 0x5CF, 128 * from, 128), c.memory.word(Console::layers + 28 * layer) + 32 * tile);
    };
    h.sprites = c.spriteHost();
    h.half = s.half;
    h.writeHalf = [&m](uint32_t at, uint16_t value) { m.writeHalf(at, value); };
    h.loadSlot = [&c](unsigned file, unsigned slot) { c.put(Console::need(c.localized, file), c.memory.word(Console::layers + 28 * slot)); };
    h.loadAt = [&c](unsigned file, uint32_t to) { c.put(Console::need(c.localized, file), to); };
    h.iconPalettes = [&c](unsigned file, unsigned from, unsigned count, unsigned palette) { c.put(Console::need(c.common, file, 32 * from, 32 * count), 0x05000200 + 32 * palette); };
    h.allocate = [&m](unsigned bytes) { return m.allocate(bytes); };
    h.speciesTable = [&c] {
        const auto file = Console::need(c.localized, 0x7D2);
        const uint32_t to = c.memory.allocate(uint32_t(file.size));
        return c.put(file, to), to;
    };
    return h;
}

class BookScreen : public Screen {
public:
    BookScreen(Console& c, const Collection& collection, const std::array<bool, book::specials>& forms, const PictureBook::Choice& last)
        : console(c), scene(collection, forms, last, (c.begin(3), bookHost(c))) { c.sound(0, 2), c.blank(); }

    bool frame(const Input& in) override {
        scene.frame({in.pressed, in.released, in.x, in.y, (in.newKeys & Input::b) != 0}, [this](auto sound) { console.sound(1, unsigned(sound)); });
        console.blank();
        return scene.phase() != book::BookScene::Phase::over;
    }
    const ScreenRegisters& registers(bool lower) const override { return lower ? scene.lowerScreen : scene.upperScreen; }
    const PictureBook& rules() const { return scene.rules(); }

private:
    Console& console;
    book::BookScene scene;
};

} // namespace app
