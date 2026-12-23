#pragma once

#include <array>
#include <cstdint>

#include "../graphics/sprite_list.hpp"

// The controls on the lower screen of a battle (Seq_Battle, overlay 4, 0209708C and 020A842C to 020A98B4), the course's
// layer before it begins, and the numbers of damage that rise from a fighter.
namespace spectrobes::battle {

struct ControlDisplay {
    using Sprite = sprites::Sprite;
    using Window = sprites::Window;
    static constexpr int32_t full = 32 << 16;          // Of both gauges
    static constexpr int32_t aside = 256 << 16;        // Added to x where a sprite must not show
    static constexpr uint32_t resting = 0x0201D2F4;
    static constexpr uint32_t numbers = 0x020E7B60, weapons = 0x020E7A6C, signals = 0x020E7ACC;  // Lists of scripts
    enum Usable : uint32_t { usable = 1, visible = 2 };  // 4 bits for each of A, B, X, Y, L and R in `available`
    static constexpr uint32_t shows(unsigned button) { return uint32_t(visible) << (4 * button); }

    // The local side, save+0x990 and 888 bytes each
    struct Fighter {
        bool present = false;
        int16_t health = 0;
        std::array<int16_t, 2> ailments{};             // +0x80 and +0x82 of the unit
        uint8_t price = 0;                             // Of the first command of its second page
    };
    int32_t charge = 0, reserve = 0;                   // +0x318 and +0x31C
    uint32_t available = 0;                            // +0x324
    uint16_t lock = 0, mode = 0, weapon = 0;           // +0x32A, +0x32C and +0x332
    uint16_t heldSelect = 0;                           // +0x364. The fight is given up after 120 frames.
    std::array<uint16_t, 6> icons{};                   // Of the commands on the page at +0x33C
    std::array<Fighter, 3> fighters{};
    uint32_t flags = 0;                                // Scene+0x11C8C, bit 0 while they fight
    uint16_t combo = 0, course = 0;                    // Save+0x10DE and +0x10A8. Bit 1 of the latter: the banner is left out.
    uint8_t layer = 0, side = 0;                       // Save+0x1B71 and +0x10CC

    // 0209708C. In a list of sprites at the bottom screen, or strips of background layer 12
    struct Placement {
        uint32_t what;
        int16_t x, y;
    };
    static constexpr std::array<Placement, 17> layout{{
        {0x020E7814, 56, 174}, {0x020E7898, 128, 171}, {0x020E79C4, 8, 174}, {0x020E79B8, 174, 176}, {0x020E782C, 128, 142}, {0x020E78EC, 100, 158},
        {0x020E7850, 100, 126}, {0x020E78E0, 72, 142}, {0x020E7844, 2, 4}, {0x020E788C, 240, 4}, {0x020E791C, 2, 4}, {0x020E79D0, 240, 4},
        {0x020E785C, 210, 176}, {0x020E78BC, 210, 176}, {0x020E7868, 128, 10}, {0x020E7970, 128, 10}, {0x020E78D4, 128, 10}}};
    static constexpr Placement escape{0x020E78F8, 148, 146}, signal{0x020E79AC, 0, 156};  // The latter in linked battles
    struct Strip {
        uint32_t what;
        uint16_t file, row;                            // In the language's archive
    };
    static constexpr std::array<Strip, 8> strips{{{0x020E7910, 0x623, 28}, {0x020E794C, 0x622, 224}, {0x020E7988, 0x621, 64}, {0x020E797C, 0x621, 96},
        {0x020E78C8, 0x621, 74}, {0x020E7940, 0x621, 106}, {0x020E7928, 0x621, 84}, {0x020E79A0, 0x621, 116}}};

