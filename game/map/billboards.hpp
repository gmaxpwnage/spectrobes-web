#pragma once

#include <array>
#include <cstdint>
#include <vector>

// Flat animated pictures in the 3D scene (resident code, 0201802C to 02018BC4): a picture is made of parts like a
// sprite, and each part becomes a textured rectangle. The field uses them for its smaller effects and markers.
namespace spectrobes::billboards {

// A sequence is a list of steps of four halfwords. A frame names a picture and its time. A shift before a frame moves
// that frame's picture.
enum Step : uint16_t { end = 0, frame = 1, shift = 7 };

struct Sequence {
    uint16_t loops = 0, start = 0;
    uint32_t steps = 0; // address
};

struct Billboard {
    bool visible = true;                       // +0
    std::array<uint16_t, 3> angles{};          // +2, about x, y and z in this order
    std::array<int32_t, 3> position{};         // +8
    std::array<int32_t, 3> scale{4096, 4096, 4096}; // +14
    uint16_t diffuse = 0x739C, ambient = 0x739C; // +44, +46
    uint32_t polygon = 0x1FC0;                   // +48: bits 0 to 7 as in the display's register, alpha 8 to 12, id 13 to 18
    uint32_t texture = 0x8003;                   // +4C: format 0 to 2, texture matrix 3 and 4, repeat 11 and 12, flip 13 and 14, clear color 15
    uint32_t pixels = 0, colors = 0;           // +50, +54: addresses in the texture memory
    uint16_t sequence = 1;                     // +5C. A new one starts with the second.
    uint16_t time = 0, step = 0;               // +5E, +60
    bool stopped = false;                      // +62
    bool streamed = false;                     // +64: only the picture on show is in the texture memory

    // 02017FF0. 02017FC0 changes the sequence and goes on at the same step.
    void play(unsigned number) { sequence = uint16_t(number), time = step = 0; }

