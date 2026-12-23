#pragma once

#include "lineup.hpp"
#include "resources.hpp"
#include "stage.hpp"

namespace spectrobes::battle {

// 0202333C, 02023674, 020237B8. The localized archive carries gameplay
// data as well as strings. Its file numbers differ from the model pack.
struct BattleCatalog {
    Bytes equipment, spectrobes, enemies;

    static BattleCatalog usa(Bytes main, Bytes localized) {
        Pack pack{main.slice(0x5F8B8, 0x7D7 * 4), localized};
        return {pack.entry(0x7CB), pack.entry(0x7D2), pack.entry(0x7C5)};
    }

    Bytes item(unsigned id) const {
        return id ? equipment.slice(80*(id-1), 80) : Bytes{};
    }

    Bytes species(unsigned kind, unsigned id) const {
        auto row = BattleResources::row(kind, id);
        if (!row) return {};
        auto data = kind == 2 ? spectrobes.slice(*row*80, 80) : enemies.slice(*row*64, 64);
        return data.half(0) == id ? data : Bytes{};
    }
};

// 020A3708 / 020A36D4. Field battles receive the party and the opposing
// seven-slot encounter record in the shared save context. The address
// identifies roster slots to the damage and defeat tracking code.
struct FieldBattle {
    std::array<Lineup, 2> teams{};
    unsigned local = 0, encounter = 0;

    static std::optional<FieldBattle> prepare(Bytes save, uint32_t address, BattleCatalog catalog) {
        if (!save.contains(0, 0x1600)) return {};
        FieldBattle field;
        field.local = save.half(0x10CC);
        const unsigned opposing = save.half(0x10CE);
        if (field.local >= 2 || opposing != 1-field.local) return {};
        const bool resume = save.half(0x10A8) & 2;
        field.encounter = resume ? save.half(0x10B2) : 16 + save.half(0x109C);
        if (field.encounter >= 41) return {};

        for (unsigned i = 0; i < 2; ++i) {
            auto& team = field.teams[i];
            const auto offset = 2448 + 888*i;
            if (resume) {
                team = *Lineup::decode(save.slice(offset, 888), address+offset);
            } else {
                team.formation = i == field.local ? 1 : save.half(0x109E);
                for (unsigned j = 0; j < team.members.size(); ++j)
                    team.members[j].identifier = address + offset + j*112;
            }
        }
        auto& party = field.teams[field.local];
        if (!leader(party, save, catalog, resume) || !partners(party, save, catalog, resume) ||
            !enemies(field.teams[opposing], save, catalog, resume)) return {};
        return field;
    }

    // 0209CD30 resets menu navigation and turn order on re-entry.
    // Equipment, status modifiers and unspent gauges survive the cutscene.
    void begin(Scene& scene, Bytes save) const {
        const auto argument = save.half(0x10A8);
        const bool resume = argument & 2;
        scene.combat.comboSide = save.half(0x10DC);
        scene.combat.combo = save.half(0x10DE);
        if (resume) {
            const auto clock = [&](size_t at) { return Clock{save.data[at], save.data[at + 1], save.data[at + 2], save.data[at + 3]}; };
            scene.combat.timer = clock(0x10D0), scene.combat.elapsed = clock(0x10D4);
            scene.seed = save.word(0x10D8), scene.randomWord = save.data[0x10B0], scene.randomSlot = save.data[0x10B1];
        }
        scene.begin(Mode(save.half(0x10AA)), argument);
        scene.combat.local = local;
        scene.camera = CameraRig(local);
        scene.controls.players.resize(2);
        scene.scripted = save.half(0x10A4) != 0;
        for (unsigned side = 0; side < 2; ++side) {
            scene.combat.teams[side].hp = {};
            if (!resume) continue;
            const auto record = save.slice(2448 + side*888, 888);
            auto& pad = scene.actions[side];
            pad.charge = int32_t(record.word(792));
            pad.reserve = int32_t(record.word(796));
            pad.selectedPartner = record.half(802);
            pad.lock = record.half(810);
            pad.soundDelay = record.half(814);
            pad.bothPressed = false;
            scene.combat.teams[side].variant = record.half(818);
            scene.records.sides[side].battleFlags = record.half(786);
            scene.records.sides[side].damageTaken = record.word(860);
        }
    }

