#pragma once

#include "../core/resources.hpp"
#include <array>
#include <cstdint>
#include <optional>

namespace spectrobes::map {

// Field cutscenes show at most two character portraits. Each occupies a
// 60-byte record from context +0xE5C plus an image handle at +0xE48, and
// owns four object palettes starting at row 8 + 4 * slot.
struct Portrait {
    uint8_t id = 255, expression = 255;  // +0xE60/+0xE61, 255 when free
    bool talking = false;                // +0xE62, selects the talking animation
    uint32_t talk = 0;                   // +0xE64, 1 forces talking and 2 silence
    bool flipped = false;                // +0xE68, faces right on the left side
    int32_t x = 0, y = 0;                // +0xE70/+0xE74, 20.12 fixed point
    bool image = false, sprite = false;  // +0xE48 and +0xE5C allocated
    // Shake state, 16 bytes per slot from +0xED4. Freeing a slot keeps it.
    uint16_t shaking = 0;     // frames left, 0xFFFF for ever
    uint32_t shakeRate = 0;   // +0xED8, stored by command 11 and never read
    uint32_t shakeClock = 0;  // +0xEDC, 20.12 index into the sway tables
    uint32_t shakeKind = 0;   // +0xEE0: 0 and 2 sway, 1 jitters
    int screenX = 0, screenY = 0;  // sprite position written by 020C7EE0

    unsigned palette(unsigned slot) const { return 8 + 4 * slot; }
};

// Portraits 1 to 8. Index zero is unused in both tables.
// 020CEB2C holds the image resources and 020CEB50 the palettes.
constexpr uint16_t portraitImages[9] = {0, 15, 12, 14, 11, 16, 17, 10, 13};
constexpr uint16_t portraitPalettes[9] = {0, 6, 3, 5, 2, 7, 8, 1, 4};
constexpr uint16_t whitePalette = 9;   // loaded by command 25 before its fade
constexpr uint16_t flashPalette = 44;  // the sliding silhouette

using PortraitPalette = std::array<uint16_t, 64>;

// 020C46FC and 020C4414 mix each channel with white. Weight 255 keeps
// the source colour and 0 is white. The transparency bit is dropped.
inline uint16_t fadeColor(uint16_t color, unsigned weight) {
    uint16_t result = 0;
    for (unsigned shift = 0; shift < 15; shift += 5) {
        const unsigned channel = (color >> shift) & 31;
        result |= uint16_t(((channel * weight + 31 * (255 - weight)) / 255) << shift);
    }
    return result;
}

inline PortraitPalette fadePalette(const PortraitPalette& source, unsigned weight) {
    PortraitPalette faded{};
    for (size_t i = 0; i < source.size(); ++i) faded[i] = fadeColor(source[i], weight);
    return faded;
}

struct Portraits {
    std::array<Portrait, 2> slots;
    Pack pack;            // main pack, for palettes faded in software
    PortraitPalette source{};  // the 128-byte buffer at context +0xE00
    bool flash = false;   // silhouette sprite at context +0xDE4
    int flashX = 0, flashY = 0;  // its screen position
    int32_t speed = 7 << 12;     // +0xE50, horizontal pixels per frame when leaving
    int jitterX = 0, jitterY = 0;  // 020D8F14/18, shared by every jittering portrait

    static bool valid(unsigned id) { return id >= 1 && id <= 8; }

    // 020C6C7C
    int find(unsigned id) const {
        for (int i = 0; i < 2; ++i)
            if (slots[i].id == id) return i;
        return -1;
    }

    // 020C6C4C
    int vacant() const { return find(255); }

    // 020C4888 and 020C45A4 decompress the palette into a heap buffer.
    bool loadSource(unsigned id) {
        const auto data = unpackLz10(pack.entry(portraitPalettes[id]));
        if (!data || data->size() < 128) return false;
        const Bytes bytes{data->data(), data->size()};
        for (size_t i = 0; i < source.size(); ++i) source[i] = bytes.half(2 * i);
        return true;
    }

    // 020C5C98 frees the sprite but keeps the image.
    template <class Host>
    void clear(unsigned slot, Host& host) {
        auto& portrait = slots[slot];
        portrait.id = portrait.expression = 255;
        portrait.flipped = portrait.talking = false;
        portrait.talk = 0;
        if (portrait.sprite) host.releasePortraitSprite(slot);
        portrait.sprite = false;
    }

    // 020C6FE4
    void setTalking(unsigned slot, bool talking) {
        auto& portrait = slots[slot];
        portrait.talking = portrait.talk == 1 ? true : portrait.talk == 2 ? false : talking;
    }

