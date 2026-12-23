#pragma once

#include "scene.hpp"
#include "script.hpp"

namespace spectrobes::battle {

// Unit definitions start with two menu pointers. Each page holds six
// 16-byte rows in A, B, X, Y, L, R order. The two callbacks are data
// identifiers in the overlay. Neither is executed as machine code.
struct Command {
    uint16_t type = 0, icon = 0;
    uint32_t predicate = 0, handler = 0;
    uint16_t action = 0;
    int charge = 0, reserve = 0;

    static Command read(ScriptImage image, uint32_t address) {
        uint32_t type, check, handler, costs;
        if (!image.word(address, type) || !image.word(address+4, check) ||
            !image.word(address+8, handler) || !image.word(address+12, costs)) return {};
        return {uint16_t(type), uint16_t(type >> 16), check, handler, uint16_t(costs),
                int(costs >> 16 & 255) * Actions::unit, int(costs >> 24) * Actions::unit};
    }
};

// 0209BC04 evaluates all predicates against the starting page. Keep the
// selected rows stable even when a handler changes mode or spends charge.
template<class Host>
class CommandMenu {
    Host& host;
    ScriptImage image;
    Combat& battle;
    Actions& pad;
    Team& team;
    Records::Side& record;
    Unit* units;
    const std::vector<Unit>& roster;
    unsigned first;
    uint16_t held, pressed, released;
    bool local;
    uint32_t page = 0;

    uint32_t menu(unsigned slot, unsigned mode) const {
        uint32_t address = 0;
        const auto definition = host.commandDefinition(first + slot);
        if (definition && image.word(definition + 4*mode, address)) return address;
        return 0;
    }

    bool leaderIdle() const {
        return !units[0].pending && (units[0].action == 8 || units[0].action == 9);
    }

    int partnerCheck(unsigned slot, unsigned mode) const {
        if (!leaderIdle() || pad.lock || pad.charge < Actions::full || !units[slot].present || !team.hp[slot]) return 2;
        const auto row = Command::read(image, menu(slot, mode));
        return row.type == 1 && pad.reserve < row.reserve ? 2 : 3;
    }

    // 020A7E40..020A81A8. Targeted techniques use fixed party
    // slots. Losing one target disables only its corresponding choice.
    int techniqueCheck(const Command& row) const {
        if (!leaderIdle() || pad.reserve < row.reserve) return 2;
        auto available = [&](unsigned side, unsigned slot) {
            return roster[3*side+slot].present && battle.teams[side].hp[slot] ? 3 : 2;
        };
        const auto side = first / 3;
        switch (row.predicate) {
            case 0x020A7E40: return available(side, pad.selectedPartner == 1 ? 2 : 1);
            case 0x020A7F14: return available(side, 0);
            case 0x020A80D0: return available(1-side, 0);
            case 0x020A803C: return available(1-side, 1);
            case 0x020A7FA8: return available(1-side, 2);
            default: return 3;
        }
    }

    // 020A64DC. An unequipped or spent Ultimate is hidden. A visible
    // one can still be disabled by the two long-duration status timers.
    int ultimateCheck(const Command& row) const {
        if (battle.mode == Mode::variant || !pad.equipment.hasUltimate || (record.battleFlags & 2) ||
            (battle.mode == Mode::linked && !pad.equipment.allowLinkedUltimate)) return 0;
        if (pad.charge < Actions::full || pad.reserve < row.reserve || pad.lock ||
            battle.combo || units[0].timers[2] || units[0].timers[3]) return 2;
        return 3;
    }

