// Sorting the storage itself, and characters from the network.
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/core/character_codes.hpp"
#include "../game/save/storage_order.hpp"

namespace storage_order_test {
inline void testStorageOrder() {
    using namespace spectrobes;
    using namespace storage_order;
    std::array<SpectrobeRecord, 256> storage{};
    storage[3].species = 201, storage[3].number = 9;
    storage[7].species = 102, storage[9].species = 101;
    storage[200].species = 201, storage[200].number = 4;
    sortStorage(storage, Order::family);
    assert(storage[0].species == 101 && storage[1].number == 4 && storage[2].number == 9 && storage[3].species == 102 && !storage[4].species);
    sortStorage(storage, Order::numberBackwards);
    assert(storage[0].number == 4 && storage[2].species == 102 && !storage[4].species);
    std::array<Stack, 99> fossils{};
    fossils[50] = {7, 1}, fossils[60] = {3, 2};
    sortFossils(fossils, Order::number);
    assert(fossils[0].number == 3 && fossils[1].number == 7 && !fossils[2].number);

    std::vector<character_codes::Entry> table(character_codes::places, {0, 0});
    const unsigned place = character_codes::firstPlace(0x41);
    table[place] = {0x1234, 5}, table[(place + 1) % character_codes::places] = {0x41, 6};
    uint16_t text[]{0x41, 0x42};
    character_codes::convert(table.data(), text, 2);
    assert(text[0] == 6 && text[1] == character_codes::questionMark);
}
} // namespace storage_order_test

#ifdef REFERENCE_TEST
extern "C" void storageOrderSort(int kind, int order, uint8_t* records) {
    using namespace spectrobes;
    using namespace storage_order;
    if (kind == 0) {
        std::array<Stack, 99> fossils;
        std::memcpy(fossils.data(), records, 396);
        sortFossils(fossils, Order(order));
        std::memcpy(records, fossils.data(), 396);
    } else {
        // The rest of the record goes along; its place is remembered in `value24`.
        std::array<SpectrobeRecord, 256> storage{};
        const std::vector<uint8_t> before(records, records + 256 * 64);
        for (int i = 0; i < 256; ++i) {
            std::memcpy(&storage[i].species, &before[64 * i], 2), std::memcpy(&storage[i].number, &before[64 * i + 28], 2);
            storage[i].value24 = i;
        }
        sortStorage(storage, Order(order));
        for (int i = 0; i < 256; ++i) std::memcpy(records + 64 * i, &before[64 * storage[i].value24], 64);
    }
}
extern "C" void characterCodesConvert(const void* table, uint16_t* text, int length) {
    spectrobes::character_codes::convert(static_cast<const spectrobes::character_codes::Entry*>(table), text, length);
}
#endif
