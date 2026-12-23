#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "../core/quaternion.hpp"

// The two sprite lists of the field's scenes (resident code, 0201A8A8 to 0201BB48). They work like the lists in
// sprite_list.hpp, but their sprites can be scaled and mirrored. The first list shows parts of pictures that stay in
// video memory. The second copies the tiles of the frame on show there each frame.
namespace spectrobes::field_sprites {

// The buffers of the sprite memory: 128 entries of 8 bytes for each screen
constexpr uint32_t buffers = 0x02089F58, entries = 128, entrySize = 8;

struct Screens {
    std::array<uint32_t, 2> cursor{};    // 02089B68 and 02089B60, addresses in the buffers, upper screen first
    std::array<uint16_t, 2> nextTile{};  // 02089B3C and 02089B48
    std::array<uint32_t, 2> tiles{};     // 02089E40 and 02089E5C
    std::array<int32_t, 2> tileUnit{};   // The word after each: bytes for one step of a tile number

    static constexpr uint32_t end(bool below) { return buffers + (below ? 2 : 1) * entries * entrySize; }
};

struct Scroll {
    int16_t x = 0, y = 0;
};

inline int partX(uint16_t a1) { return int32_t(uint32_t(a1) << 23) >> 23; }

// Entries 4 * `index` to 4 * `index` + 3 hold one matrix in their fourth halfwords. Neither list turns its sprites.
template <class Write>
void writeMatrix(bool below, unsigned index, int across, int down, Write&& write) {
    const uint32_t at = buffers + (below ? entries * entrySize : 0) + (index & 255) * 32;
    write(at + 6, uint16_t(across));
    write(at + 14, uint16_t(0));
    write(at + 22, uint16_t(0));
    write(at + 30, uint16_t(down));
}

// 92 bytes
struct Fixed {
    uint32_t active = 0;            // +0
    uint32_t cell = 0;              // +10: a count, then three attributes for each part
    int32_t x = 0, y = 0;           // +14, +18 in 1/65536 pixels
    bool scaled = false;            // +24
    uint16_t width = 0, block = 0;  // +28, +2A: pixels in a row of the sheet and in one block
    uint16_t height = 0;            // +2C
    int32_t scaleX = 0, scaleY = 0; // +30, +34: as the display wants them, 1000 is the natural size
    uint8_t palette = 0;            // +38
    uint16_t tile = 0;              // +3A
    uint8_t flags = 0;              // +3E: 1 skip once, 2 remove, 128 on the lower screen
};

// 0201A8A8
template <class Half, class Write>
void draw(const std::vector<Fixed>& list, unsigned firstMatrix, Scroll scroll, Screens& screens, Half&& half, Write&& write) {
    for (unsigned number = 0; number < list.size(); ++number) {
        const auto& s = list[number];
        if (!s.active || s.flags & 1 || !s.cell) continue;
        const bool below = s.flags & 128;
        const unsigned matrix = number + firstMatrix, parts = half(s.cell);
        uint32_t& at = screens.cursor[below];
        for (unsigned i = 0; i < parts && at != Screens::end(below); ++i) {
            const uint32_t part = s.cell + 2 + 6 * i;
            const uint16_t a0 = half(part), a1 = half(part + 2), a2 = half(part + 4);
            const auto y = int16_t((s.y >> 16) + int8_t(a0) - scroll.y);
            const auto x = int16_t((s.x >> 16) + partX(a1) - scroll.x);
            if (uint32_t(y + 32) >= 256 || uint32_t(x + 32) >= 320) continue;
            if (s.scaled) {
                const int number10 = a2 & 0x3FF, across = s.width / s.block, size = s.block * s.height / 64;
                int column = number10 % s.width / size;
                if (s.scaleX == -4096 && s.scaleY != 4096) column = across - 1 - column; // mirrored
                const int tile = size * column + s.width * (number10 / s.width);
                write(at, uint16_t((a0 & 0xFF00) | (y & 255) | 0x100));
                write(at + 2, uint16_t((a1 & 0xC000) | (x & 0x1FF) | (matrix << 9 & 0x3E00)));
                // The palette was meant to be added. As written, `&` leaves only bits that both have.
                const unsigned shift = (a2 + 12) & 255;
                const uint32_t mask = shift < 32 ? uint32_t(s.palette) << shift : 0;
                write(at + 4, uint16_t((tile + s.tile + 0xC00) & mask & 0x3FF));
            } else {
                write(at, uint16_t((a0 & 0xFF00) | (y & 255)));
                write(at + 2, uint16_t((a1 & 0xFE00) | (x & 0x1FF)));
                write(at + 4, uint16_t((a2 & 0xC00) + (s.palette << 12) + ((a2 + s.tile) & 0x3FF)));
            }
            at += entrySize;
        }
        if (s.scaled) writeMatrix(below, matrix, s.scaleX >> 4, s.scaleY >> 4, write);
    }
}

// 104 bytes
struct Streamed {
    uint32_t active = 0;            // +0
    uint32_t cell = 0;              // +10: a count, where its tiles start (in 16 bytes), their size in bytes, the parts
    uint32_t source = 0;            // +14
    uint16_t tile = 0;              // +1C, given out in each frame
    bool transformed = false;       // +20
    uint16_t shown = 1;             // +26
    int32_t scaleX = 4096, scaleY = 4096; // +28, +2C
    uint32_t mirrored = 0;          // +30
    int32_t x = 0, y = 0;           // +34, +38
    uint8_t flags = 0;              // +46, as above
    uint8_t palette = 0;            // +4B

