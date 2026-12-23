#pragma once

#include "../core/resources.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace spectrobes {

// Shared save fields used by field hazards and battle writeback.
struct Party {
    uint8_t equipment = 0, selectedItem = 0;
    uint16_t hp = 0;
    std::array<uint16_t, 7> members{};
    std::array<uint8_t, 35> inventory{};

    static std::optional<Party> decode(Bytes save) {
        if (!save.contains(0, 0x15FE)) return {};
        Party party;
        party.hp = save.half(0x15FC);
        party.equipment = save.data[0x1577];
        party.selectedItem = save.data[0x1579];
        for (unsigned i = 1; i < party.members.size(); ++i)
            party.members[i] = save.half(0x1166 + 64*(i-1));
        std::copy_n(save.data+0x1554, party.inventory.size(), party.inventory.begin());
        return party;
    }
};

} // namespace spectrobes