    // 020181F0. Returns whether another step began. At its end a sequence goes back to its start, where one that does
    // not loop stops. It fails to stop if its last step is a shift.
    template <class Half>
    bool advance(const Sequence& s, Half&& half) {
        if (stopped) return false;
        const uint32_t at = s.steps + 8 * step;
        if (time < half(at + 4)) {
            ++time;
            return false;
        }
        time = 1;
        switch (half(at + 8)) {
        case Step::end:
            step = s.start;
            if (!s.loops) stopped = true;
            break;
        case Step::frame: ++step; break;
        case Step::shift: step = half(at + 16) ? uint16_t(step + 2) : s.start; break;
        }
        return true;
    }
};

// 0206ECD8 by shape and size, in pixels, and 0206ECC0, the same as the display's codes
constexpr uint8_t sizes[3][4][2]{{{8, 8}, {16, 16}, {32, 32}, {64, 64}}, {{16, 8}, {32, 8}, {32, 16}, {64, 32}}, {{8, 16}, {8, 32}, {16, 32}, {32, 64}}};
constexpr uint8_t sizeCodes[3][4][2]{{{0, 0}, {1, 1}, {2, 2}, {3, 3}}, {{1, 0}, {2, 0}, {2, 1}, {3, 2}}, {{0, 1}, {0, 2}, {1, 2}, {2, 3}}};

struct Corner {
    int16_t s, t; // 1/16 pixels of the texture
    int16_t x, y; // 1/4096
};

struct Rectangle {
    uint32_t texture = 0; // as in the display's register
    uint16_t palette = 0;
    int16_t z = 0;
    std::array<Corner, 4> corners{};
};

// The parts of a picture: a tile number in the file, then the three attributes of a sprite. FFFF ends the list.
template <class Half, class Use>
void eachPart(uint32_t picture, Half&& half, Use&& use) {
    for (; half(picture) != 0xFFFF; picture += 8) use(half(picture), half(picture + 2), half(picture + 4), half(picture + 6));
}

// 0201802C: `transfer(tile, destination, bytes)` copies from the file's tiles, 32 bytes each.
template <class Half, class Transfer>
void uploadPicture(const Billboard& b, uint32_t picture, Half&& half, Transfer&& transfer) {
    eachPart(picture, half, [&](uint16_t tile, uint16_t a0, uint16_t a1, uint16_t a2) {
        const auto& size = sizes[a0 >> 14][a1 >> 14];
        transfer(tile & 0x7FFF, b.pixels + 32 * (a2 & 0x3FF), size[0] * size[1] / 64 * 32);
    });
}

// 020181A0, from 02018304. `picture(number)` gives the address of a picture. `before` is the step that was on show when
// the frame began: the game looks for the shift in front of that one, so when a step begins, its shift comes a frame
// late and the one of the step before stays for a frame.
template <class Half, class Picture>
std::vector<Rectangle> draw(const Billboard& b, const Sequence& s, Half&& half, Picture&& picture, unsigned before) {
    std::vector<Rectangle> all;
    const uint32_t at = s.steps + 8 * b.step, shift = s.steps + 8 * before - 8;
    int shiftX = 0, shiftY = 0;
    if (b.step && half(shift) == Step::shift) shiftX = int16_t(half(shift + 2)), shiftY = int16_t(half(shift + 4));
    const auto bits = [&](int from, int count) { return b.texture >> from & ((1u << count) - 1); };
    eachPart(picture(half(at + 2)), half, [&](uint16_t tile, uint16_t a0, uint16_t a1, uint16_t a2) {
        const auto& size = sizes[a0 >> 14][a1 >> 14];
        const auto& code = sizeCodes[a0 >> 14][a1 >> 14];
        const auto left = int16_t((shiftX + (int32_t(uint32_t(a1) << 23) >> 23)) * 64);
        const auto top = int16_t(-(int8_t(a0) + shiftY) * 64);
        const auto right = int16_t(left + size[0] * 64), bottom = int16_t(top - size[1] * 64);
        Rectangle r;
        const uint32_t pixels = b.pixels + 32 * (b.streamed ? a2 & 0x3FF : tile & 0x7FFF);
        r.texture = pixels >> 3 | bits(0, 3) << 26 | bits(3, 2) << 30 | code[0] << 20 | code[1] << 23 | bits(11, 2) << 16 |
                    bits(13, 2) << 18 | bits(15, 1) << 29;
        r.palette = uint16_t(uint16_t(b.colors + 32 * (a2 >> 12)) >> (bits(0, 3) == 2 ? 3 : 4)); // finer for four colors
        r.z = int16_t(-(a2 >> 10 & 3) * 32); // The priority puts parts behind others.
        const auto s0 = int16_t(a1 & 0x1000 ? size[0] * 16 : 0), s1 = int16_t(size[0] * 16 - s0);
        const auto t0 = int16_t(a1 & 0x2000 ? size[1] * 16 : 0), t1 = int16_t(size[1] * 16 - t0);
        r.corners = {{{s0, t0, left, top}, {s0, t1, left, bottom}, {s1, t1, right, bottom}, {s1, t0, right, top}}};
        all.push_back(r);
    });
    return all;
}

// The two files of a picture set, read when a billboard is made (0201890C). It joins the scene in front of the others,
// so the newest is drawn first. All sequences of the field's files loop from their first step.
template <class Half>
std::vector<uint32_t> pictureAddresses(uint32_t file, Half&& half) {
    std::vector<uint32_t> all(uint16_t(half(file) << 14 >> 16));
    for (size_t i = 0; i < all.size(); ++i) all[i] = file + 2 * half(uint32_t(file + 8 * i));
    return all;
}
template <class Half>
std::vector<Sequence> readSequences(uint32_t file, Half&& half) {
    std::vector<Sequence> all(half(file));
    for (size_t i = 0; i < all.size(); ++i) all[i] = {1, 0, file + 2 * half(uint32_t(file + 8 + 2 * i))};
    return all;
}

// The value for the display's polygon attributes
inline uint32_t polygonAttributes(const Billboard& b) {
    return (b.polygon & 0xFF) | (b.polygon >> 8 & 31) << 16 | (b.polygon >> 13 & 63) << 24;
}

} // namespace spectrobes::billboards
