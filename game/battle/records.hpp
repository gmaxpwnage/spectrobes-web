#pragma once

#include "combat.hpp"
#include "turns.hpp"
#include "../save/party.hpp"

namespace spectrobes::battle {

struct Records {
    struct Side {
        std::array<int16_t, 3> hp{};
        uint32_t defeatedUnit = 0;
        uint32_t damageTaken = 0, damageDealt = 0;
        int8_t attackStage = 0, defenseStage = 0, speedStage = 0, reserveStage = 0;
        int formationThrust = 0;
        uint16_t battleFlags = 0;
    };
    std::array<Side, 2> sides{};

    // 0209C3B8. Only occupied slots overwrite the party. The leader
    // lives in a separate save record and partners occupy slots 1 and 2.
    void store(Party& party, const Combat& combat, const Turns& local) const {
        const auto& hp = combat.teams[combat.local].hp;
        if (local.slots[0].present) party.hp = hp[0];
        for (int i = 1; i < 3; ++i)
            if (local.slots[i].present) party.members[i] = hp[i];

        if (!(sides[combat.local].battleFlags & 1) || combat.mode != Mode::normal) return;
        const unsigned index = unsigned(party.selectedItem) - 47;
        if (index < party.inventory.size() && party.inventory[index]) --party.inventory[index];
        party.selectedItem = 0;
    }

    // 0209C4DC. The battle records retain all six slots, even empty ones.
    void finish(const Combat& combat) {
        for (unsigned side = 0; side < 2; ++side) {
            sides[side].hp = combat.teams[side].hp;
            sides[side].damageDealt = sides[1 - side].damageTaken;
        }
    }
};

} // namespace spectrobes::battle
