#pragma once

#include "scene.hpp"
#include "unit_script.hpp"
#include "../core/resources.hpp"
#include <optional>

namespace spectrobes::battle {

// Seven 112-byte entries precede the shared gauges. Slots 0..2 enter
// the arena. The other four contribute their stat modifiers from reserve.
struct Lineup {
    struct Details {
        uint16_t form = 0, value56 = 0, value58 = 0;
        std::array<int8_t, 4> modifiers{};
        uint8_t value66 = 0, value67 = 0;
        std::array<uint16_t, 16> values{};
    };

    std::array<RosterEntry, 7> members{};
    std::array<Details, 7> details{};
    std::array<uint8_t, 6> equipmentIds{};
    std::array<int8_t, 4> stages{};
    Equipment equipment;
    uint16_t formation = 0;

    static std::optional<Lineup> decode(Bytes record, uint32_t address) {
        if (!record.contains(0, 888)) return {};
        Lineup team;
        team.formation = record.half(784);
        std::copy_n(record.data+60, 6, team.equipmentIds.begin());
        for (unsigned i = 0; i < 4; ++i)
            team.stages[i] = std::clamp<int>(int8_t(record.data[788+i]), -2, 2);
        for (unsigned i = 0; i < team.members.size(); ++i) {
            const auto entry = record.slice(112*i, 112);
            team.members[i] = {
                address + 112*i, entry.half(44), entry.half(46), entry.half(36),
                int16_t(entry.half(48)), int16_t(entry.half(52)), entry.half(50), entry.half(54),
                {int32_t(entry.word(100)), int32_t(entry.word(108)), int32_t(entry.word(104))}
            };
            auto& d = team.details[i];
            d.form = entry.half(38);
            std::copy_n(entry.data+40, 4, d.modifiers.begin());
            d.value56 = entry.half(56);
            d.value58 = entry.half(58);
            d.value66 = entry.data[66];
            d.value67 = entry.data[67];
            for (unsigned j = 0; j < d.values.size(); ++j) d.values[j] = entry.half(68+2*j);
        }
        return team;
    }

    // The other way, for a battle that goes on after an Ultimate. The record's first 36 bytes are places in the original's memory.
    void encode(uint8_t* record) const {
        const auto half = [&](size_t at, unsigned v) { record[at] = uint8_t(v), record[at + 1] = uint8_t(v >> 8); };
        const auto word = [&](size_t at, uint32_t v) { half(at, v & 0xFFFF), half(at + 2, v >> 16); };
        half(784, formation);
        for (unsigned i = 0; i < 4; ++i) record[788 + i] = uint8_t(stages[i]);
        for (unsigned i = 0; i < members.size(); ++i) {
            const auto& m = members[i];
            const auto& d = details[i];
            const size_t to = 112 * i;
            half(to + 36, m.affinity), half(to + 38, d.form), std::copy(d.modifiers.begin(), d.modifiers.end(), record + to + 40);
            half(to + 44, m.kind), half(to + 46, m.species), half(to + 48, uint16_t(m.hp)), half(to + 50, m.maxHp);
            half(to + 52, uint16_t(m.attack)), half(to + 54, m.defense), half(to + 56, d.value56), half(to + 58, d.value58);
            record[to + 66] = d.value66, record[to + 67] = d.value67;
            for (unsigned j = 0; j < d.values.size(); ++j) half(to + 68 + 2 * j, d.values[j]);
            word(to + 100, uint32_t(m.home.x)), word(to + 108, uint32_t(m.home.y)), word(to + 104, uint32_t(m.home.z));
        }
        std::copy(equipmentIds.begin(), equipmentIds.end(), record + 60);
    }

    void apply(Scene& scene, unsigned side) const {
        auto& record = scene.records.sides[side];
        record.attackStage = stages[0];
        record.defenseStage = stages[1];
        record.speedStage = stages[2];
        record.reserveStage = stages[3];
        auto& pad = scene.actions[side];
        pad.equipment = equipment;
        for (unsigned i = 1; i <= 2; ++i) {
            auto& partner = pad.partners[i-1];
            partner.species = members[i].species;
            partner.traits = members[i].affinity | (details[i].form << 3);
        }
    }
};

} // namespace spectrobes::battle