    // 020A6A54. The first press plays a cue immediately. Holding the
    // button shortens the gaps between cues as the reserve fills.
    bool chargeReserve(uint16_t key) {
        if (!(key & (pad.lock ? held : pressed))) {
            pad.lock = 0;
            pad.soundDelay = 20;
            return false;
        }
        if (!pad.lock || !pad.soundDelay) {
            constexpr int cues[] = {157, 166, 167, 168, 168};
            constexpr int delays[] = {15, 13, 11, 8, 8};
            const auto level = std::clamp(pad.reserve / Actions::unit, 0, 4);
            if (local) sound(cues[level]);
            pad.soundDelay = delays[level];
        } else --pad.soundDelay;
        if (local && !pad.lock) notice(182, 184);
        pad.lock = 1;
        int gain = 0x1236 + record.reserveStage * 256;
        for (int i = 1; i <= 2; ++i)
            if (units[i].action == 12) gain += 768;
        pad.reserve = std::min(Actions::full, pad.reserve + gain);
        return true;
    }

    // 020A6928. Equipment changes do not consume the rest of the frame.
    void cycleWeapon() {
        if (local) {
            sound(62);
            notice(136, 179);
            notice(148, 183);
        }
        for (unsigned i = 0; i < 4; ++i) {
            team.variant = (team.variant + 1) % 4;
            if (pad.equipment.enabled[team.variant]) break;
        }
        if (battle.mode == Mode::linked && !pad.equipment.allowLinkedItem && team.variant == 3)
            team.variant = 0;
    }

    // 020A6C18
    bool attack() {
        const unsigned weapon = team.variant;
        if (weapon >= 4) return false;
        const int16_t power[] = {0, pad.equipment.firstPower, pad.equipment.secondPower, 0};
        constexpr int cost[] = {0, 2, 3, 1};
        units[0].attack = power[weapon];
        pad.charge -= cost[weapon] * Actions::unit;
        units[0].request(0x210 + weapon);
        if (weapon == 3) {
            record.battleFlags |= 1;
            pad.equipment.enabled[3] = false;
            team.variant = 0;
        }
        return true;
    }

    // 020A7E10 leaves the last partner selection intact.
    void returnToLeader() { pad.mode = pad.page = pad.subpage = 0, pad.menu = menu(0, 0); }  // 020A7E0C

    void spend(const Command& row) {
        pad.charge -= row.charge;
        pad.reserve -= row.reserve;
    }

    // 020A6218
    bool ultimate(const Command& row) {
        if (battle.combo) return false;
        battle.flags = 0;
        battle.comboSide = first / 3;
        battle.combo = 0x100 | (pad.equipment.ultimate & 15);
        record.battleFlags |= 2;
        spend(row);
        host.launch(first, Launch{0x020F1030, 0, 0, 22*4096, {-(14 << 22), 0, -(8 << 22)}});
        effect(0x21B);
        return true;
    }

    // 020A5ED4..020A6898. A single-action partner executes its first
    // row directly. A partner with a menu takes over the next page.
    bool partner(unsigned slot, unsigned mode, uint16_t key) {
        if (!(released & key) || pad.bothPressed) return false;
        const auto row = Command::read(image, menu(slot, mode));
        // The leader's handler re-enters with the partner row before
        // dispatching its action. Both passes emit local feedback.
        const int passes = row.type == 1 ? 2 : 1;
        for (int i = 0; local && i < passes; ++i) {
            notice(slot == 1 ? 10 : 248, 12);
            notice(slot == 1 ? 34 : 220, 12);
            sound(row.type == 1 ? 2 : 1);
        }
        if (row.type == 1) {
            if (row.handler == 0x020A7D78) {
                auto& unit = units[slot];
                unit.queued = row.action;
                unit.commandIcons = {};
                if (unit.commandStyle == 1) unit.fallback = 9;
                spend(row);
                returnToLeader();
            }
        } else {
            ++pad.page;
            pad.selectedPartner = slot;
        }
        return true;
    }

