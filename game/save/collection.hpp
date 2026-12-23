#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../core/packed_list.hpp"
#include "species.hpp"

// The player's Spectrobes and the lists of what they have seen.
namespace spectrobes {

// 64 bytes in the save, the same for the party, the storage and the incubator.
struct SpectrobeRecord {
    static constexpr uint16_t nameEnd = 0xFFFF;

    // Each trait grows by one step for every so many points, see incubator/feeding.hpp.
    uint16_t species = 0, hp = 0, maxHp = 0, hpPoints = 0;
    uint16_t attack = 0, attackPoints = 0, defense = 0, defensePoints = 0;
    uint8_t color = 0, level = 0;
    uint8_t flags = 0; // Bit 0 is set on storing. Bits 1 and 2 hold the custom part, bit 3 the place in a chamber.
    uint8_t location = 0; // 8 to 11 are the chambers of the incubator.
    uint32_t secondsLeft = 0; // Until it can evolve. Starts at +54 of the species table.
    uint32_t value24 = 0;
    uint16_t number = 0; // Tells apart Spectrobes of the same kind.
    uint16_t friendNumber = 0; // The number of the one it got to know in the incubator.
    std::array<uint16_t, 16> name{nameEnd};

    uint8_t part() const { return flags >> 1 & 3; }

    // 02013970
    bool blank() const { return *this == SpectrobeRecord{}; }
    bool operator==(const SpectrobeRecord& o) const {
        return species == o.species && hp == o.hp && maxHp == o.maxHp && hpPoints == o.hpPoints &&
               attack == o.attack && attackPoints == o.attackPoints && defense == o.defense &&
               defensePoints == o.defensePoints && color == o.color && level == o.level && flags == o.flags &&
               location == o.location && secondsLeft == o.secondsLeft && value24 == o.value24 && number == o.number &&
               friendNumber == o.friendNumber && name == o.name;
    }
};
static_assert(sizeof(SpectrobeRecord) == 64);

using SpectrobeStorage = std::array<SpectrobeRecord, 256>;

// 02012A20. A random number that no stored Spectrobe has. `timer` is the
// hardware timer, the only source of randomness.
//
// The binary search over the sorted numbers stops before it compares its last
// position and never looks at positions 1 to 7 and 249 to 254. A number can
// therefore be given out twice, though rarely.
inline uint16_t newSpectrobeNumber(const SpectrobeStorage& storage, uint16_t timer) {
    constexpr int count = int(std::tuple_size_v<SpectrobeStorage>);
    const uint64_t state = timer * 0x5D588B656C078965u + 0x269EC3u;
    auto number = uint16_t((state >> 32) * 0xFFFF >> 32);
    if (!number) number = 1;

    std::array<uint16_t, count> used;
    for (int i = 0; i < count; ++i) used[i] = storage[i].number;
    std::sort(used.begin(), used.end());
    if (number < used.front() || number > used.back()) return number;

    // From a number in use, count on in one direction past its neighbors.
    auto scan = [&](int from, int direction) {
        const int places = direction > 0 ? count - from : from;
        for (int i = 1; i < places; ++i) {
            number = uint16_t(number + direction);
            if (number != used[from + i * direction]) return true;
        }
        number = uint16_t(number + direction);
        return false;
    };
    int place = number == used.front() ? 0 : count - 1;
    int direction = place ? 1 : -1; // The direction of the last step.
    int step = place ? 127 : 255;
    if (place && number != used.back()) {
        place -= step;
        step /= 2;
    }
    for (; step; step /= 2) {
        if (used[place] == number) {
            if (scan(place, -direction)) return number;
            number = used[place];
            return scan(place, direction) ? number : 0;
        }
        direction = used[place] < number ? 1 : -1;
        place += step * direction;
    }
    return number;
}

struct Collection {
    static constexpr uint8_t maximumParts = 99;

