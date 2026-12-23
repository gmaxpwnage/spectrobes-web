// The sprite lists of the resident library (0201CE48) and their animation commands.
#pragma once

#include <cassert>

#include "../game/graphics/sprite_list.hpp"

namespace sprite_list_test {
using namespace spectrobes::sprites;

inline void testSpriteList() {
    // A frame of 2, a sound, a jump back to the start.
    const uint32_t script[] = {0x80000002, 77, 0x0201D2FC, 1, 5, 0x0201D384, 0x1000};
    std::vector<unsigned> sounds;
    Host host;
    host.read = [&](uint32_t address) { return script[(address - 0x1000) / 4]; };
    host.callback = [](uint32_t, Sprite&) {};
    host.command = [](uint32_t, Sprite&) { return false; };
    host.sound = [&](uint32_t, uint32_t sound) { sounds.push_back(sound); };
    std::vector<Sprite> list(2);
    list[0].active = 1, list[0].script = 0x1000, list[0].wait = 1;
    list[1].active = 1, list[1].flags = 1, list[1].wait = 1;  // paused
    runList(list, host);
    assert(list[0].cell == 77 && list[0].wait == 2 && list[0].script == 0x1008 && list[1].wait == 1);
    runList(list, host);
    assert(list[0].wait == 1 && sounds.empty());
    runList(list, host);  // the sound, the jump, and the frame again
    assert(sounds.size() == 1 && sounds[0] == 5 && list[0].script == 0x1008 && list[0].wait == 2);

    // A new sprite takes the first free place, paused until the list settles.
    const uint32_t templates[] = {0x0201D2F4, 0x0201D2F8, 0x1000};
    host.read = [&](uint32_t address) {
        return address >= 0x2000 ? templates[(address - 0x2000) / 4] : script[(address - 0x1000) / 4];
    };
    std::vector<Sprite> three(3);
    three[0].active = 1;
    Sprite* added = addSprite(three, 0x07000400, 5, -2, 0x2000, 99, host);
    assert(added == &three[1] && added->flags == 129 && added->y == -2 * 65536 && added->data == 99);
    added->flags |= 2;
    settle(three);
    assert(three[1].active == 0 && three[1].flags == 128 && three[0].active == 1);

    host.callback = [](uint32_t address, Sprite& s) {
        assert(address == 0x0201D2F4 && s.paletteFrom == 0x3000 && s.paletteTo == 0xE000 && !s.data);
    };
    Sprite* swapped = addSprite(three, 0, 0, 0, 0x2000, 0, host, 0x123, 0xFE);
    assert(swapped == &three[1]);
    hideAll(three);
    assert(swapped->active && swapped->flags == 3 && !three[2].flags);
    settle(three);
    assert(!three[0].active && !swapped->active);

    // A picture of two parts, one of them off the screen.
    const uint16_t picture[] = {2, 0x00FC, 0x0004, 0x1003, 0x0000, 0x01F0, 0x2000};
    std::vector<Sprite> drawn(1);
    drawn[0].active = 1, drawn[0].cell = 0x3000, drawn[0].x = 2 << 16, drawn[0].y = 100 << 16;
    drawn[0].paletteFrom = 0x1000, drawn[0].paletteTo = 0x5000;
    uint32_t upper = 0x0208A350, lower = 0x0208A358;
    std::vector<std::pair<uint32_t, uint16_t>> oam;
    drawList(drawn, 0, 0, upper, lower, [&](uint32_t a) { return picture[(a - 0x3000) / 2]; },
             [&](uint32_t a, uint16_t v) { oam.emplace_back(a, v); });
    assert(oam.size() == 3 && oam[0].second == 96 && oam[1].second == 6 && oam[2].second == 0x5003);
    assert(upper == 0x0208A358);  // the buffer is full after one part

    // A window takes its place in the layer's map from the layer table.
    std::vector<Window> windows(1);
    const uint32_t layerTable[] = {0x06001000, 64};
    Host windowHost = host;
    windowHost.read = [&](uint32_t address) {
        if (address >= 0x02089CF0 + 28 * 2) return layerTable[(address - (0x02089CF0 + 28 * 2)) / 4];
        return templates[(address - 0x2000) / 4];
    };
    int setups = 0;
    windowHost.windowCallback = [&](uint32_t, Window&) { ++setups; };
    Window* opened = addWindow(windows, 2, 0, 3, 0x2000, 7, windowHost);
    assert(opened && opened->target == 0x06001000 + 64 * 3 && opened->flags == 1 && setups == 1);
}
} // namespace sprite_list_test

