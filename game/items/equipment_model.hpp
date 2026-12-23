#pragma once

#include <array>
#include "../core/resources.hpp"

namespace spectrobes {

// Overlay 7, 020A6EC8, 020A6E24, 020A6D90 and 020A6CFC. Four lookups on
// the same 80-byte item row supply a model, texture and four animation tracks.
// The three weapon/guard tables have three entries each. Armor instead shares
// one body and changes its texture for the four variants.
struct EquipmentModel {
    uint16_t model = 0, texture = 0;
    std::array<uint16_t, 4> tracks{};
    std::array<int16_t, 4> start{};

    static EquipmentModel fromItem(Bytes item) {
        const auto flags = item.word(76);
        const unsigned variant = flags >> 18 & 3;
        for (unsigned group = 0; group < 3; ++group) {
            if (!(flags & (1u << (9 + group)))) continue;
            if (variant >= 3) return {};
            const auto number = group * 3 + variant;
            return {uint16_t(2181 + number), uint16_t(2165 + number), {2159}, {3, -1, -1, -1}};
        }
        if (flags & (1u << 12)) return {2180, uint16_t(2161 + variant), {2158}, {3, -1, -1, -1}};
        return {};
    }
};

} // namespace spectrobes
