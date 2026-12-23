#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace spectrobes::sprites {

// Background map rectangles. The layer descriptor is shared with windows.
struct TileLayer {
    uint32_t tiles, entryBytes, map, mapBytes, format, field14;
    uint16_t width, height;
};

struct TileRect {
    uint32_t active = 0, update = 0x0201C32C, script = 0, field0C = 0;
    uint32_t source = 0, target = 0, layer = 0;
    uint16_t x = 0, y = 0, width = 0, height = 0, wait = 0;
    uint8_t flags = 0, field27 = 0;
    uint16_t paletteFrom = 0, paletteTo = 0;
    uint32_t field2C = 0, data = 0;
    std::array<uint8_t, 16> work{};
};

struct TileHost {
    std::function<const TileLayer&(uint32_t)> layer;
    std::function<uint32_t(uint32_t)> read;
    std::function<void(uint32_t, TileRect&)> callback;
    std::function<bool(uint32_t, TileRect&)> command;
    std::function<void()> error; // 02041C90
};

// 0201C24C after allocation.
inline void initializeTiles(std::vector<TileRect>& list, int16_t& scrollX, int16_t& scrollY, uint16_t& counter) {
    for (auto& rect : list) rect = TileRect{};
    scrollX = scrollY = 0;
    counter = 0;
}

// 0201C0A4, 0201C13C and 0201C17C. Text maps consist of 32x32
// screen blocks. Only the offset within the block is checked against size.
inline void locateTiles(TileRect& t, const TileHost& host) {
    const auto& l = host.layer(t.layer);
    if (!l.map) host.error();
    uint32_t index, block = 0;
    if (l.format == 0) {
        const bool wide = (l.width & 64) != 0;
        const bool tall = (l.height & 64) != 0;
        const unsigned quadrant = (t.y >= 32 ? 2u : 0u) + (t.x >= 32 ? 1u : 0u);
        // 02075D60. An absent quadrant maps back to the first block.
        if (wide && tall) block = quadrant;
        else if ((wide && quadrant == 1) || (tall && quadrant == 2)) block = 1;
        index = (t.y & 31u) * 32 + (t.x & 31u);
    } else if (l.format <= 2) {
        index = uint32_t(t.y) * l.width + t.x;
    } else {
        host.error();
        return;
    }
    const uint32_t offset = index * l.entryBytes;
    if (offset >= l.mapBytes) host.error();
    t.target = l.map + block * 2048 + offset;
}

// 0201BF34 and 0201BFA8 use 0201C214 to find a slot and 0201C014 to set it up.
inline TileRect* addTiles(std::vector<TileRect>& list, uint32_t layer, uint16_t x, uint16_t y,
                          uint32_t descriptor, const TileHost& host, uint32_t data = 0) {
    for (auto& t : list) {
        if (t.active) continue;
        t = TileRect{};
        t.active = descriptor;
        t.update = host.read(descriptor + 4);
        t.script = host.read(descriptor + 8);
        t.layer = layer;
        t.x = x;
        t.y = y;
        t.flags = t.wait = 1;
        locateTiles(t, host);
        t.data = data;
        host.callback(host.read(descriptor), t);
        return &t;
    }
    return nullptr;
}

// 0201BE0C, commands 0201C32C through 0201C3EC.
inline void runTiles(std::vector<TileRect>& list, const TileHost& host) {
    for (auto& t : list) {
        if (!t.active || (t.flags & 1)) continue;
        if (t.update != 0x0201C32C && t.update != 0x0201C330) host.callback(t.update, t);
        if (--t.wait) continue;
        for (;;) {
            const uint32_t word = host.read(t.script);
            const bool frame = (word & 0x80000000u) != 0;
            if (!frame) t.script += 4;
            switch (frame ? 0x0201C37C : word) {
            case 0x0201C32C: case 0x0201C330: continue;
            case 0x0201C334: t.script = host.read(t.script); continue;
            case 0x0201C348: {
                const uint32_t size = host.read(t.script);
                t.width = uint16_t(size >> 16);
                t.height = uint16_t(size);
                t.script += 4;
                continue;
            }
            case 0x0201C37C:
                t.wait = uint16_t(frame ? word : host.read(t.script));
                t.source = host.read(t.script + 4);
                t.script += 8;
                break;
            case 0x0201C3B4: t.wait = uint8_t(host.read(t.script)); t.script += 4; break;
            case 0x0201C3D8: case 0x0201D3BC: t.script -= 4; break;  // The latter is the sprites' own.
            case 0x0201C3EC: t.flags |= 2; break;
            default: if (host.command(word, t)) continue;
            }
            break;
        }
    }
}

// 0201BBA8. Source rows are packed. Destination rows retain their layer stride.
inline void drawTiles(const std::vector<TileRect>& list, const TileHost& host,
                      const std::function<uint16_t(uint32_t, unsigned)>& read,
                      const std::function<void(uint32_t, unsigned, uint16_t)>& write) {
    for (const auto& t : list) {
        if (!t.active || (t.flags & 1) || !t.source || !t.width || !t.height) continue;
        const auto& l = host.layer(t.layer);
        if (l.format > 2) {
            host.error();
            continue;
        }
        const unsigned stride = l.format == 0 ? 32 : l.width;
        const unsigned size = l.format == 1 ? 1 : 2;
        uint32_t source = t.source;
        for (unsigned y = 0; y < t.height; ++y) {
            uint32_t target = t.target + y * stride * size;
            for (unsigned x = 0; x < t.width; ++x) {
                uint16_t value = read(source, size);
                if (size == 2 && (value & 0xF000) == t.paletteFrom)
                    value = uint16_t((value & 0xFFF) | t.paletteTo);
                write(target, size, value);
                target += size;
                source += size;
            }
        }
    }
}

// 0201BEC8
inline void settleTiles(std::vector<TileRect>& list) {
    for (auto& t : list) {
        if (!t.active) continue;
        if (t.flags & 2) t.active = 0;
        t.flags &= 0xFC;
    }
}

} // namespace spectrobes::sprites
