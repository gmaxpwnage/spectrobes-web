// What the save holds when a new game begins (ASUE, overlay 6, 020A3E5C and 020A443C),
// and before that, when the console is turned on (resident code, 020133AC).
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <iterator>

#include "collection.hpp"

namespace spectrobes {

struct NewGame {
    using Name = std::array<uint16_t, 7>;  // the text data at 020CC720 and 020CC740
    using Names = std::array<Name, 2>;
    using Image = std::array<uint8_t, 0x1C20>;  // the save in memory; the rest of it is left alone

    static constexpr uint16_t firstEvent = 152, firstRoom = 0x100, firstField = 0x2100;
    static constexpr uint8_t armor = 31;
    static constexpr uint32_t secondsLeft = 1800;

    // 020A46B0. The two grown Spectrobes that the player begins with. The original leaves `value24` as it was on
    // the stack.
    static std::array<SpectrobeRecord, 2> partners(const Names& names) {
        std::array<SpectrobeRecord, 2> result;
        const auto make = [&](unsigned i, uint16_t species, uint16_t hp, uint16_t attack, uint16_t defense,
                              uint8_t level, uint8_t location) {
            auto& r = result[i];
            r.species = species, r.hp = r.maxHp = hp;
            r.attack = attack, r.defense = defense;
            r.level = level, r.location = location;
            r.secondsLeft = secondsLeft;
            r.number = uint16_t(i + 1);
            r.name.fill(SpectrobeRecord::nameEnd);
            std::copy(names[i].begin(), names[i].end(), r.name.begin());
        };
        make(0, 104, 140, 155, 95, 10, 2);
        make(1, 112, 120, 125, 101, 8, 3);
        return result;
    }

    // `health` is the halfword at +64 of the armor's record in file 0x7CB.
    static void start(Image& save, const Names& names, uint16_t health) {
        const auto clear = [&](unsigned from, unsigned to, uint8_t value = 0) {
            std::memset(save.data() + from, value, to - from);
        };
        const auto half = [&](unsigned at, uint32_t value) {
            save[at] = uint8_t(value), save[at + 1] = uint8_t(value >> 8);
        };
        const auto word = [&](unsigned at, uint32_t value) { half(at, value), half(at + 2, value >> 16); };
        const auto flag = [&](unsigned at, unsigned bit) { save[at + bit / 8] |= uint8_t(1 << bit % 8); };

        // The story: only the flag of the first event is set.
        clear(0x4, 0x5D);
        half(0x4, firstEvent);
        flag(0x8, firstEvent);
        // Where the player is
        half(0x78, firstRoom);
        half(0x7C, save[0x7A] | save[0x7B] << 8);
        half(0x7A, 0);         // the scene before, which was kept in the next halfword
        word(0x80, 65);        // the entrance
        word(0xB4, UINT32_MAX);
        half(0x874, firstField);
        clear(0x878, 0x87C);

        half(0x10EE, 0);       // experience of the digs
        half(0x10F4, 0x100);   // options
        half(0x10F6, 6);
        clear(0x1118, 0x1120, 0xFF);

        // The party: seven places, of which the second and the third are taken
        const auto both = partners(names);
        for (unsigned i = 0; i < 7; ++i) {
            const auto record = i == 1 || i == 2 ? both[i - 1] : SpectrobeRecord{};
            const auto at = 0x1124 + 64 * i;
            const uint16_t values[] = {record.species, record.hp, record.maxHp, record.hpPoints, record.attack,
                                       record.attackPoints, record.defense, record.defensePoints};
            clear(at, at + 64);
            for (unsigned j = 0; j < std::size(values); ++j) half(at + 2 * j, values[j]);
            save[at + 16] = record.color, save[at + 17] = record.level;
            save[at + 18] = record.flags, save[at + 19] = record.location;
            word(at + 20, record.secondsLeft);
            half(at + 28, record.number), half(at + 30, record.friendNumber);
            for (unsigned j = 0; j < record.name.size(); ++j) half(at + 32 + 2 * j, record.name[j]);
        }
        clear(0x12E4, 0x1476);  // money and the 99 fossils
        clear(0x1478, 0x1502);  // custom parts
        clear(0x1504, 0x1572);  // items, minerals and equipment
        flag(0x154C, 1 - 1);
        flag(0x154C, armor - 1);
        clear(0x1574, 0x157A);  // what the player wears
        save[0x1574] = 1, save[0x1577] = armor;

        // 02013BE8 and its relatives. The species of the two are known, with one color and one part each.
        Collection known;
        for (const auto& record : both) {
            known.addSpecies(record.species);
            known.addColor(record.species, 0);
            known.addKnownPart(record.species, 0);
        }
        const auto set = [&](unsigned at, const auto& bits) {
            for (unsigned i = 0; i < bits.size(); ++i) word(at + 4 * i, bits[i]);
        };
        set(0x157C, known.known);
        clear(0x1588, 0x1594);  // `alsoKnown`, cleared again after it was set
        clear(0x1598, 0x15CC);
        clear(0x15CC, 0x15FC, 0xFF);
        half(0x15FC, health + 100u), half(0x15FE, health + 100u);
        word(0x1600, 0x3FFFFF);
        set(0x1604, known.knownColors);
        set(0x1620, known.knownParts);
        save[0x1638] = 0;

        // 02011F98 counts the partners at hand, 02011AB0 resets the link play.
        clear(0x1B70, 0x1B7C);
        save[0x1B70] = 2;
        clear(0x1B7D, 0x1BA0);
        half(0x1C04, 0);
        clear(0x1C08, 0x1C20);
        word(0x1C14, 5);
        word(0x1C18, 1);
    }

