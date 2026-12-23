#pragma once

#include "../core/library_sort.hpp"
#include "link_record.hpp"

namespace spectrobes {

// 020B4408 with 020B44CC: the guests are ranked again, by whether they
// started, whether they reported, their score and their last seed.
inline void rankGuests(LinkRecord& record) {
    const int count = int(std::bitset<16>(record.members & ~1u).count());
    if (count < 2) return;
    const auto key = [&](int8_t index) {
        const auto& entrant = record.entrants[index];
        const uint16_t mask = uint16_t(1u << entrant.slot);
        return entrant.seed + entrant.counters[0] * 32 + (record.reported & mask ? 512 : 0) +
               (record.startMembers & mask ? 1024 : 0);
    };
    librarySort(record.guestOrder.data(), count, [&](int8_t a, int8_t b) { return key(b) - key(a); });
    for (int i = 0; i < count; ++i) record.entrants[record.guestOrder[i]].seed = uint16_t(count - i);
}

} // namespace spectrobes