#ifdef REFERENCE_TEST
// `frames` frames of a list of `count` sprites, each as active, update,
// script, cell, wait, flags, x, y, +64 and +0x48; `words` from `base` are the scripts.
// Events: 1 callback (sprite), 2 command (sprite, address), 3 sound (a, b),
// 4 fading (on), 5 brightness (lower, value), with -1 between frames. Commands answer from `answers` in turn.
extern "C" int spriteListRun(unsigned* sprites, int count, const uint32_t* words, unsigned base, int size,
                             int frames, unsigned callbackStub, const int* answers, int* events) {
    using namespace spectrobes::sprites;
    std::vector<Sprite> list(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        const unsigned* v = sprites + 10 * i;
        Sprite& s = list[std::size_t(i)];
        s.active = v[0], s.update = v[1], s.script = v[2], s.cell = v[3], s.wait = uint16_t(v[4]);
        s.flags = uint8_t(v[5]), s.x = int32_t(v[6]), s.y = int32_t(v[7]), s.words[0] = uint16_t(v[8]);
        s.bytes48[0] = uint8_t(v[9]);
    }
    int n = 0, asked = 0;
    const auto index = [&](const Sprite& s) { return int(&s - list.data()); };
    Host host;
    host.read = [&](uint32_t address) {
        const uint32_t at = (address - base) / 4;
        return at < uint32_t(size) ? words[at] : 0xDEADBEEFu;
    };
    host.callback = [&](uint32_t address, Sprite& s) {
        if (address == callbackStub) events[n++] = 1, events[n++] = index(s);
    };
    host.command = [&](uint32_t address, Sprite& s) {
        events[n++] = 2, events[n++] = index(s), events[n++] = int(address);
        return answers[asked++] != 0;
    };
    host.sound = [&](uint32_t a, uint32_t b) { events[n++] = 3, events[n++] = int(a), events[n++] = int(b); };
    host.fading = [&](bool on) { events[n++] = 4, events[n++] = on; };
    host.brightness = [&](bool lower, uint16_t value) { events[n++] = 5, events[n++] = lower, events[n++] = value; };
    for (int f = 0; f < frames; ++f) {
        runList(list, host);
        events[n++] = -1;
    }
    for (int i = 0; i < count; ++i) {
        const Sprite& s = list[std::size_t(i)];
        const unsigned out[10] = {s.active, s.update, s.script, s.cell, s.wait, s.flags, unsigned(s.x),
                                  unsigned(s.y), s.words[0], s.bytes48[0]};
        for (unsigned j = 0; j < 10; ++j) sprites[10 * i + int(j)] = out[j];
    }
    return n;
}
// Sprites as raw 76-byte records, for the add and the settle.
inline void readSprite(spectrobes::sprites::Sprite& s, const uint8_t* b) {
    const auto word = [b](unsigned at) { return uint32_t(b[at] | b[at + 1] << 8 | b[at + 2] << 16 | uint32_t(b[at + 3]) << 24); };
    const auto half = [b](unsigned at) { return uint16_t(b[at] | b[at + 1] << 8); };
    s.active = word(0), s.update = word(4), s.script = word(8), s.field0C = word(12), s.cell = word(16);
    s.x = int32_t(word(20)), s.y = int32_t(word(24)), s.field1C = word(28), s.field20 = word(32);
    s.wait = half(36), s.flags = b[38];
    for (unsigned i = 0; i < 5; ++i) s.bytes27[i] = b[39 + i];
    s.paletteFrom = half(44), s.paletteTo = half(46), s.buffer = word(48), s.data = word(52);
    s.field38 = word(56), s.field3C = word(60);
    for (unsigned i = 0; i < 4; ++i) s.words[i] = half(64 + 2 * i), s.bytes48[i] = b[72 + i];
}