    // 020A7944..020A7D74. Both shoulder buttons back out to the leader.
    // Opening a technique list saves the first icon without spending
    // either gauge. Only the final choice queues the partner action.
    bool choose(const Command& row, uint16_t key) {
        if (!pad.selectedPartner || pad.selectedPartner > 2) return false;
        auto& unit = units[pad.selectedPartner];
        if (row.handler == 0x020A7CA0 || row.handler == 0x020A7D0C) {
            if (!(released & key) || pad.bothPressed) return false;
            if (local) sound(3);
            returnToLeader();
            return true;
        }
        if (!(pressed & key)) return false;
        if (local) sound(2);
        if (row.handler == 0x020A79E0) {
            unit.commandIcons[0] = row.icon;
            pad.subpage = row.action;
            ++pad.page;
            return true;
        }
        if (row.handler == 0x020A7944) {
            unit.commandIcons[1] = row.icon;
            unit.commandIcons[2] = 0;
        } else unit.commandIcons = {row.icon, 0, 0};

        switch (row.handler) {
            case 0x020A7B88: unit.fallback = 12; break;
            case 0x020A7C14: unit.fallback = 8; break;
            case 0x020A7AF8: unit.fallback = 9; break;
            default:
                unit.queued = row.action;
                spend(row);
                effect(0x214);
                returnToLeader();
                return true;
        }
        unit.queued = 0x100 | unit.fallback;
        returnToLeader();
        return true;
    }

public:
    CommandMenu(Host& host, ScriptImage image, Scene& scene, unsigned side,
                uint16_t held, uint16_t pressed, uint16_t released)
        : host(host), image(image), battle(scene.combat), pad(scene.actions[side]),
          team(battle.teams[side]), record(scene.records.sides[side]),
          units(&scene.units[3*side]), roster(scene.units), first(3*side), held(held), pressed(pressed),
          released(released), local(side == battle.local) {}

    void sound(int id) { host.playSound(1, id); }
    void notice(int x, int y) { host.notice(x, y); }
    void partnerEffect(unsigned index) { host.launch(first + 1 + index, Launch{0x020F0E68}); }
    void effect(uint16_t action) { units[0].request(action); }

    void select(unsigned mode, unsigned index) {
        page = menu(index ? pad.selectedPartner : 0, mode);
        if (page) advance(index);
    }
    void advance(unsigned count) { pad.menu = page += 96 * count; }

    int check(unsigned index) const {
        const auto row = Command::read(image, page + 16*index);
        switch (row.predicate) {
            case 0x020A7E40: case 0x020A7F14: case 0x020A7FA8:
            case 0x020A803C: case 0x020A80D0: case 0x020A8164:
                return techniqueCheck(row);
            case 0x0209BBE4: return 3;
            case 0x0209BBF4: return 0;
            case 0x020A6F68: case 0x020A64D4: return 1;
            case 0x020A6F48: case 0x020A6F28: return !pad.lock;
            case 0x020A6F70: return leaderIdle() && !pad.lock && (!team.variant || pad.charge >= Actions::full);
            case 0x020A64DC: return ultimateCheck(row);
            case 0x020A6E70: return partnerCheck(1, 0);
            case 0x020A6D88: return partnerCheck(2, 0);
            case 0x020A641C: return partnerCheck(1, 1);
            case 0x020A6334: return partnerCheck(2, 1);
            default: return 2;
        }
    }

    bool execute(unsigned index, uint16_t key) {
        const auto row = Command::read(image, page + 16*index);
        switch (row.handler) {
            case 0x020A7944: case 0x020A79E0: case 0x020A7A58: case 0x020A7AF8:
            case 0x020A7B88: case 0x020A7C14: case 0x020A7CA0: case 0x020A7D0C:
                return choose(row, key);
            case 0x020A6A54: return chargeReserve(key);
            case 0x020A6928:
                if (pressed & key) cycleWeapon();
                return false;
            case 0x020A6C18: return (pressed & key) && attack();
            case 0x020A6218: return (pressed & key) && ultimate(row);
            case 0x020A689C: case 0x020A6188:
                if (!(pressed & key)) return false;
                if (local) {
                    sound(1);
                    notice(64, 182);
                }
                pad.mode = row.handler == 0x020A689C;
                return true;
            case 0x020A6748: return partner(1, 0, key);
            case 0x020A65E8: return partner(2, 0, key);
            case 0x020A6034: return partner(1, 1, key);
            case 0x020A5ED4: return partner(2, 1, key);
            default: return false;
        }
    }
};

} // namespace spectrobes::battle
