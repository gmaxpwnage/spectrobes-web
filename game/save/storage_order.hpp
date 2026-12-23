#pragma once

#include <array>
#include <cstdint>

#include "collection.hpp"
#include "../core/library_sort.hpp"

// Tidying up (resident code, 02012224): the places of the storage and of the fossils are sorted themselves, not just a
// list of them. The storage screen of the lab (overlay 6, 020AC484) asks for `family`.
namespace spectrobes::storage_order {

enum class Order { number, numberBackwards, family, familyBackwards };

struct Stack {
    uint16_t number = 0, count = 0;
};

// Empty places have number 0 and come last either way.
inline int upwards(int a, int b) { return uint16_t(a - 1) - uint16_t(b - 1); }

// 020124EC, 020124CC, 0201242C and 020123AC. The three forms of a family share the last two digits.
inline int compare(const SpectrobeRecord& a, const SpectrobeRecord& b, Order order) {
    const bool backwards = order == Order::numberBackwards || order == Order::familyBackwards;
    const auto direct = [&](int x, int y) { return backwards ? y - x : upwards(x, y); };
    if (order >= Order::family && a.species % 100 != b.species % 100) return direct(a.species % 100, b.species % 100);
    if (a.species != b.species) return direct(a.species, b.species);
    return a.number - b.number;
}

inline void sortStorage(std::array<SpectrobeRecord, 256>& storage, Order order) {
    librarySort(storage.data(), 256, [&](const auto& a, const auto& b) { return compare(a, b, order); });
}

// 02012534 and 02012524. There are only two orders for fossils.
inline void sortFossils(std::array<Stack, 99>& fossils, Order order) {
    if (order >= Order::family) return;
    librarySort(fossils.data(), 99, [&](const Stack& a, const Stack& b) {
        return order == Order::number ? upwards(a.number, b.number) : b.number - a.number;
    });
}

} // namespace spectrobes::storage_order