inline void writeSprite(const spectrobes::sprites::Sprite& s, uint8_t* b) {
    const auto word = [b](unsigned at, uint32_t v) {
        for (unsigned i = 0; i < 4; ++i) b[at + i] = uint8_t(v >> 8 * i);
    };
    const auto half = [b](unsigned at, uint16_t v) { b[at] = uint8_t(v), b[at + 1] = uint8_t(v >> 8); };
    word(0, s.active), word(4, s.update), word(8, s.script), word(12, s.field0C), word(16, s.cell);
    word(20, uint32_t(s.x)), word(24, uint32_t(s.y)), word(28, s.field1C), word(32, s.field20);
    half(36, s.wait), b[38] = s.flags;
    for (unsigned i = 0; i < 5; ++i) b[39 + i] = s.bytes27[i];
    half(44, s.paletteFrom), half(46, s.paletteTo), word(48, s.buffer), word(52, s.data), word(56, s.field38);
    word(60, s.field3C);
    for (unsigned i = 0; i < 4; ++i) half(64 + 2 * i, s.words[i]), b[72 + i] = s.bytes48[i];
}

// 0201CC70 on `count` sprites with scroll; `memory` holds the pictures from
// `base`, `oam` the buffers from 02089F58 to 0208A758. The cursors are
// read and written in `cursors` (upper, lower).
extern "C" void spriteDrawRun(const uint8_t* records, int count, int scrollX, int scrollY, const uint8_t* memory,
                              unsigned base, int size, uint8_t* oam, unsigned* cursors) {
    using namespace spectrobes::sprites;
    std::vector<Sprite> list(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) readSprite(list[std::size_t(i)], records + 76 * i);
    drawList(list, int16_t(scrollX), int16_t(scrollY), cursors[0], cursors[1],
             [&](uint32_t a) {
                 const uint32_t at = a - base;
                 return at + 1 < uint32_t(size) ? uint16_t(memory[at] | memory[at + 1] << 8) : uint16_t(0xBEEF);
             },
             [&](uint32_t a, uint16_t v) {
                 const uint32_t at = a - 0x02089F58;
                 oam[at] = uint8_t(v), oam[at + 1] = uint8_t(v >> 8);
             });
}

inline void readWindow(spectrobes::sprites::Window& w, const uint8_t* b) {
    const auto word = [b](unsigned at) { return uint32_t(b[at] | b[at + 1] << 8 | b[at + 2] << 16 | uint32_t(b[at + 3]) << 24); };
    const auto half = [b](unsigned at) { return uint16_t(b[at] | b[at + 1] << 8); };
    w.active = word(0), w.update = word(4), w.script = word(8), w.field0C = word(12), w.cell = word(16);
    w.layer = word(20), w.source = word(24), w.target = word(28), w.row = half(32), w.size = half(34);
    w.wait = half(36), w.flags = b[38];
    for (unsigned i = 0; i < 5; ++i) w.bytes27[i] = b[39 + i];
    w.field2C = word(44), w.data = word(48), w.field34 = word(52), w.field38 = word(56);
    w.field3C = half(60), w.field3E = half(62);
    for (unsigned i = 0; i < 4; ++i) w.bytes40[i] = b[64 + i];
}

inline void writeWindow(const spectrobes::sprites::Window& w, uint8_t* b) {
    const auto word = [b](unsigned at, uint32_t v) {
        for (unsigned i = 0; i < 4; ++i) b[at + i] = uint8_t(v >> 8 * i);
    };
    const auto half = [b](unsigned at, uint16_t v) { b[at] = uint8_t(v), b[at + 1] = uint8_t(v >> 8); };
    word(0, w.active), word(4, w.update), word(8, w.script), word(12, w.field0C), word(16, w.cell);
    word(20, w.layer), word(24, w.source), word(28, w.target), half(32, w.row), half(34, w.size);
    half(36, w.wait), b[38] = w.flags;
    for (unsigned i = 0; i < 5; ++i) b[39 + i] = w.bytes27[i];
    word(44, w.field2C), word(48, w.data), word(52, w.field34), word(56, w.field38);
    half(60, w.field3C), half(62, w.field3E);
    for (unsigned i = 0; i < 4; ++i) b[64 + i] = w.bytes40[i];
}

