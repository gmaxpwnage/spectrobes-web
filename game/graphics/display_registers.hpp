#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// The display registers that the game keeps for one screen (02089C10 upper, 02089C80 lower).
struct ScreenRegisters {
    uint32_t control = 0;                 // +0
    std::array<uint16_t, 4> layers{};     // +8
    std::array<uint16_t, 8> offsets{};    // +0x10: x and y of each layer
    uint16_t blend = 0, blendAlpha = 0;   // +0x50, +0x52
    uint16_t blendLight = 0;              // +0x54: how far the first layers go to white or black
    uint16_t brightness = 0;              // +0x6C
    // Layers 2 and 3 in the modes that turn them, from +0x20 and +0x30: how far the picture goes on for a pixel to the
    // right and one down, and where it begins, all in 1/256.
    struct Turn {
        int16_t xx = 256, xy = 0, yx = 0, yy = 256;
        int32_t x = 0, y = 0;
    };
    std::array<Turn, 2> turns{};
};

} // namespace spectrobes
