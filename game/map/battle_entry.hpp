#pragma once

#include "transition.hpp"

namespace spectrobes::map {

// The battle overlay also needs species, stats and equipment data which
// the field never decodes. Carry those bytes forward in a private copy.
// This prepares a fresh, local battle only. Ultimate resumes use the
// existing team records instead.
inline std::optional<std::vector<uint8_t>> battleEntry(const Save& save, Target destination,
                                                       Bytes previous, uint32_t returnDescriptor) {
    const bool variant = destination == Target::battleVariant;
    if ((!variant && destination != Target::battle) || !previous.contains(0, 0x1B7D)) return {};
    std::vector<uint8_t> data(previous.data, previous.data + previous.size);
    auto put = [&](unsigned offset, uint16_t value) {
        data[offset] = uint8_t(value);
        data[offset + 1] = uint8_t(value >> 8);
    };
    put(120, save.location.flags);
    put(122, save.location.scene);
    put(124, save.location.previous);
    put(0x88A, save.transition);
    for (unsigned i = 0; i < save.encounter.slots.size(); ++i)
        put(0x1080 + 4 * i, save.encounter.slots[i]);
    put(0x109C, save.encounter.group);
    put(0x109E, save.encounter.mode);
    put(0x10A4, save.encounter.enabled);
    put(0x10A6, save.encounter.origin);
    put(0x10A8, 0);
    put(0x10AA, variant ? 1 : 0);
    put(0x10AC, uint16_t(returnDescriptor));
    put(0x10AE, uint16_t(returnDescriptor >> 16));
    put(0x10CC, 0);
    put(0x10CE, 1);
    put(0x15FC, save.party.hp);
    for (unsigned i = 1; i < save.party.members.size(); ++i) put(0x1126 + i * 64, save.party.members[i]);
    data[0x1577] = save.party.equipment;
    data[0x1579] = save.party.selectedItem;
    std::copy(save.party.inventory.begin(), save.party.inventory.end(), data.begin() + 0x1554);
    if (variant) {
        // 02011F98 counts surviving partners, then clears the counters.
        std::fill_n(data.begin() + 0x1B70, 12, 0);
        for (unsigned i = 1; i < save.party.members.size(); ++i)
            if (save.party.members[i]) ++data[0x1B70];
        data[0x1B7C] = save.encounter.variant;
    }
    return data;
}

} // namespace spectrobes::map