    // 020133AC and 020135F4. The game starts with three Spectrobes that the developers used; the title screen replaces
    // them with a new or a loaded game. `name` is their text at 0206E938 ("3TOBRA"), whose last letter counts up.
    // The places 3 to 5 of the party and the lists of known colors and parts are not cleared. The original also leaves
    // what was on the stack in the ends of the names and in unused bits.
    static void powerOn(Image& save, const Name& name) {
        const auto clear = [&](unsigned from, unsigned to, uint8_t value = 0) { std::memset(save.data() + from, value, to - from); };
        const auto half = [&](unsigned at, uint32_t value) { save[at] = uint8_t(value), save[at + 1] = uint8_t(value >> 8); };
        const auto flag = [&](unsigned at, unsigned bit) { save[at + bit / 8] |= uint8_t(1 << bit % 8); };
        half(0x1110, 1003), half(0x1112, 1003);
        clear(0x1114, 0x1124);
        half(0x1636, 0), save[0x1638] = 0;
        // species, hp, most hp and its points, attack and its points, defense and its points, level, number, friend
        constexpr uint16_t values[3][11]{
            {4, 123, 150, 5, 13, 3, 12, 2, 10, 123, 0}, {104, 200, 200, 0, 100, 0, 100, 0, 1, 1, 123}, {112, 200, 200, 0, 100, 0, 100, 0, 1, 1, 1}};
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned at = 0x1124 + 64 * i;
            clear(at, at + 64);
            for (unsigned j = 0; j < 8; ++j) half(at + 2 * j, values[i][j]);
            save[at + 17] = uint8_t(values[i][8]), save[at + 18] = i > 0, save[at + 19] = uint8_t(i + 1);
            half(at + 28, values[i][9]), half(at + 30, values[i][10]);
            for (unsigned j = 0; j < name.size(); ++j) half(at + 32 + 2 * j, name[j] + (j == 5 ? i : 0));
        }
        clear(0x12A4, 0x1476);  // the last place of the party, money and the fossils
        half(0x12A4 + 32, 0xFFFF);
        clear(0x1478, 0x1504);  // custom parts
        clear(0x1504, 0x1594);  // items, equipment and known species
        flag(0x154C, 0), flag(0x154C, armor - 1);
        save[0x1574] = 1, save[0x1577] = armor;
        clear(0x1594, 0x15CC), clear(0x15CC, 0x15FC, 0xFF);
        half(0x15FC, 100), half(0x15FE, 100);
        half(0x1600, 0xFFFF), half(0x1602, 0x3F);
        // Unlike in a new game, both count as known in `alsoKnown` too.
        for (const uint16_t species : {104, 112}) {
            const unsigned row = *speciesRow(2, species), grown = row - 22;
            flag(0x157C, row), flag(0x1588, row);
            flag(0x1604, 3 * row), flag(0x1620, 3 * grown);
        }
    }

    // 020A443C. The storage on the card gets the same two. `timer` is read once for each.
    template <class Timer>
    static void store(Collection& collection, const Names& names, Timer&& timer) {
        collection.stored.fill({});
        for (const auto& record : partners(names)) collection.store(record, secondsLeft, uint16_t(timer()));
    }
};

} // namespace spectrobes