    SpectrobeStorage stored{};
    std::array<uint8_t, 140> partCounts{};  // save+0x1478, by form and part
    std::array<uint32_t, 3> known{};        // save+0x157C, by species
    std::array<uint32_t, 3> alsoKnown{};    // save+0x1588, set with `known`; no reader found
    std::array<uint32_t, 7> knownColors{};  // save+0x1604, three for each species
    std::array<uint32_t, 5> knownParts{};   // save+0x1620, three for each grown form

    // 02013BAC, 02013CD0, 02013C2C
    bool knows(uint16_t species) const {
        const auto row = speciesRow(2, species);
        return row && test(known, *row);
    }
    bool knowsColor(uint16_t species, unsigned color) const {
        const auto row = speciesRow(2, species);
        return row && test(knownColors, *row * 3 + color);
    }
    bool knowsPart(uint16_t species, unsigned part) const {
        const auto row = grownRow(species);
        return row && test(knownParts, *row * 3 + part);
    }

    // 02013BE8 with 02013B30, 02013D1C, 02013C7C. Children have no parts.
    void addSpecies(uint16_t species) {
        if (const auto row = speciesRow(2, species)) set(known, *row), set(alsoKnown, *row);
    }
    void addColor(uint16_t species, unsigned color) {
        if (const auto row = speciesRow(2, species)) set(knownColors, *row * 3 + color);
    }
    void addKnownPart(uint16_t species, unsigned part) {
        if (const auto row = grownRow(species)) set(knownParts, *row * 3 + part);
    }

    // 0201269C. The counts alternate between the adult and the evolved form.
    void addPart(uint16_t species, unsigned part) {
        auto* count = partCount(species, part);
        if (count && *count < maximumParts) ++*count;
    }
    // 020125E8
    void takePart(uint16_t species, unsigned part) {
        auto* count = partCount(species, part);
        if (count && *count) --*count;
    }
    // 020AA3DC in overlay 2. The parts that a grown Spectrobe can change to.
    std::vector<uint8_t> partsToWear(uint16_t species) {
        std::vector<uint8_t> parts;
        for (uint8_t part = 0; part < 3; ++part)
            if (const auto* count = partCount(species, part); count && *count) parts.push_back(part);
        return parts;
    }
    // 020A9B38. The old part goes back to the others.
    void exchangePart(uint16_t species, unsigned worn, unsigned wanted) {
        addPart(species, worn);
        takePart(species, wanted);
    }

    // 020127E8. `secondsLeft` comes from the species table. Returns false without
    // a free place.
    bool store(SpectrobeRecord record, uint16_t secondsLeft, uint16_t timer) {
        const auto place = freePlace(stored, [](const SpectrobeRecord& r) { return r.blank(); });
        if (!place) return false;
        record.secondsLeft = secondsLeft;
        record.flags |= 1;
        record.number = newSpectrobeNumber(stored, timer);
        record.friendNumber = 0;
        if (!knows(record.species)) addSpecies(record.species);
        addColor(record.species, record.color);
        addKnownPart(record.species, record.part());
        stored[*place] = record;
        return true;
    }

private:
    uint8_t* partCount(uint16_t species, unsigned part) {
        if (species < 101) return nullptr;
        const unsigned place = species < 223 ? (species % 100 - 1) * 6 + (species / 100 - 1) * 3 + part
                                             : 132 + (species - 223) * 3 + part;
        return place < partCounts.size() ? &partCounts[place] : nullptr;
    }
    static constexpr unsigned children = 22;

    static std::optional<unsigned> grownRow(uint16_t species) {
        const auto row = species < 101 ? std::nullopt : speciesRow(2, species);
        return row ? std::optional(*row - children) : row;
    }
    template<class Bits>
    static bool test(const Bits& bits, unsigned bit) {
        return bit / 32 < bits.size() && (bits[bit / 32] >> bit % 32 & 1);
    }
    template<class Bits>
    static void set(Bits& bits, unsigned bit) {
        if (bit / 32 < bits.size()) bits[bit / 32] |= 1u << bit % 32;
    }
};

} // namespace spectrobes