    // 0201B728
    void transform(uint32_t mirror, int32_t across, int32_t down) {
        transformed = !(mirror == 1 && across == 4096 && down == 4096);
        mirrored = mirror;
        scaleX = across;
        scaleY = down;
    }
};

// A part's corner under a scale that keeps the middle of a part of 32 pixels in its place
inline int scaledPlace(int place, int32_t scale) {
    return (place * scale - (0x20000 - scale * 32) / 2) / 4096;
}

// 0201B1B8
template <class Half, class Write>
void draw(std::vector<Streamed>& list, unsigned firstMatrix, Scroll scroll, Screens& screens, Half&& half, Write&& write) {
    // 0206EE10: by shape and size
    static constexpr uint8_t widths[3][4]{{8, 16, 32, 64}, {16, 32, 32, 64}, {8, 8, 16, 32}};
    unsigned seen = 0;
    for (unsigned number = 0; number < list.size(); ++number) {
        auto& s = list[number];
        if (!s.active || s.flags & 1 || !s.cell) continue;
        const bool below = s.flags & 128;
        const unsigned matrix = number + firstMatrix + seen++; // It counts the sprites twice.
        const unsigned parts = half(s.cell);
        const int unit = screens.tileUnit[below];
        s.tile = screens.nextTile[below];
        screens.nextTile[below] = uint16_t(s.tile + (half(s.cell + 4) + unit - 1) / unit);
        if (!s.scaleX || !s.scaleY) {
            s.shown = 0;
            continue;
        }
        uint32_t& at = screens.cursor[below];
        for (unsigned i = 0; i < parts && at != Screens::end(below); ++i) {
            const uint32_t part = s.cell + 6 + 6 * i;
            const uint16_t a0 = half(part), a1 = half(part + 2), a2 = half(part + 4);
            const auto y = int16_t(scaledPlace(int8_t(a0), s.scaleY) - scroll.y + (s.y >> 16));
            int place = scaledPlace(partX(a1), s.scaleX) - scroll.x;
            if (s.mirrored == 1) {
                const int width = a0 >> 14 < 3 ? widths[a0 >> 14][a1 >> 14] : 0; // No picture has the fourth shape.
                place = -(place + width / 2) - width / 2;
            }
            const auto x = int16_t(place + (s.x >> 16));
            if (uint32_t(y + 32) >= 288 || uint32_t(x + 32) >= 368) continue;
            write(at, uint16_t((a0 & 0xFF00) | (y & 255) | (s.transformed ? 0x100 : 0)));
            write(at + 2, uint16_t((x & 0x1FF) | (s.transformed ? (a1 & 0xC000) | (matrix << 9 & 0x3E00)
                                                                : (a1 & 0xFE00) | (s.mirrored ? 0x1000 : 0))));
            write(at + 4, uint16_t((a2 & 0xF3FF) + 0x800 + s.tile + (s.palette << 12)));
            at += entrySize;
        }
        if (s.transformed) {
            const int across = Quaternion::fixedRatio(4096, s.scaleX), down = Quaternion::fixedRatio(4096, s.scaleY);
            writeMatrix(below, matrix, (s.mirrored ? -across : across) >> 4, down >> 4, write);
        }
    }
}

// 0201B10C: `transfer(source, destination, size)` copies the tiles of the frames on show.
template <class Half, class Transfer>
void uploadTiles(const std::vector<Streamed>& list, const Screens& screens, Half&& half, Transfer&& transfer) {
    for (const auto& s : list) {
        if (!s.active || s.flags & 1 || !s.cell) continue;
        const bool below = s.flags & 128;
        transfer(s.source + 16u * half(s.cell + 2), screens.tiles[below] + s.tile * screens.tileUnit[below], half(s.cell + 4));
    }
}

// 0201AD64 and 0201B814
template <class Sprite>
void settle(std::vector<Sprite>& list) {
    for (auto& s : list) {
        if (!s.active) continue;
        s.flags &= uint8_t(~1);
        if (s.flags & 2) s.flags &= uint8_t(~2), s.active = 0;
    }
}

} // namespace spectrobes::field_sprites
