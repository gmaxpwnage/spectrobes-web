#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// Shared save fields used by field hazards and battle writeback.
struct Party {
    uint8_t equipment = 0, selectedItem = 0;
    uint16_t hp = 0;
    std::array<uint16_t, 7> members{};
    std::array<uint8_t, 35> inventory{};
};

} // namespace spectrobes
