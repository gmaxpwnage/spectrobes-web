#pragma once

#include <cstdint>

namespace spectrobes {

// ARM9 02007A88. The shifted product is truncated before adding the
// original seed. Only the carry of that final addition enters the mix.
struct Random {
    uint16_t seed;
    uint16_t mix;

    uint16_t below(uint16_t limit) {
        const unsigned sum = seed + uint16_t(seed << 2);
        const unsigned doubled = 2u * mix + (sum >> 16);
        mix = uint16_t(seed + doubled + (doubled >> 16));
        seed = uint16_t(sum);
        return uint16_t((uint32_t(mix) * limit) >> 16);
    }
};

} // namespace spectrobes
