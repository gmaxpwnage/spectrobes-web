// The sprite lists of the resident sprite library: 0201CE48 runs every
// active sprite's frame callback, then its animation script. A script is a
// run of words: a word with the top bit set is a frame (a wait in its low
// half and the picture in the next word); any other word is the address of
// a command, which reads its own arguments and says whether the script
// goes on at once.
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace spectrobes::sprites {

// A sprite of 76 bytes.
struct Sprite {
    uint32_t active = 0;     // +0, the sprite's template while it is in use
    uint32_t update = 0;     // +4, the frame callback
    uint32_t script = 0;     // +8, the next word of the animation
    uint32_t field0C = 0;    // +0xC
    uint32_t cell = 0;       // +0x10, the picture
    int32_t x = 0, y = 0;    // +0x14, +0x18, in 1/65536 pixels
    uint32_t field1C = 0, field20 = 0;
    uint16_t wait = 0;       // +36, frames until the script goes on
    uint8_t flags = 0;       // +0x26: 1 paused, 2 hidden by the script, 128 on the lower screen
    std::array<uint8_t, 5> bytes27{};  // +0x27 to +0x2B
    uint16_t paletteFrom = 0, paletteTo = 0;  // +44, +46: parts in one palette (bits 12 to 15) take another
    uint32_t buffer = 0;     // +0x30
    uint32_t data = 0;       // +0x34, what the callbacks work on
    uint32_t field38 = 0, field3C = 0;
    std::array<uint16_t, 4> words{};   // +64 to +70
    std::array<uint8_t, 4> bytes48{};  // +0x48 to +0x4B
};

struct Host {
    std::function<uint32_t(uint32_t)> read;               // a word of the cartridge's scripts
    std::function<void(uint32_t, Sprite&)> callback;      // a frame callback, called with the list and the sprite
    std::function<bool(uint32_t, Sprite&)> command;       // a command outside the library
    std::function<void(uint32_t, uint32_t)> sound;        // 0202752C(first argument, 0, second)
    // The fade commands: bit 0 of the halfword at 02089BA0, and the
    // brightness at +0x6C of the screen's block (02089C10 upper, 02089C80 lower).
    std::function<void(bool)> fading;
    std::function<void(bool lower, uint16_t)> brightness;
    std::function<void(uint32_t, struct Window&)> windowCallback;
    std::function<bool(uint32_t, struct Window&)> windowCommand;
};

// 0201D204 after allocation.
inline void initializeSprites(std::vector<Sprite>& list, int16_t& scrollX, int16_t& scrollY, uint16_t& counter) {
    for (auto& s : list) {
        s = Sprite{};
        s.update = 0x0201D2F4;
    }
    scrollX = scrollY = 0;
    counter = 0;
}

// 0201D190: the first sprite not in use.
inline Sprite* freeSprite(std::vector<Sprite>& list) {
    for (Sprite& s : list)
        if (!s.active) return &s;
    return nullptr;
}

// 0201D0D4 also replaces an existing sprite without calling its setup.
inline void configureSprite(Sprite& s, uint32_t screen, int32_t x, int16_t y, uint32_t sprite, const Host& host) {
    s = Sprite{};
    s.active = sprite;
    s.update = host.read(sprite + 4);
    s.script = host.read(sprite + 8);
    s.x = int32_t(uint32_t(x) << 16);
    s.y = int32_t(uint32_t(int32_t(y)) << 16);
    s.wait = 1;
    s.flags = screen == 0x07000400 ? 129 : 1;
}

// 0201CFF4 (with data), 0201D068 (without) and 0201CF70 (palette swap).
inline Sprite* addSprite(std::vector<Sprite>& list, uint32_t screen, int32_t x, int16_t y, uint32_t sprite,
                         uint32_t data, const Host& host, uint16_t from = 0, uint16_t to = 0) {
    Sprite* s = freeSprite(list);
    if (!s) return nullptr;
    configureSprite(*s, screen, x, y, sprite, host);
    s->data = data;
    s->paletteFrom = uint16_t(from << 12);
    s->paletteTo = uint16_t(to << 12);
    host.callback(host.read(sprite), *s);
    return s;
}

// 0201D1C8 defers freeing the slots until the next settle.
inline void hideAll(std::vector<Sprite>& list) {
    for (Sprite& s : list)
        if (s.active) s.flags |= 2;
}

// 0201CF04: new sprites start running, and those their scripts hid are freed.
inline void settle(std::vector<Sprite>& list) {
    for (Sprite& s : list) {
        if (!s.active) continue;
        if (s.flags & 1) s.flags ^= 1;
        if (s.flags & 2) s.flags ^= 2, s.active = 0;
    }
}

// 0201D2F4 to 0201D3D0: the library's own commands. `script` already points
// past the command's word.
inline bool runCommand(uint32_t command, Sprite& s, const Host& host) {
    switch (command) {
    case 0x0201D2F4: case 0x0201D2F8: return true;  // nothing; the list's address is not zero
    case 0x0201D2FC:  // a sound
        host.sound(host.read(s.script), host.read(s.script + 4));
        s.script += 8;
        return true;
    case 0x0201D32C:  // a frame: wait, then picture
        s.wait = uint16_t(host.read(s.script));
        s.cell = host.read(s.script + 4);
        s.script += 8;
        return false;
    case 0x0201D364: s.update = host.read(s.script), s.script += 4; return true;  // a new frame callback
    case 0x0201D384: s.script = host.read(s.script); return true;                 // a jump
    case 0x0201D398: s.wait = uint16_t(host.read(s.script) & 255), s.script += 4; return false;  // a wait
    case 0x0201D3BC: s.script -= 4; return false;   // stop here
    case 0x0201D3D0: s.flags |= 2; return false;    // hide
    case 0x0201CB8C: {  // a fade's step: loops to the argument until bit 4 of the counter turns on
        const bool lower = s.flags & 128;
        ++s.words[0];
        if (!(s.words[0] & 16)) {
            s.script = host.read(s.script);
        } else {
            host.fading(false);
            s.script += 4;
        }
        host.brightness(lower, s.words[0]);
        return true;
    }
    case 0x0201CBF8: {  // a fade's start: the wait from x, the direction from y
        const bool lower = s.flags & 128;
        host.fading(true);
        s.bytes48[0] = uint8_t(s.x >> 16);
        s.x = 0;
        s.words[0] = (s.y >> 16) == 16 ? 0x4000 : 0x8000;
        host.brightness(lower, s.words[0]);
        return true;  // it returns the brightness, which is never zero
    }
    case 0x0201CC60: s.wait = s.bytes48[0]; return false;  // the fade's wait
    default: return host.command(command, s);
    }
}

// 0201CC70: the sprites of a list become OAM entries. Each running sprite
// with a picture writes the picture's parts (a count, then six bytes each:
// attribute 0 with its y, attribute 1 with its x, attribute 2) around its
// place less the list's scroll, skipping parts off the screen, until the
// screen's buffer is full. `upper` and `lower` are the write cursors at
// 02089B68 and 02089B60.
inline void drawList(const std::vector<Sprite>& list, int16_t scrollX, int16_t scrollY, uint32_t& upper,
                     uint32_t& lower, const std::function<uint16_t(uint32_t)>& half,
                     const std::function<void(uint32_t, uint16_t)>& write) {
    for (const Sprite& s : list) {
        if (!s.active || s.flags & 1 || !s.cell) continue;
        const bool below = s.flags & 128;
        uint32_t& at = below ? lower : upper;
        const uint32_t end = below ? 0x0208A758 : 0x0208A358;
        const unsigned parts = half(s.cell);
        for (unsigned i = 0; i < parts && at != end; ++i) {
            const uint32_t part = s.cell + 2 + 6 * i;
            const int16_t a0 = int16_t(half(part)), a1 = int16_t(half(part + 2));
            const int16_t y = int16_t((s.y >> 16) + int8_t(a0) - scrollY);
            const int16_t x = int16_t((s.x >> 16) + (int32_t(uint32_t(a1) << 23) >> 23) - scrollX);
            if (uint32_t(y + 64) >= 256 || uint32_t(x + 64) >= 384) continue;
            write(at, uint16_t((a0 & 0xFF00) | (y & 255)));
            write(at + 2, uint16_t((a1 & 0xFE00) | (x & 0x1FF)));
            uint16_t a2 = half(part + 4);
            if ((a2 & 0xF000) == s.paletteFrom) a2 = uint16_t((a2 & 0x0FFF) | s.paletteTo);
            write(at + 4, a2);
            if (s.bytes27[4] & 128) {
                // 0201CDC4 and 0201CDD8 clear and then set priority in separate stores.
                a2 &= 0xF3FF;
                write(at + 4, a2);
                write(at + 4, uint16_t(a2 | (s.bytes27[4] & 3) << 10));
            }
            at += 8;
        }
    }
}

// 0201CE48: one frame of the list.
inline void runList(std::vector<Sprite>& list, const Host& host) {
    for (Sprite& s : list) {
        if (!s.active || s.flags & 1) continue;
        host.callback(s.update, s);
        if (--s.wait) continue;
        for (;;) {
            const uint32_t word = host.read(s.script);
            uint32_t command = 0x0201D32C;
            if (!(word & 0x80000000u)) command = word, s.script += 4;
            if (!runCommand(command, s, host)) break;
        }
    }
}

// A window of 68 bytes: a strip of a background layer that a script fills
// with tiles. Window lists (0201C740) run as sprite lists do, with their
// own commands.
struct Window {
    uint32_t active = 0;     // +0, the template while in use
    uint32_t update = 0;     // +4
    uint32_t script = 0;     // +8
    uint32_t field0C = 0;    // +0xC
    uint32_t cell = 0;       // +0x10, the tiles shown
    uint32_t layer = 0;      // +0x14
    uint32_t source = 0;     // +0x18
    uint32_t target = 0;     // +0x1C, where in the layer's map
    uint16_t row = 0;        // +32
    uint16_t size = 0;       // +34, bytes to copy (0 copies nothing)
    uint16_t wait = 0;       // +36
    uint8_t flags = 0;       // +0x26
    std::array<uint8_t, 5> bytes27{};  // +0x27 to +0x2B
    uint32_t field2C = 0;
    uint32_t data = 0;       // +0x30
    uint32_t field34 = 0, field38 = 0;
    uint16_t field3C = 0, field3E = 0;
    std::array<uint8_t, 4> bytes40{};  // +0x40 to +0x43
};

// 0201C9E0 after allocation. Unlike addWindow, this skips bytes +41 through +43.
inline void initializeWindows(std::vector<Window>& list, uint16_t& counter) {
    for (auto& w : list) {
        const auto bytes = w.bytes27;
        w = Window{};
        w.update = 0x0201CAB0;
        for (unsigned i = 2; i < 5; ++i) w.bytes27[i] = bytes[i];
    }
    counter = 0;
}

// 0201CAB0 to 0201CB78: the windows' commands.
inline bool runWindowCommand(uint32_t command, Window& w, const Host& host) {
    switch (command) {
    case 0x0201CAB0: return true;  // nothing
    case 0x0201CAB4: w.size = uint16_t(host.read(w.script)), w.script += 4; return true;
    case 0x0201CAD4: w.update = host.read(w.script), w.script += 4; return true;
    case 0x0201CAF4: w.script = host.read(w.script); return true;
    case 0x0201CB08:  // a frame: wait, then tiles
        w.wait = uint16_t(host.read(w.script));
        w.cell = host.read(w.script + 4);
        w.script += 8;
        return false;
    case 0x0201CB40: w.wait = uint16_t(host.read(w.script) & 255), w.script += 4; return false;
    case 0x0201CB64: w.script -= 4; return false;
    case 0x0201D3BC: w.script -= 4; return false;  // the sprites' own stop, in the idle script at 0206EDF8
    case 0x0201CB78: w.flags |= 2; return false;
    default: return host.windowCommand(command, w);
    }
}

// 0201C740: one frame of a window list.
inline void runWindows(std::vector<Window>& list, const Host& host) {
    for (Window& w : list) {
        if (!w.active || w.flags & 1) continue;
        host.windowCallback(w.update, w);
        if (--w.wait) continue;
        for (;;) {
            const uint32_t word = host.read(w.script);
            uint32_t command = 0x0201CB08;
            if (!(word & 0x80000000u)) command = word, w.script += 4;
            if (!runWindowCommand(command, w, host)) break;
        }
    }
}

// 0201C6C4: every running window with a size copies its tiles (its source
// plus its current tiles) to its place in the layer's map, through DMA
// channel 3 (020420C4).
inline void drawWindows(const std::vector<Window>& list,
                        const std::function<void(uint32_t channel, uint32_t from, uint32_t to, uint32_t size)>& copy) {
    for (const Window& w : list)
        if (w.active && !(w.flags & 1) && w.size) copy(3, w.source + w.cell, w.target, w.size);
}

// 0201C7FC: as 0201CF04, for windows.
inline void settleWindows(std::vector<Window>& list) {
    for (Window& w : list) {
        if (!w.active) continue;
        if (w.flags & 1) w.flags ^= 1;
        if (w.flags & 2) w.flags ^= 2, w.active = 0;
    }
}

// 0201C868: a window for a template on a layer, at a place in it and a
// row, with its data. Its target is the layer's map (the 28-byte rows at
// 02089CF0: base, then bytes per row) at the row.
inline Window* addWindow(std::vector<Window>& list, uint32_t layer, uint32_t source, uint16_t row,
                         uint32_t sprite, uint32_t data, const Host& host) {
    Window* w = nullptr;  // 0201C978
    for (Window& candidate : list)
        if (!candidate.active) {
            w = &candidate;
            break;
        }
    if (!w) return nullptr;
    *w = Window{};  // 0201C8DC
    w->active = sprite;
    w->update = host.read(sprite + 4), w->script = host.read(sprite + 8);
    w->layer = layer, w->source = source, w->row = row;
    const uint32_t table = 0x02089CF0 + 28 * layer;  // 0201C9B0
    w->target = host.read(table) + host.read(table + 4) * row;
    w->wait = 1, w->flags = 1;
    w->data = data;
    host.windowCallback(host.read(sprite), *w);
    return w;
}

} // namespace spectrobes::sprites
