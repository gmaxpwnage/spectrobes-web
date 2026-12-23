// What the pictures of a scene (game/screen_host.hpp) need, from the console.
#pragma once

#include "../game/battle/lineup.hpp"
#include "../game/screen_host.hpp"
#include "console.hpp"

namespace app {

// `name` holds the text that a message puts in. It has to live as long as the scene.
inline screens::ScreenHost pictureHost(Console& console, std::vector<uint16_t>& name) {
    using Text = screens::ScreenHost::Text;
    auto& m = console.memory;
    screens::ScreenHost h;
    h.buffer = [&m](unsigned bytes, uint32_t) { return m.allocate(bytes); };
    h.write = [&m](uint32_t to, const uint16_t* values, unsigned count) { for (unsigned i = 0; i < count; ++i) m.writeHalf(to + 2 * i, values[i]); };
    h.copy = [&m](uint32_t to, uint32_t from, unsigned bytes) { m.copy(from, to, bytes); };
    h.font = [&console](unsigned ink) { console.text.ink = uint8_t(ink); };
    h.ink = [&console](unsigned which, unsigned by) { console.text.spacing[which] = int16_t(by); };
    h.text = [&console](uint32_t to, uint32_t from, const Text& t) {
        console.write(to, Console::line([&](unsigned i) { return console.memory.half(from + 2 * i); }), t);
    };
    h.message = [&console](uint32_t to, unsigned number, const Text& t) { console.write(to, console.message(number), t); };
    h.insertItem = [&console, &name](uint16_t item, unsigned field) {
        const Bytes main{console.memory.at(0x02000000, 0x80000), 0x80000};
        name = Console::textOf(battle::BattleCatalog::usa(main, console.localized.payload).item(item), field), console.text.names[0] = name.data();
    };
    h.insertNumber = [&console, &name](const uint16_t* digits, unsigned count) { name.assign(digits, digits + count), console.text.names[0] = name.data(); };
    h.wait = [] {};
    h.upload = [&m](uint32_t from, uint32_t to, unsigned bytes) { m.copy(from, to, bytes); };
    h.queue = [&console](uint32_t from, uint32_t to, unsigned bytes) { console.queue.push_back({from, to, bytes}); };
    h.sound = [&console](unsigned handle, unsigned number) { console.sound(handle, number); };
    h.half = [&m](uint32_t at) { return m.half(at); };
    h.word = [&m](uint32_t at) { return m.word(at); };
    return h;
}

} // namespace app