    // 0209C4DC, and what the battle itself changes in the shared state, for an Ultimate and the battle after it. The scene has
    // the health and the stages, the teams the rest.
    void store(const Scene& scene, uint8_t* save) const {
        const auto half = [&](size_t at, unsigned v) { save[at] = uint8_t(v), save[at + 1] = uint8_t(v >> 8); };
        const auto word = [&](size_t at, uint32_t v) { half(at, v & 0xFFFF), half(at + 2, v >> 16); };
        for (unsigned side = 0; side < 2; ++side) {
            const size_t record = 2448 + 888 * side;
            const auto& notes = scene.records.sides[side];
            const auto& pad = scene.actions[side];
            Lineup team = teams[side];
            team.stages = {notes.attackStage, notes.defenseStage, notes.speedStage, notes.reserveStage};
            for (unsigned i = 0; i < 3; ++i) team.members[i].hp = scene.combat.teams[side].hp[i];
            team.encode(save + record);
            half(record + 786, notes.battleFlags), word(record + 792, uint32_t(pad.charge)), word(record + 796, uint32_t(pad.reserve));
            half(record + 802, pad.selectedPartner), half(record + 810, pad.lock), half(record + 814, pad.soundDelay);
            half(record + 818, scene.combat.teams[side].variant);
            word(record + 860, notes.damageTaken), word(record + 864, scene.records.sides[1 - side].damageTaken);
        }
        const auto clock = [&](size_t at, const Clock& c) { save[at] = c.frame, save[at + 1] = c.hundredths, save[at + 2] = c.seconds, save[at + 3] = c.minutes; };
        clock(0x10D0, scene.combat.timer), clock(0x10D4, scene.combat.elapsed);
        word(0x10D8, scene.seed), save[0x10B0] = scene.randomWord, save[0x10B1] = scene.randomSlot;
        half(0x10DC, scene.combat.comboSide), half(0x10DE, scene.combat.combo);
    }

private:
    // 02016B90. The save orders the affinity and healing slots
    // differently from the command menu. An empty item still resolves
    // item 67 for its resource, but cannot be selected in battle.
    static bool leader(Lineup& team, Bytes save, BattleCatalog catalog, bool resume) {
        constexpr unsigned order[] = {0, 1, 2, 5, 4, 3};
        std::array<Bytes, 6> items{};
        for (unsigned i = 0; i < items.size(); ++i) {
            auto& id = team.equipmentIds[i];
            if (!resume) id = save.data[0x1574 + order[i]];
            if (!id && i != 3) continue;
            items[i] = catalog.item(id ? id : 67);
            if (!items[i].data) return false;
        }
        if (!items[0].data) return false;
        auto& gear = team.equipment;
        for (unsigned i = 0; i < 4; ++i) gear.enabled[i] = team.equipmentIds[i] != 0;
        gear.firstPower = int16_t(items[1].half(60));
        gear.secondPower = int16_t(items[2].half(68));
        gear.hasUltimate = items[4].data != nullptr;
        gear.ultimate = items[4].word(76) >> 20 & 15;
        if (!resume) {
            auto& unit = team.members[0];
            unit.kind = 1;
            unit.affinity = items[5].word(76) >> 16 & 3;
            unit.hp = int16_t(save.half(0x15FC));
            unit.maxHp = save.half(0x15FE);
            unit.defense = items[0].half(62);
        }
        return true;
    }

    // 020168A0 / 020169DC. Apply the four reserve bonuses before
    // clamping. Clamping after each addition would lose cancellations.
    static bool partners(Lineup& team, Bytes save, BattleCatalog catalog, bool resume) {
        for (unsigned i = 1; i < team.members.size(); ++i) {
            auto& unit = team.members[i];
            const auto saved = save.slice(0x1164 + 64*(i-1), 64);
            if (!saved.half(0)) {
                unit.kind = unit.species = 0;
                continue;
            }
            if (resume) continue;
            unit.kind = 2;
            unit.species = saved.half(0);
            const auto species = catalog.species(2, unit.species);
            if (!species.data) return false;
            unit.affinity = species.half(78) & 7;
            unit.hp = int16_t(saved.half(2));
            unit.maxHp = saved.half(4);
            unit.attack = int16_t(saved.half(8));
            unit.defense = saved.half(12);
            auto& d = team.details[i];
            d.form = species.half(78) >> 3 & 15;
            for (unsigned j = 0; j < 4; ++j) {
                d.modifiers[j] = int8_t(species.data[70+j]);
                if (i >= 3) team.stages[j] += d.modifiers[j];
            }
            d.value56 = saved.half(28);
            d.value58 = saved.half(30);
            d.value66 = saved.data[16];
            d.value67 = saved.data[18] >> 1 & 3;
            for (unsigned j = 0; j < d.values.size(); ++j) d.values[j] = saved.half(32+2*j);
        }
        for (auto& stage : team.stages) stage = std::clamp<int>(stage, -2, 2);
        return true;
    }

    // 0209CBC8 / 0209CC1C. Opponents use their species' base stats.
    static bool enemies(Lineup& team, Bytes save, BattleCatalog catalog, bool resume) {
        if (resume) return true;
        for (unsigned i = 0; i < team.members.size(); ++i) {
            const auto id = save.half(0x1080 + i*4);
            if (!id) continue;
            const auto enemy = catalog.species(3, id);
            if (!enemy.data) return false;
            auto& unit = team.members[i];
            unit.kind = 3;
            unit.species = id;
            unit.affinity = enemy.data[63] >> 2 & 3;
            unit.maxHp = enemy.half(46);
            unit.hp = int16_t(unit.maxHp);
            unit.attack = int16_t(enemy.half(48));
            unit.defense = enemy.half(50);
        }
        return true;
    }
};

} // namespace spectrobes::battle
