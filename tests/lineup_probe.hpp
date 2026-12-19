#pragma once

#include "../game/battle/field_battle.hpp"

#ifdef REFERENCE_TEST
extern "C" bool fieldLineup(const uint8_t* main, unsigned mainSize, const uint8_t* localized,
                            unsigned length, const uint8_t* save, unsigned size, int* out) {
    using namespace spectrobes::battle;
    auto catalog = BattleCatalog::usa({main, mainSize}, {localized, length});
    const auto field = FieldBattle::prepare({save, size}, 0x02130000, catalog);
    if (!field) return false;
    *out++ = field->local;
    *out++ = field->encounter;
    for (const auto& team : field->teams) {
        *out++ = team.formation;
        for (auto n : team.stages) *out++ = n;
        for (unsigned i = 0; i < team.members.size(); ++i) {
            const auto& u = team.members[i];
            const auto& d = team.details[i];
            *out++ = u.identifier;
            *out++ = u.affinity;
            *out++ = d.form;
            for (auto n : d.modifiers) *out++ = n;
            for (int n : {int(u.kind), int(u.species), int(u.hp), int(u.maxHp), int(u.attack),
                          int(u.defense), int(d.value56), int(d.value58), int(d.value66), int(d.value67)})
                *out++ = n;
            for (auto n : d.values) *out++ = n;
            *out++ = u.home.x;
            *out++ = u.home.z;
            *out++ = u.home.y;
        }
    }
    const auto& team = field->teams[field->local];
    for (auto id : team.equipmentIds) *out++ = id;
    const auto& gear = team.equipment;
    *out++ = gear.firstPower;
    *out++ = gear.secondPower;
    *out++ = gear.ultimate;
    return true;
}
#endif