    // The callbacks of the strips. They choose a part of the picture. False: not one of these.
    bool run(uint32_t address, Window& w) const {
        const auto gauge = [&](int32_t value, uint32_t filling, uint32_t whole, bool isFull) {
            const int32_t part = value >> 16;
            if (isFull && part < 32) w.wait = 1, w.script = filling;
            else if (!isFull && part == 32) w.wait = 1, w.script = whole;
            else if (!isFull) w.cell = uint32_t(part) * w.size;
        };
        switch (address) {
        case 0x020A863C: case 0x020A86DC: case 0x020A877C: w.bytes40[0] = side; return true;
        case 0x020A85E4: command(0, w); return true;
        case 0x020A858C: command(1, w); return true;
        case 0x020A8534: command(2, w); return true;
        case 0x020A84DC: command(3, w); return true;
        case 0x020A8484: command(4, w); return true;
        case 0x020A842C: command(5, w); return true;
        case 0x020A8658: gauge(reserve, 0x020C2500, 0, true); return true;
        case 0x020A8694: gauge(reserve, 0, 0x020C6F84, false); return true;
        case 0x020A86F8: gauge(charge, 0x020C2FC8, 0, true); return true;
        case 0x020A8734: gauge(charge, 0, 0x020C6F54, false); return true;
        default: return false;
        }
    }

    // The callbacks of the sprites. `word` reads the lists of scripts, `signalLevel` is 0204CA74.
    template<class Word, class Level> bool run(uint32_t address, Sprite& s, Word&& word, Level&& signalLevel) const {
        const auto change = [&](uint32_t script) { s.wait = 1, s.script = script; };
        const auto button = [&](unsigned which) { show(s, available & shows(which) && flags); };
        switch (address) {
        // Setups
        case 0x020A8F0C: case 0x020A8F18: case 0x020A9084: case 0x020A9090: case 0x020A9340: case 0x020A934C: case 0x020A9358:
        case 0x020A9364: case 0x020A93F0: case 0x020A94C8: case 0x020A94D8: onTop(s); return true;
        case 0x020A8BCC: case 0x020A8CE4: case 0x020A8D98: case 0x020A94D4: case 0x020A9718: return true;
        // The two partners' buttons, for L and R, look different on the second page.
        case 0x020A8F24: show(s, available & shows(4)); if (mode == 0) change(0x020C446C); return true;
        case 0x020A8F7C: show(s, available & shows(4)); if (mode == 1) change(0x020C4484); return true;
        case 0x020A8FD4: show(s, available & shows(4)); if (mode == 0) change(0x020C3F5C); return true;
        case 0x020A902C: show(s, available & shows(4)); if (mode == 1) change(0x020C4454); return true;
        // Lights around them, once the reserve pays for the partner's command
        case 0x020A8E50: show(s, partner(1)); return true;
        case 0x020A8D9C: show(s, partner(2)); return true;
        case 0x020A92D4: button(0); return true;
        case 0x020A9268: button(1); return true;
        case 0x020A916C: button(3); return true;
        case 0x020A91D8: button(2); if (mode == 1) show(s, false), change(0x020C443C); return true;
        case 0x020A90DC: button(2); if (mode == 0) show(s, false), change(0x020C4424); return true;
        case 0x020A9370: if (mode == 0) change(0x020C40F4); return true;
        case 0x020A93B0: if (mode == 1) change(0x020C4304); return true;
        // While the reserve is being charged
        case 0x020A93FC: if (!lock || !(flags & 1)) change(0x020C43F4); return true;
        case 0x020A9464: if (lock == 1 && flags & 1) change(0x020C440C); return true;
        case 0x020A96A8: show(s, lock && flags & 1); return true;
        // Both gauges are full and all three stand: the second page's hint, and the first's.
        case 0x020A8AB8: case 0x020A8BD0: show(s, together() && mode == 1 && !lock && healthy()); return true;
        case 0x020A8CE8: show(s, together()); return true;
        case 0x020A9560:
            onTop(s);
            s.words[0] = weapon, change(word(weapons + 4 * weapon));
            return true;
        case 0x020A94E4:
            if (s.words[0] != weapon) s.words[0] = weapon, change(word(weapons + 4 * weapon));
            show(s, mode != 1);
            return true;
        case 0x020A9600: s.bytes48[0] = uint8_t(signalLevel()), s.script = word(signals + 4 * s.bytes48[0]); return true;
        case 0x020A95C0: {
            const int level = signalLevel();
            if (s.bytes48[0] != level) s.bytes48[0] = uint8_t(level), change(word(signals + 4 * s.bytes48[0]));
            return true;
        }
        // The bar slides out to the right while SELECT is held.
        case 0x020A969C: s.field38 = uint32_t(s.x); return true;
        case 0x020A9628:
            if (!heldSelect || !flags) s.x = aside + aside / 2;
            else s.x = int32_t(s.field38 + (uint32_t(aside) - s.field38) / 120 * heldSelect);
            return true;
        // The layer's two digits come in from the right, the word from the left.
        case 0x020A971C: digit(s, (layer + 1) / 10, word); return true;
        case 0x020A9788: digit(s, (layer + 1) % 10, word); return true;
        case 0x020A9804: slide(s, 8); return true;
        case 0x020A9834: slide(s, -8); return true;
        case 0x020A9864: if (course & 2) s.script = 0x020C5170; return true;
        default: return false;
        }
    }

