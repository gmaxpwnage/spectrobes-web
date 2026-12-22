#pragma once

#include <cassert>
#include <cstring>

#include "../game/excavation/awakened_record.hpp"

namespace collection_test {

using namespace spectrobes;
using namespace spectrobes::excavation;

inline void testCollection() {
    // A packed list fills from the front and closes the gap after a removal.
    map::Save save;
    for (int i = 0; i < 99; ++i) assert(save.addFossil({uint16_t(501 + i % 22), uint8_t(i), 0}));
    assert(!save.addFossil({501, 0, 0}));
    useFossil(save, 40);
    assert(save.fossils[39].value == 39 && save.fossils[40].value == 41 && save.fossils[98].blank());
    assert(save.addFossil({522, 7, 0}) && save.fossils[98].id == 522);

    // Numbers stay unique while the storage fills.
    Collection collection;
    SpectrobeRecord record;
    record.species = 104;
    record.color = 2;
    for (int i = 0; i < 256; ++i) assert(collection.store(record, 1800, uint16_t(i * 251)));
    assert(!collection.store(record, 1800, 5));
    assert(collection.knows(104) && !collection.knows(105));
    assert(collection.knowsColor(104, 2) && !collection.knowsColor(104, 1) && collection.knowsPart(104, 0));

    // A fossil's part goes to the grown form, and only 99 are kept.
    const auto part = CustomPart::fromFlags(1 | 2 | 1 << 2);
    assert(part.flags() == 7 && part.species(4) == 204 && part.number() == 2);
    assert(awakenedPicture(1, {}) == 1 && awakenedPicture(2, part) == 12);
    for (int i = 0; i < 120; ++i) collection.addPart(204, part.number());
    assert(collection.partCounts[3 * 6 + 3 + 2] == 99);
    collection.exchangePart(204, 0, 2);
    assert(collection.partCounts[3 * 6 + 3 + 2] == 98 && collection.partsToWear(204).size() == 2);

    uint8_t row[32]{};
    row[24] = 54, row[26] = 41;
    uint16_t counter = 999;
    const auto name = DefaultName::next({row, sizeof row}, counter);
    assert(name[0] == 54 && name[2] == '_' - 32 && name[5] == '9' - 32 && counter == 0);
}

#ifdef REFERENCE_TEST
// The collection as it lies in memory: the storage, then counts and bit sets.
struct Raw {
    SpectrobeStorage stored;
    std::array<uint8_t, 140> partCounts;
    std::array<uint32_t, 3> known, alsoKnown;
    std::array<uint32_t, 7> knownColors;
    std::array<uint32_t, 5> knownParts;
};
inline Collection load(const Raw& raw) {
    return {raw.stored, raw.partCounts, raw.known, raw.alsoKnown, raw.knownColors, raw.knownParts};
}
inline void keep(const Collection& c, Raw& raw) {
    raw = {c.stored, c.partCounts, c.known, c.alsoKnown, c.knownColors, c.knownParts};
}
extern "C" int storeSpectrobe(Raw* raw, const SpectrobeRecord* record, int secondsLeft, int timer) {
    auto collection = load(*raw);
    const bool stored = collection.store(*record, uint16_t(secondsLeft), uint16_t(timer));
    keep(collection, *raw);
    return stored;
}
extern "C" int spectrobeNumber(const Raw* raw, int timer) { return newSpectrobeNumber(raw->stored, uint16_t(timer)); }
extern "C" int collectionKnows(const Raw* raw, int kind, int species, int detail) {
    const auto collection = load(*raw);
    return kind == 0   ? collection.knows(uint16_t(species))
           : kind == 1 ? collection.knowsColor(uint16_t(species), unsigned(detail))
                       : collection.knowsPart(uint16_t(species), unsigned(detail));
}
extern "C" void addCustomPart(Raw* raw, int species, int part) {
    auto collection = load(*raw);
    collection.addPart(uint16_t(species), unsigned(part));
    keep(collection, *raw);
}
extern "C" void removeFossil(map::Save::Fossil* fossils, int place) {
    map::Save save;
    std::memcpy(save.fossils.data(), fossils, sizeof save.fossils);
    useFossil(save, std::size_t(place));
    std::memcpy(fossils, save.fossils.data(), sizeof save.fossils);
}
extern "C" int awakenedSpectrobeRecord(const map::Save::Fossil* fossil, const uint8_t* base, int color, SpectrobeRecord* out) {
    *out = awakenedRecord(*fossil, {base, 80}, uint8_t(color));
    return awakenedPicture(uint16_t(fossil->id - 500), CustomPart::fromFlags(fossil->flags));
}
extern "C" int defaultName(const uint8_t* row, int counter, uint16_t* out) {
    auto next = uint16_t(counter);
    const auto name = DefaultName::next({row, 32}, next);
    std::memcpy(out, name.data(), sizeof name);
    return next;
}
extern "C" int finishAwakeningOf(Raw* raw, const SpectrobeRecord* record, int flags, int secondsLeft, int timer) {
    auto collection = load(*raw);
    map::Save save;
    finishAwakening(save, collection, *record, CustomPart::fromFlags(uint8_t(flags)), uint16_t(secondsLeft), uint16_t(timer));
    keep(collection, *raw);
    return save.flag(626);
}
#endif

} // namespace collection_test