// Windows: operation 0 runs `frames` frames over the scripts in `words`
// (events as for sprites, without sounds), 1 settles, 3 draws (events: the
// copies' channel, source, target and size), 2 adds a window
// (layer, source, row, template, data; `words` from `base` are its template,
// `layers` the 16 rows at 02089CF0) and returns its index or -1.
extern "C" int windowRun(uint8_t* records, int count, int operation, const uint32_t* words, unsigned base,
                         int size, int frames, unsigned callbackStub, const int* answers, int* events,
                         unsigned layer, unsigned source, int row, unsigned sprite, unsigned data,
                         const uint32_t* layers) {
    using namespace spectrobes::sprites;
    std::vector<Window> list(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) readWindow(list[std::size_t(i)], records + 68 * i);
    int n = 0, asked = 0, result = 0;
    const auto index = [&](const Window& w) { return int(&w - list.data()); };
    Host host;
    host.read = [&](uint32_t address) {
        if (address - 0x02089CF0u < 448) return layers[(address - 0x02089CF0u) / 4];
        const uint32_t at = (address - base) / 4;
        return at < uint32_t(size) ? words[at] : 0xDEADBEEFu;
    };
    host.windowCallback = [&](uint32_t address, Window& w) {
        if (address == callbackStub) events[n++] = 1, events[n++] = index(w);
    };
    host.windowCommand = [&](uint32_t address, Window& w) {
        events[n++] = 2, events[n++] = index(w), events[n++] = int(address);
        return answers[asked++] != 0;
    };
    if (operation == 0) {
        for (int f = 0; f < frames; ++f) {
            runWindows(list, host);
            events[n++] = -1;
        }
    } else if (operation == 1) {
        settleWindows(list);
    } else if (operation == 3) {
        drawWindows(list, [&](uint32_t channel, uint32_t from, uint32_t to, uint32_t bytes) {
            events[n++] = int(channel), events[n++] = int(from), events[n++] = int(to), events[n++] = int(bytes);
        });
    } else {
        Window* w = addWindow(list, layer, source, uint16_t(row), sprite, data, host);
        result = w ? index(*w) : -1;
    }
    for (int i = 0; i < count; ++i) writeWindow(list[std::size_t(i)], records + 68 * i);
    events[n] = -2;
    return result;
}

// Operation 0 adds a sprite (screen, x, y, template, data) and returns its
// index or -1. Operation 1 settles, 2 adds with packed palette indices,
// 3 adds without data and 4 marks all active slots for removal.
extern "C" int spriteAddRun(uint8_t* records, int count, int operation, unsigned screen, int x, int y,
                            unsigned sprite, unsigned data, const uint32_t* templateWords, int* setups) {
    using namespace spectrobes::sprites;
    std::vector<Sprite> list(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) readSprite(list[std::size_t(i)], records + 76 * i);
    Host host;
    host.read = [&](uint32_t address) { return templateWords[(address - sprite) / 4]; };
    *setups = 0;
    host.callback = [&](uint32_t, Sprite&) { ++*setups; };
    int result = 0;
    if (operation == 4) {
        hideAll(list);
    } else if (operation != 1) {
        Sprite* s = addSprite(list, screen, x, int16_t(y), sprite, operation == 0 ? data : 0, host,
                              operation == 2 ? uint16_t(data) : 0, operation == 2 ? uint16_t(data >> 16) : 0);
        result = s ? int(s - list.data()) : -1;
    } else {
        settle(list);
    }
    for (int i = 0; i < count; ++i) writeSprite(list[std::size_t(i)], records + 76 * i);
    return result;
}
#endif
