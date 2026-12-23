#pragma once

#include "../save/collection.hpp"
#include "../incubator/custom_part.hpp"
#include "../map/transition.hpp"
#include "../core/resources.hpp"

// How a fossil becomes a Spectrobe in the storage (ASUE, ARM9 overlay 5).
namespace spectrobes::excavation {

// 020A55D0. The better the fossil was cleaned, the larger the bonuses. `base`
// is the species' 80-byte row of the localized pack's file 0x7D2.
inline SpectrobeRecord awakenedRecord(const map::Save::Fossil& fossil, Bytes base, uint8_t color) {
    auto bonus = [&](unsigned offset) { return uint16_t(base.half(offset) * fossil.value / 100); };
    SpectrobeRecord record;
    record.species = base.half(0);
    record.hp = record.maxHp = base.half(26);
    record.hpPoints = bonus(32);
    record.attack = base.half(34);
    record.attackPoints = bonus(40);
    record.defense = base.half(42);
    record.defensePoints = bonus(48);
    record.color = color;
    record.level = 1;
    record.flags = 1;
    return record;
}

// 020A55D0. The picture of the fossil's content: six for each species, where
// the first is the Spectrobe alone and the others show a custom part.
inline uint16_t awakenedPicture(uint16_t child, CustomPart part) {
    const int shown = part.present ? part.evolved * 3 + part.index + 1 : 0;
    return uint16_t((child - 1) * 6 + 1 + shown);
}

// 020A5440. A new Spectrobe is called after two letters of the fossil's row
// and a running number, such as "VI_012". Characters are ASCII minus 32.
struct DefaultName {
    static constexpr uint16_t underscore = '_' - 32, zero = '0' - 32;
    static constexpr unsigned lettersOffset = 24, length = 6;

    static std::array<uint16_t, length + 1> next(Bytes fossilRow, uint16_t& counter) { // save+0x1474
        auto digit = [&](unsigned unit) { return uint16_t(zero + counter / unit % 10); };
        const std::array<uint16_t, length + 1> name{
            fossilRow.half(lettersOffset), fossilRow.half(lettersOffset + 2), underscore,
            digit(100), digit(10), digit(1), SpectrobeRecord::nameEnd};
        if (++counter > 999) counter = 0;
        return name;
    }
};

// 020A55A0 takes the fossil out of the list as soon as the machine opens it.
inline void useFossil(map::Save& save, std::size_t place) {
    removeRecord(save.fossils, place, [](const map::Save::Fossil& f) { return f.blank(); });
}

// 020AA660, after the player has confirmed the name. The check before the
// scene made sure that there is a free place.
inline void finishAwakening(map::Save& save, Collection& collection, const SpectrobeRecord& record,
                            CustomPart part, uint16_t secondsLeft, uint16_t timer) {
    collection.store(record, secondsLeft, timer);
    if (part.present) {
        const auto wearer = part.species(record.species);
        collection.addPart(wearer, part.number());
        collection.addKnownPart(wearer, part.number());
    }
    save.setFlag(626, true);
}

} // namespace spectrobes::excavation
