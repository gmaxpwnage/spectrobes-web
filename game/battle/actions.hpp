#pragma once

#include "combat.hpp"
#include <algorithm>

namespace spectrobes::battle {

struct Partner {
    uint16_t species = 0, traits = 0;
    bool present = false;
    int affinity() const { return traits & 7; }
    int form() const { return (traits >> 3) & 15; }
};

// 0209C11C. Species exceptions precede the symmetric affinity table.
constexpr int comboIndex(uint16_t firstId, uint16_t secondId, int a, int b, bool bothSecondForm) {
    if (firstId == 223 || secondId == 223) return 9;
    if (firstId == 224 || secondId == 224) return 10;
    if (a < 1 || b < 1 || a > 3 || b > 3) return 0;
    constexpr int kinds[3][3] = {{0, 2, 3}, {2, 4, 6}, {3, 6, 7}};
    return kinds[a - 1][b - 1] + (a == b && bothSecondForm);
}

struct Equipment {
    std::array<bool, 4> enabled{true, false, false, false};
    int16_t firstPower = 0, secondPower = 0;
    bool hasUltimate = false;
    uint8_t ultimate = 0;
    bool allowLinkedItem = false, allowLinkedUltimate = false;
};

struct Actions {
    static constexpr int unit = 1 << 19, full = 4 * unit;
    static constexpr uint16_t shoulders = 0x300;
    int charge = 0, reserve = 0;
    uint16_t mode = 0, page = 0, subpage = 0, lock = 0;
    uint16_t heldSelect = 0, age = 0;
    uint16_t soundDelay = 0, selectedPartner = 0;
    Equipment equipment;
    bool bothPressed = false;
    std::array<Partner, 2> partners{};
    std::array<int16_t, 3> firstDelay{}, secondDelay{};
    uint32_t available = 0;
    uint32_t menu = 0;  // +0x33C, the page of commands that was looked at last

    // 0209C2F8. The local team hears a cue at each quarter boundary.
    template<class Host>
    void replenish(bool local, Host&& host) {
        const int previous = charge;
        charge = std::min(full, charge + 0x4445);
        if (local && ((charge ^ previous) & unit)) host.sound(charge == full ? 64 : 65);
    }

    // 0209BC04. All six predicates run before any action can consume input.
    template<class Host>
    void tick(Combat& battle, unsigned side, uint16_t held, uint16_t released,
              bool scripted, Host&& host) {
        constexpr uint16_t keys[] = {1, 2, 0x400, 0x800, 0x200, 0x100};
        if (mode <= 1) host.select(mode, page);
        if (page == 2) host.advance(subpage);
        available = 0;
        for (int i = 0; i < 6; ++i) available |= uint32_t(host.check(i)) << (4*i);
        for (int i = 0; i < 6; ++i) {
            if ((available & (1u << (4*i))) && host.execute(i, keys[i])) break;
        }
        if (mode == 1 && (available & 0xff0000) == 0x220000 && (released & shoulders)) {
            if (side == battle.local) {
                host.sound(1);
                host.notice(8, 184);
            }
            mode = 0;
        }
        if (!(held & shoulders)) bothPressed = false;
        if ((held & shoulders) == shoulders) bothPressed = true;
        auto& team = battle.teams[side];
        if (mode == 1 && (held & shoulders) == shoulders && !battle.combo && canCombine(team)) {
            const auto& a = partners[0];
            const auto& b = partners[1];
            const auto kind = comboIndex(a.species, b.species, a.affinity(), b.affinity(),
                                         a.form() == 2 && b.form() == 2);
            battle.flags = 0;
            battle.comboSide = side;
            battle.combo = 0x200 | kind;
            charge -= full;
            reserve -= full;
            for (unsigned i = 0; i < 2; ++i)
                if (partners[i].present) host.partnerEffect(i);
            host.effect(539);
        }
        if (battle.mode == Mode::normal && !scripted) {
            if (!(held & 4)) heldSelect = 0;
            else if (++heldSelect == 120) {
                battle.flags = 0;
                team.status |= 1;
            }
        }
        if (age < 360) ++age;
    }

private:
    bool canCombine(const Team& team) const {
        if (!team.hp[1] || !team.hp[2] || charge != full || reserve != full || lock) return false;
        for (int i = 0; i < 3; ++i)
            if (firstDelay[i] || secondDelay[i]) return false;
        return true;
    }
};

} // namespace spectrobes::battle
