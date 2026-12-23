#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "../incubator/custom_part.hpp"
#include "../map/find_code.hpp"
#include "../map/transition.hpp"
#include "meters.hpp"
#include "operations.hpp"

// What happens after a dig: the find is shown, stored and turned into
// experience (ASUE, ARM9 overlay 5).
namespace spectrobes::excavation {

// The result appears as rows that slide in from the right, one page each. A
// fossil is described first. Everything ends with the experience summary.
struct ResultScreen {
    static constexpr unsigned pageTicks = 18, slidePerTick = 16;
    static constexpr unsigned findPages = 9, summaryPages = 6;

    uint16_t page = 0, ticks = 0;
    uint16_t level = 0;
    uint16_t experience = 0; // The total at save+0x10EE.

    // How many pixels the title and the three rows have moved left.
    std::array<int, 4> slid{};

    void startRows() { slid[1] = slid[2] = slid[3] = 0; }

    // 0209FED4. The rows wait on page 5 and then leave one by one.
    template<class Run>
    void showFind(bool confirmed, Run& run) {
        if (page >= 1 && page <= 4) slideIn(page - 1, run);
        if (page >= 6 && page <= 8) slid[page - 5] += slidePerTick;
        if (page == 5) {
            --ticks;
            if (confirmed) ++page;
        }
        turnPage(findPages);
    }

    // 0209FBAC. The rows show the experience earned, the new total and the
    // level. The find is stored with the first row.
    template<class Run>
    void showSummary(Run& run) {
        if (page >= 1 && page <= 4) slideIn(page - 1, run);
        if (page == 2 && ticks == pageTicks - 1) run(Operation::storeFind);
        if (page == 5 && ticks == pageTicks / 2) {
            const auto reached = uint16_t(excavationLevel(experience));
            if (reached != level) {
                level = reached;
                run(Operation::levelUp);
            }
        }
        turnPage(summaryPages);
    }

private:
    template<class Run>
    void slideIn(unsigned row, Run& run) {
        slid[row] += slidePerTick;
        if (ticks == pageTicks - 1) run(Operation::slideSound);
    }

    void turnPage(unsigned last) {
        if (++ticks < pageTicks) return;
        ticks = 0;
        page = uint16_t(std::min(page + 1u, last));
    }
};

// 0209E768. Numbers have five digits. Leading zeros are hidden, and a plus
// sign stands before the first digit shown.
struct NumberRow {
    static constexpr int hidden = -64;

    std::array<uint8_t, 5> digits{};
    std::array<int, 5> positions{};
    int plusSign = 0;

    explicit NumberRow(uint16_t value) {
        for (int i = 4; i >= 0; --i, value /= 10) digits[i] = uint8_t(value % 10);
        int zeros = 0;
        while (zeros < 4 && !digits[zeros]) ++zeros;
        for (int i = 0; i < 5; ++i) positions[i] = i < zeros ? hidden : 444 + 8 * i;
        plusSign = 436 + 8 * zeros;
    }
};

struct Find {
    uint16_t item = 0;
    bool mineral = false;
    bool cube = false; // Set in the mineral's own record, at +0x4C.
    bool evolvedPart = false;
    FossilQuality fossil;

    // 0209F65C. The quality follows from the digging.
    static Find from(const FindCode& code) {
        Find find;
        find.item = code.item;
        find.mineral = code.mineral;
        find.evolvedPart = code.evolvedPart;
        find.fossil.hasPart = code.hasPart;
        find.fossil.partIndex = code.partIndex;
        return find;
    }
};

// 0209F808 and 020171A0. A broken find is lost.
inline void storeFind(map::Save& save, const Find& find, unsigned damage) {
    if (damage == brokenDamage) return;
    if (!find.mineral) {
        const CustomPart part{find.fossil.hasPart, find.evolvedPart, uint8_t(find.fossil.partIndex)};
        save.addFossil({find.item, uint8_t(find.fossil.quality), part.flags()});
        // The third fossil starts event 496 on the map, unless it has
        // happened already. Later ones are not counted.
        if (++save.fossilsFound == 3 && !save.flag(167)) save.mapId = 496;
        save.fossilsFound = std::min<uint16_t>(save.fossilsFound, 4);
        return;
    }
    const unsigned index = find.item - 1u;
    save.mineralsFound[index / 32 % 2] |= 1u << index % 32;
    if (save.itemCounts[index] >= 99) return; // Nothing below happens either.
    ++save.itemCounts[index];
    if (find.cube) save.milestones[1] = 1;
    if (find.item == 39) save.complete(0x267);
}

} // namespace spectrobes::excavation
