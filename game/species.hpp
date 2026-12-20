#pragma once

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

} // namespace spectrobes