    // Two commands of the course's announcement: the battle begins (the scene's +0x11C8C), and the announcement has
    // ended (+0x4B8).
    static bool announce(uint32_t code, uint32_t& battle, uint16_t& ended) {
        if (code == 0x020A988C) battle = 2;
        else if (code == 0x020A98A4) ended = 1;
        else return false;
        return true;
    }

    // A number of damage (020A87EC and 020A897C) has a picture of its own in the sprite, at +0x38: a count and three
    // parts of six bytes, copied from 020C2BA4 or 020C2FF0. The digits are added to the tiles of the parts.
    static constexpr std::array<uint32_t, 2> digitPictures{0x020C2BA4, 0x020C2FF0};
    using Digits = std::array<uint16_t, 10>;
    static void raise(Sprite& s, Digits& picture, uint32_t own, uint32_t amount) {
        const uint16_t hundreds = uint16_t(amount / 100), tens = uint16_t(amount % 100 / 10);
        // A number of one digit moves by half of a digit. The others should probably move by 4 pixels too, but
        // the original forgets the fraction: they move by 4/65536 of one.
        s.x += !hundreds && !tens ? -(8 << 16) : -4;
        picture[3] = uint16_t(picture[3] + (hundreds ? hundreds : -1));  // The tile before the digits is empty.
        picture[6] = uint16_t(picture[6] + (hundreds || tens ? tens : -1));
        picture[9] = uint16_t(picture[9] + amount % 10);
        s.cell = own, s.field20 = uint32_t(-(2 << 16)), s.bytes27[4] = 129;
    }
    // 020A8798 and 020A8928: up, by 15/16 of the last step
    static void rise(Sprite& s) {
        const int32_t speed = int32_t(s.field20);
        s.y += speed;
        s.field20 = uint32_t((int64_t(speed) * 0xF00 + 0x800) >> 12);
    }

private:
    static void show(Sprite& s, bool on) { s.x = int32_t((uint32_t(s.x) & (on ? 0x00FFFFFFu : ~0u)) | (on ? 0 : aside)); }
    static void onTop(Sprite& s) { s.bytes27[4] = 130; }  // Priority 2 for all of its parts
    static void slide(Sprite& s, int pixels) {
        s.x += pixels * 65536;
        if (++s.bytes48[0] == 12) s.update = resting;
    }
    template<class Word> void digit(Sprite& s, unsigned value, Word&& word) const {
        if (course & 2) s.flags |= 2;
        else s.script = word(numbers + 4 * value);
    }
    void command(unsigned button, Window& w) const {
        const uint32_t check = available >> (4 * button);
        const uint16_t part = check & visible ? uint16_t(icons[button] * 2 + (check & usable)) : 0;
        w.cell = uint32_t(part) * w.size;
    }
    bool partner(unsigned which) const {
        const Fighter& f = fighters[which];
        return f.present && f.health && available & shows(4) && f.price <= reserve >> 19;
    }
    bool together() const { return flags & 1 && fighters[1].health && fighters[2].health && reserve == full && charge == full && !combo; }
    bool healthy() const {
        for (const Fighter& f : fighters)
            if (f.ailments[0] || f.ailments[1]) return false;
        return true;
    }
};

} // namespace spectrobes::battle