    // 020C55A8 and 020C56F0 restart the sprite on the animation for the
    // current expression and talking state, and reset its scale.
    template <class Host>
    void animate(unsigned slot, Host& host) const {
        const auto& portrait = slots[slot];
        host.animatePortrait(slot, portrait.id, portrait.expression, portrait.talking,
                             portrait.x >> 12, portrait.y >> 12);
        host.scalePortrait(slot, portrait.flipped, 4096, 4096);
    }

    // 020C7EE0 positions the sprite at the whole-pixel position (rounded
    // toward zero) plus any shake offset. Kinds 0 and 2 read the tables at
    // 020CF39C and 020D1B5C. Kind 1 picks a new jitter whenever its clock
    // passes one unit, from -2..0 horizontally but 0..2 vertically.
    template <class Host>
    void place(unsigned slot, Host& host) {
        static constexpr int8_t sway[6][2] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {2, 0}, {1, 0}};
        static constexpr int8_t tremble[19][2] = {
            {0, 0},  {-1, -2}, {2, 0},  {3, 1},   {-4, -5}, {-5, 0}, {6, -2},
            {-7, 0}, {8, -1},  {8, -9}, {8, -1},  {-1, -2}, {0, 0},  {-4, -5},
            {2, 0},  {-5, 0},  {6, -2}, {3, 1},   {-7, 0}};
        auto& portrait = slots[slot];
        if (!portrait.sprite) return;
        int x = portrait.x / 4096, y = portrait.y / 4096;
        if (portrait.shaking) {
            const unsigned step = portrait.shakeClock >> 12;
            if (portrait.shakeKind == 0 && step < std::size(sway)) {
                x += sway[step][0];
                y += sway[step][1];
            } else if (portrait.shakeKind == 2 && step < std::size(tremble)) {
                x += tremble[step][0];
                y += tremble[step][1];
            } else if (portrait.shakeKind == 1) {
                if (portrait.shakeClock >= 4096) {
                    jitterX = host.random(3) - 2;
                    jitterY = host.random(3);
                    portrait.shakeClock = 0;
                }
                x += jitterX;
                y += jitterY;
            }
        }
        portrait.screenX = x;
        portrait.screenY = y;
        host.placePortrait(slot, x, y);
    }

    // 020C532C runs after every command tick. A shaking portrait counts
    // down and advances its clock by a random 0..4 units half the time.
    // The sways wrap after 6 and 19 units.
    template <class Host>
    void update(Host& host) {
        for (unsigned slot = 0; slot < 2; ++slot) {
            auto& portrait = slots[slot];
            if (portrait.shaking) {
                if (portrait.shaking != 0xFFFF) --portrait.shaking;
                const uint32_t step = host.random(2) ? uint32_t(host.random(5)) << 12 : 0;
                portrait.shakeClock += step;
                if (portrait.shakeKind == 0) portrait.shakeClock %= 0x6000;
                else if (portrait.shakeKind == 2) portrait.shakeClock %= 0x13000;
            }
            place(slot, host);
        }
    }

    // 020C5C30
    template <class Host>
    void release(unsigned slot, Host& host) {
        if (slots[slot].image) host.releasePortraitImage(slot);
        slots[slot].image = false;
        clear(slot, host);
    }

    // 020C5970 claims a vacant slot off screen at (-64, 128). Command 25
    // starts from a white palette and fades in later. Returns false if
    // the portrait is already shown, or if both slots are taken, where the
    // original would write through slot -1.
    template <class Host>
    bool assign(unsigned id, unsigned expression, bool flipped, bool white, Host& host) {
        if (find(id) >= 0 || vacant() < 0) return false;
        const unsigned slot = unsigned(vacant());
        clear(slot, host);
        auto& portrait = slots[slot];
        if (portrait.image) host.releasePortraitImage(slot);
        host.loadPortraitImage(slot, portraitImages[id]);
        portrait.image = true;
        host.loadPalette(white ? whitePalette : portraitPalettes[id], portrait.palette(slot));
        portrait.flipped = flipped;
        portrait.x = -64 * 4096;
        portrait.y = 128 << 12;
        portrait.expression = uint8_t(expression);
        portrait.id = uint8_t(id);
        host.createPortraitSprite(slot, id, expression, portrait.x >> 12, portrait.y >> 12);
        portrait.sprite = true;
        host.scalePortrait(slot, flipped, 4096, 4096);
        return true;
    }
};

} // namespace spectrobes::map
