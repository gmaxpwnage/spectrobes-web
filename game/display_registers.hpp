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
};

} // namespace spectrobes
