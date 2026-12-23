#pragma once

#include <cstdint>
#include <optional>

namespace spectrobes {

// 02022DE8 and 02022C2C. Species numbers are grouped by hundreds, while
// each family uses a dense row in the resident model pointer tables at
// 020837F4 (kind 2, Spectrobes) and 020836E8 (kind 3, enemies).
inline std::optional<unsigned> speciesRow(unsigned kind, unsigned species) {
    if (!species) return {};
    if (kind == 2) {
        const unsigned base = species < 101 ? 1 : species < 201 ? 79 : species < 301 ? 157 : 232;
        if (species - base < 69) return species - base;
    }
    if (kind == 3) {
        const unsigned index = species < 101 ? species-1 : 45 + species%100 + 3*(species/100-1);
        if (index < 67) return index;
    }
    return {};
}

// 02022DE8. The row of a Spectrobe in the species table, where the special
// forms from 301 on follow. An empty species shares the row of 301. Each
// hundred is only offset, not bounded, so species 80 reads row 79.
inline unsigned speciesTableRow(unsigned species) {
    if (!species) return 69;
    const unsigned base = species < 101 ? 1 : species < 201 ? 79 : species < 301 ? 157 : 232;
    return (species - base) & 0xFFFF;
}

// 02012558. The first of the custom parts of a Spectrobe: three for each grown form, two grown forms for each family,
// and three for each of the last species, which have one form only. Only the low byte is kept.
inline constexpr uint8_t firstPart(unsigned species) {
    if (species < 100) return 0;
    if (species >= 223) return uint8_t(132 + (species - 223) * 3);
    return uint8_t((species % 100 - 1) * 6 + (species / 100 - 1) * 3);
}

} // namespace spectrobes
