// The lower screen of a chamber with its two Spectrobes (ASUE, overlay 2, 020957E0 to 020972B4): bars, numbers, names,
// icons, and what they say about friendship. The rules are in chamber.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "../save/species.hpp"

namespace spectrobes::incubator {

struct PartnerPanel {
    // A picture of several tiles as the hardware takes it, built by the sprite itself
    struct Tile {
        uint16_t y, x, number;
    };
    using Picture = std::vector<Tile>;

    static constexpr int length = 80, most = 5;  // of a bar in pixels, and of its tiles
    static constexpr uint16_t mirrored = 0x1000;

    // 02095A08. A bar grows to the right on the left side and to the left on the right one. The largest tiles come first.
    // The last one is moved back when it is not full. A full bar has a palette of its own.
    static Picture bar(uint8_t percent, bool right, bool full) {
        constexpr Tile usual[]{{0, 0, 0x400}, {0, 0x4000, 0x456}, {0x4000, 0x8000, 0x45A}}, best[]{{0, 0, 0x408}, {0x4000, 0, 0x409}, {0x4000, 0x4000, 0x40B}};
        const auto& shapes = full ? best : usual;
        Picture all;
        int left = percent * length / 100, x = 0;
        while (int(all.size()) < most && left > 0) {
            const int size = left >= 32 ? 2 : left >= 16 ? 1 : 0, width = 8 << size;
            if (left < 8) x += right ? 8 - left : left - 8;
            if (right) x -= width;
            all.push_back(tile(shapes[size], x, right, full ? 6 : 0));
            if (!right) x += width;
            left -= width;
        }
        return all;
    }
    // 02095B8C. The bar behind it, for a value to come. Its last tile has a picture for each width.
    static Picture background(uint8_t percent, bool right) {
        constexpr Tile shapes[]{{0, 0, 0x408}, {0x4000, 0, 0x409}, {0x4000, 0x4000, 0x40B}};
        Picture all;
        int left = percent * length / 100, x = 0;
        while (int(all.size()) < most && left > 0) {
            if (left < 8) {
                if (right) x -= 8;
                all.push_back(tile({0, 0, uint16_t(0x401 + left)}, x, right, 0));
                break;
            }
            const int size = left >= 32 ? 2 : left >= 16 ? 1 : 0, width = 8 << size;
            if (right) x -= width;
            all.push_back(tile(shapes[size], x, right, 0));
            if (!right) x += width;
            left -= width;
        }
        return all;
    }
    // 0209592C. The frame around the largest value possible
    static Picture frame(uint8_t percent, bool right) {
        const int width = percent * length / 100, start = right ? -8 : 0, direction = right ? -1 : 1;
        return {tile({0, mirrored, 0x40F}, start - direction, right, 0), tile({0, 0, 0x40F}, start + (width - 7) * direction, right, 0)};
    }
    // 02095E28. Three digits
    static Picture number(int value, bool small) {
        const auto first = uint16_t(small ? 0x620 : 0x410);
        return {{0, 0, uint16_t(first + value / 100)}, {0, 8, uint16_t(first + value % 100 / 10)}, {0, 16, uint16_t(first + value % 10)}};
    }

    // 02096064. A value that has grown as far as it can, or belongs to someone at the highest level, has a full bar.
    static constexpr bool full(uint16_t value, uint16_t limit, uint8_t level) { return limit <= value || level >= 128; }

    // 0209675C. What the panel says about the friend of each one
    enum class Friend { none, here, away };
    static Friend friendOf(bool present, bool known, bool other, bool isOther) {
        if (!present || !known) return Friend::none;
        return other && isOther ? Friend::here : Friend::away;
    }
    // 02096960. After enough time together, both are friends of each other. Not on the screens that move partners.
    static constexpr bool befriends(int screen) { return screen != 6 && screen != 7; }

    // 0209659C. Bits for the halves that stay hidden, the left one as 2. The names are written two frames after a change.
    static constexpr int hidden(bool left, bool right) { return (left ? 0 : 2) | (right ? 0 : 1); }
    static constexpr int nameDelay = 2;

