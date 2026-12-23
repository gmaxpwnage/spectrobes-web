#pragma once

#include <cstdint>

namespace spectrobes {

// DS brightness shadows retain the mode bits. The title and excavation
// tasks both pop one tick after the last screen reaches the target.
inline uint16_t stepBrightness(uint16_t value, unsigned target) {
    int level = value & 31;
    if (unsigned(level) != target) level += target ? 1 : -1;
    return uint16_t((value & 0xc000) | level);
}

inline bool fadeScreens(uint16_t& top, uint16_t& bottom, unsigned target) {
    const bool done = (top & 31) == target && (bottom & 31) == target;
    top = stepBrightness(top, target);
    bottom = stepBrightness(bottom, target);
    return done;
}

} // namespace spectrobes
