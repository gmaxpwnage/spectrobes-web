#pragma once

#include "../incubator/custom_part.hpp"
#include "transition.hpp"
#include <array>
#include <optional>

namespace spectrobes::map {

// Field scripts name items with a 16-bit code. The top nibble picks the
// store and the low 12 bits the item:
//   0  battle items, inventory entry code - 47 at save+0x1554 (02013AC0)
//   1  counters, entry id - 1 at save+0x1504
//   2  fossils, the 99 records at save+0x12E8
//   3  the 64-bit set at save+0x154C, which also marks shop stock

// 020C26F4, command 30. Battle items have no limit and counters stop at
// 128. Kind 2 adds a fossil whose flags come from the low bits of the
// extra argument. Kind 3 sets bit id.
inline bool giveItem(Save& save, unsigned code, unsigned extra) {
    const unsigned kind = code >> 12, id = code & 0xFFF;
    switch (kind) {
    case 0: {
        const unsigned index = code - 47;
        if (index >= save.party.inventory.size()) return false;
        ++save.party.inventory[index];
        return true;
    }
    case 1:
        if (id < 1 || id > save.itemCounts.size()) return false;
        if (save.itemCounts[id - 1] < 128) ++save.itemCounts[id - 1];
        return true;
    case 2: {
        // The upper four flag bits come from uninitialised stack in the
        // original. They are zero here.
        const unsigned part = extra & 3;
        save.addFossil({uint16_t(id), 0, CustomPart{part != 0, false, uint8_t(part - 1)}.flags()});
        return true;
    }
    case 3:
        if (id >= 64) return false;
        save.unlocked[id / 32] |= 1u << (id % 32);
        return true;
    default:
        return false;
    }
}

// 020C25B4, command 40. Battle items are taken if any are left. Kind 1
// counts must be nonzero, or the original halts. Kind 2 compacts the
// fossil list through 02012930 and is unused by the scripts. Other kinds
// halt.
inline bool takeItem(Save& save, unsigned code) {
    const unsigned kind = code >> 12, id = code & 0xFFF;
    if (kind == 0) {
        const unsigned index = code - 47;
        if (index >= save.party.inventory.size()) return false;
        if (save.party.inventory[index]) --save.party.inventory[index];
        return true;
    }
    if (kind == 1 && id >= 1 && id <= save.itemCounts.size() && save.itemCounts[id - 1]) {
        --save.itemCounts[id - 1];
        return true;
    }
    return false;
}

// 020C2F24 and 020C2DCC, commands 22 and 23. Kinds 2 and 3 compare the
// whole code, store nibble included: against fossil ids, which never
// reach 0x2000, and against each word of the set rather than one bit.
inline std::optional<bool> holds(const Save& save, unsigned code) {
    const unsigned kind = code >> 12, id = code & 0xFFF;
    switch (kind) {
    case 0: {
        const unsigned index = code - 47;
        if (index >= save.party.inventory.size()) return {};
        return save.party.inventory[index] != 0;
    }
    case 1:
        if (id < 1 || id > save.itemCounts.size()) return {};
        return save.itemCounts[id - 1] != 0;
    case 2:
        for (const auto& fossil : save.fossils)
            if (fossil.id == code) return true;
        return false;
    case 3:
        return save.unlocked[0] == code || save.unlocked[1] == code;
    default:
        return {};
    }
}

// 020C2AEC, command 29, counts records free for new fossils. The top four
// flag bits are ignored.
inline unsigned vacantFossils(const Save& save) {
    unsigned count = 0;
    for (const auto& fossil : save.fossils)
        count += !fossil.id && !fossil.value && !(fossil.flags & 15);
    return count;
}

// 02011EB0. The shop offers four lists of parts. Events 191 and 227 each
// raise the tier.
inline const std::array<std::array<uint8_t, 15>, 4>& shopStock(const Save& save) {
    static constexpr std::array<std::array<std::array<uint8_t, 15>, 4>, 3> tiers{{
        {{{2, 3, 4}, {12, 13, 14}, {22, 23, 24}, {32, 33, 34}}},
        {{{2, 3, 4, 5, 6, 7}, {12, 13, 14, 15, 16, 17}, {22, 23, 24, 25, 26, 27},
          {32, 33, 34, 35, 36, 37, 38, 39, 40}}},
        {{{2, 3, 4, 5, 6, 7, 8, 9, 10}, {12, 13, 14, 15, 16, 17, 18, 19, 20},
          {22, 23, 24, 25, 26, 27, 28, 29, 30},
          {32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46}}},
    }};
    return tiers[save.flag(191) + save.flag(227)];
}

// 020C2C7C, command 27, tests one of five conditions (020CDD88).
//   0, 1, 4  bytes at save+0x58, +0x59 and +0x5C
//   2        every part on sale is marked in the set at save+0x154C, bit id - 1
//   3        the inventory holds battle items 62-66 (02011E48)
inline std::optional<bool> condition(const Save& save, unsigned index) {
    switch (index) {
    case 0:
        return save.milestones[0] != 0;
    case 1:
        return save.milestones[1] != 0;
    case 2:
        for (const auto& list : shopStock(save))
            for (auto id : list) {
                if (!id) break;
                if (!(save.unlocked[(id - 1) / 32] & (1u << ((id - 1) % 32)))) return false;
            }
        return true;
    case 3:
        for (unsigned code = 62; code <= 66; ++code)
            if (!save.party.inventory[code - 47]) return false;
        return true;
    case 4:
        return save.milestones[4] != 0;
    default:
        return {};
    }
}

} // namespace spectrobes::map
