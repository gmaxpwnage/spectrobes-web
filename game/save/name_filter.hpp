#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace spectrobes {

// 02022EE0. The resident validator works in game glyph indices. The actual
// list is loaded by the caller. Entries end in FFFF and FFFE ends the list.
struct NameFilter {
    static constexpr uint16_t terminator = 0xffff, endList = 0xfffe;
    const uint16_t* entries = nullptr;
    std::size_t size = 0;

    // 020230DC, 02023098, 02023014, in that order.
    static uint16_t normalize(uint16_t glyph) {
        constexpr uint16_t ranges[][2] = {
            {0x10, 0x19}, {0x21, 0x3a}, {0x41, 0x5a}, {0x61, 0x109},
            {0x12b, 0x12b}, {0x1ad, 0x1ad}, {0x1bd, 0x1bd}, {0x1e0, 0x21e}
        };
        for (const auto& range : ranges) {
            if (glyph < range[0] || glyph > range[1]) continue;
            if (glyph >= 180 && glyph <= 262) glyph -= 83;
            if ((glyph >= 33 && glyph <= 58) || (glyph >= 0x1e1 && glyph <= 0x1f2))
                glyph += 32;
            if (glyph == 0x1ad) glyph = 0x1bd;
            return glyph;
        }
        return 0;
    }

    template<std::size_t N>
    bool rejects(const std::array<uint16_t, N>& name) const {
        std::array<uint16_t, N> folded{};
        std::size_t length = 0;
        for (auto glyph : name) {
            if (glyph == terminator) break;
            if (const auto value = normalize(glyph)) folded[length++] = value;
        }
        for (std::size_t i = 0; i < size && entries[i] != endList; ++i) {
            const auto start = i;
            while (i < size && entries[i] != terminator) ++i;
            if (i == size) break;
            if (i - start != length) continue;
            std::size_t j = 0;
            while (j < length && entries[start + j] == folded[j]) ++j;
            if (j == length) return true;
        }
        return false;
    }
};

} // namespace spectrobes
