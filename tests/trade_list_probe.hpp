#pragma once

#include <cassert>
#include <cstring>
#include "../game/trade_list.hpp"

namespace trade_list_test {
using List = spectrobes::TradeList;
inline void testTradeList() {
    spectrobes::Collection collection{};
    std::array<spectrobes::map::Save::Fossil, 99> fossils{};
    collection.stored[0].species = 202;
    collection.stored[1].species = 101;
    collection.stored[2].species = 1;
    collection.stored[2].location = 8;
    List list(List::Category::spectrobes);
    list.fill(&collection, fossils, {}, {});
    assert(list.entries.size() == 2);
    list.sort(List::Order::family);
    assert(list.entries[0].source == 1);
    list.sort(List::Order::level);
    assert(list.entries[0].source == 1);
}

#ifdef REFERENCE_TEST
extern "C" __declspec(dllexport) int tradeList(int category, const uint8_t* stored, const uint8_t* parts,
                                               const uint8_t* fossilData, const uint8_t* species, int size,
                                               const uint8_t* partRows, const int* orders, int count, int* out) {
    List list{List::Category(category)};
    spectrobes::Collection collection{};
    if (stored) std::memcpy(collection.stored.data(), stored, sizeof(collection.stored));
    std::copy_n(parts, 138, collection.partCounts.begin());
    std::array<spectrobes::map::Save::Fossil, 99> fossils{};
    std::memcpy(fossils.data(), fossilData, sizeof(fossils));
    list.fill(&collection, fossils, {species, size_t(size)}, {partRows, 54*138});
    for (int pass = 0; pass <= count; ++pass) {
        if (pass) list.sort(List::Order(orders[pass-1]));
        for (const auto& entry : list.entries) {
            *out++ = entry.species;
            *out++ = entry.element;
            *out++ = entry.color;
            *out++ = entry.quantity;
            *out++ = category == 2 ? entry.quality : entry.source;
            *out++ = entry.rank;
            *out++ = category == 2 ? entry.source : 0;
        }
    }
    return int(list.entries.size());
}
#endif
} // namespace trade_list_test