    // 020961F0. Four lines for each side: the name, the species, the attack and the friend's name, as places in the
    // buffer in tiles, with the attack of a species as its row in the table
    static constexpr std::array<std::array<int, 4>, 2> lines{{{0, 12, 28, 44}, {6, 20, 36, 52}}};
    static constexpr int tileBytes = 32, bufferBytes = 3072;
    static constexpr uint32_t buffer = 0x06208020;
    static constexpr int attack(uint16_t species, unsigned element) {
        if (species < 100 || !element || species > 224) return 1;
        return firstPart(species) + int(element) + 1;
    }

    // 020966A4. The icons change one frame after the old ones are gone.
    struct Icons {
        static constexpr uint8_t none = 255;
        std::array<uint8_t, 2> species{none, none};
        // Returns what to load for a side: the species and its element's sign follow.
        std::optional<uint8_t> update(unsigned side, uint16_t now) {
            uint8_t& shown = species[side];
            if (now == shown) return {};
            if (shown != none) {
                shown = none;
                return {};
            }
            shown = uint8_t(now);
            return shown;
        }
        static constexpr std::array<uint16_t, 2> places{50, 66};
    };

    // 02096C7C and 02097170. The sprites. `value` is what they follow, by its offset in the panel's data.
    struct Sprite {
        uint32_t look;
        int16_t x, y;
        int value;
        bool operator==(const Sprite& b) const { return look == b.look && x == b.x && y == b.y && value == b.value; }
    };
    static std::vector<Sprite> sprites(int side, uint8_t level) {
        const bool right = side;
        const auto x = [&](int left, int other) { return int16_t(right ? other : left); };
        std::vector<Sprite> all;
        for (int i = 0; i < 3; ++i) {
            const auto y = int16_t(104 + 24 * i);
            const int record = 356 + 160 * i + 80 * side;  // for the bar of a value and the one behind it
            all.push_back({0x020B740C, x(16, 240), y, record + 40});
            if (level != 128) all.push_back({0x020B7400, x(16, 240), y, record});
            all.push_back({0x020B7418, x(16, 240), y, record + 40});
            all.push_back({0x020B7430, x(64, 168), int16_t(y - 8), (i == 0 ? 64 : i == 1 ? 68 : 72) + 64 * side});
        }
        all.push_back({0x020B74E0, x(48, 168), 40, 77 + 64 * side});
        all.push_back({0x020B7424, x(64, 184), 40, 77 + 64 * side});
        all.push_back({right ? 0x020B74D4u : 0x020B74A4u, x(11, 213), 20, 0});  // the icon, in palette 2 with its own tiles
        all.push_back({0x020B743C, x(90, 150), 40, 214 + 58 * side});
        all.push_back({0x020B746C, 128, 159, 348 + 4 * side});  // the friend is here
        all.push_back({0x020B746C, x(24, 216), 168, 348 + 4 * side});  // or somewhere else
        all.push_back({right ? 0x020B74B0u : 0x020B74BCu, 128, 96, 0});
        return all;
    }
    static std::vector<Sprite> lights() {
        std::vector<Sprite> all;
        for (int i = 0; i < 3; ++i) all.push_back({0x020B7448, int16_t(107 + 16 * i), 27, 337});
        for (int i = 0; i < 3; ++i) all.push_back({0x020B74ECu + 12 * unsigned(i), int16_t(104 + 16 * i), 8, 0});
        return all;
    }

    // 020972B4. The files of the screen, from the language's pack: into a slot as in 0201E56C, or to an address
    struct File {
        int number;
        uint32_t to;
    };
    static constexpr std::array<File, 11> files{{{0x58D, 2}, {0x57F, 0x06204000}, {0x59F, 0x06203800}, {0x599, 0x06200800}, {0x59A, 0x06201000},
        {0x59B, 0x06201800}, {0x59C, 0x06202000}, {0x59D, 0x06202800}, {0x59E, 0x06203000}, {0x58E, 3}, {0x580, 13}}};

private:
    static Tile tile(const Tile& shape, int x, bool right, int palette) {
        return {shape.y, uint16_t((x & 0x1FF) | (shape.x ^ (right ? mirrored : 0))), uint16_t(shape.number | palette << 12)};
    }
};

} // namespace spectrobes::incubator
