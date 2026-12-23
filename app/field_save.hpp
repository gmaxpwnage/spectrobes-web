// The parts of the game's state that the field works on, out of the bytes of Storage and back into them.
#pragma once

#include "../game/map/transition.hpp"
#include "storage.hpp"

namespace app::field_save {
using map::Save;

inline Vector3 place(const Storage& s, uint32_t at) { return {int32_t(s.word(at)), int32_t(s.word(at + 4)), int32_t(s.word(at + 8))}; }
inline void setPlace(Storage& s, uint32_t at, Vector3 v) { s.setWord(at, uint32_t(v.x)), s.setWord(at + 4, uint32_t(v.y)), s.setWord(at + 8, uint32_t(v.z)); }

constexpr uint32_t objects = 0xB8, mostObjects = 99;  // the buried items, up to the numbers at 0x874

// Calls use(address, value, bytes) for every number with a fixed place.
template <class S, class Use>
void each(S& save, Use&& use) {
    use(0x04, save.mapId, 2), use(0x06, save.fossilsFound, 2);
    for (unsigned i = 0; i < save.progress.size(); ++i) use(0x08 + 4 * i, save.progress[i], 4);
    for (unsigned i = 0; i < save.milestones.size(); ++i) use(0x58 + i, save.milestones[i], 1);
    for (unsigned i = 0; i < save.dug.size(); ++i) use(0x68 + 4 * i, save.dug[i], 4);
    use(0x78, save.location.flags, 2), use(0x7A, save.location.scene, 2), use(0x7C, save.location.previous, 2);
    use(0x7E, save.digs, 2), use(0x80, save.status, 4);
    use(0x84, save.location.position.x, 4), use(0x88, save.location.position.y, 4), use(0x8C, save.location.position.z, 4);
    use(0x90, save.eye.x, 4), use(0x94, save.eye.y, 4), use(0x98, save.eye.z, 4);
    use(0x9C, save.focus.x, 4), use(0xA0, save.focus.y, 4), use(0xA4, save.focus.z, 4);
    use(0xA8, save.offset.x, 4), use(0xAC, save.offset.y, 4), use(0xB0, save.offset.z, 4);  // the partner
    use(0x874, save.display, 2), use(0x878, save.flies, 4), use(0x87C, save.location.heading, 2), use(0x87E, save.fieldMusic, 1), use(0x87F, save.surfaceFlag, 1);
    use(0x88A, save.transition, 2);
    for (unsigned i = 0; i < save.symbols.size(); ++i) {
        auto& symbol = save.symbols[i];
        const auto at = 0x88C + 16 * i;
        use(at, symbol.position.x, 4), use(at + 4, symbol.position.y, 4), use(at + 8, symbol.position.z, 4), use(at + 12, symbol.index, 4);
    }
    for (unsigned i = 0; i < save.encounter.slots.size(); ++i) use(0x1080 + 4 * i, save.encounter.slots[i], 2);
    use(0x109C, save.encounter.group, 2), use(0x109E, save.encounter.mode, 2), use(0x10A4, save.encounter.enabled, 2);
    use(0x10A6, save.encounter.origin, 2), use(0x1B7C, save.encounter.variant, 1);  // the number of a course
    use(0x10EC, save.find, 2);
    for (unsigned i = 0; i < save.vitals.size(); ++i) use(0x1126 + 64 * i, save.vitals[i].hp, 2), use(0x1128 + 64 * i, save.vitals[i].maxHp, 2);
    for (unsigned i = 0; i < save.fossils.size(); ++i) {
        const auto at = 0x12E8 + 4 * i;
        use(at, save.fossils[i].id, 2), use(at + 2, save.fossils[i].value, 1), use(at + 3, save.fossils[i].flags, 1);
    }
    for (unsigned i = 0; i < save.itemCounts.size(); ++i) use(0x1504 + i, save.itemCounts[i], 1);
    for (unsigned i = 0; i < 2; ++i) use(0x1544 + 4 * i, save.mineralsFound[i], 4), use(0x154C + 4 * i, save.unlocked[i], 4);
    for (unsigned i = 0; i < save.party.inventory.size(); ++i) use(0x1554 + i, save.party.inventory[i], 1);
    for (unsigned i = 0; i < save.gear.size(); ++i) use(0x1574 + i, save.gear[i], 1);
    use(0x1577, save.party.equipment, 1), use(0x1578, save.ultimate, 1), use(0x1579, save.party.selectedItem, 1);
    use(0x15FC, save.party.hp, 2), use(0x15FE, save.maxHp, 2);
}

inline Save read(const Storage& storage) {
    Save save;
    each(save, [&](uint32_t at, auto& value, unsigned bytes) {
        uint32_t v = 0;
        for (unsigned i = 0; i < bytes; ++i) v |= uint32_t(storage.state[at + i]) << 8 * i;
        value = std::remove_reference_t<decltype(value)>(v);
    });
    save.objects.resize(mostObjects);
    for (unsigned i = 0; i < 5 * mostObjects; ++i) save.objects[i / 5][i % 5] = storage.word(objects + 4 * i);
    for (unsigned i = 1; i < save.party.members.size(); ++i) save.party.members[i] = storage.half(0x1166 + 64 * (i - 1));
    return save;
}
inline void write(Storage& storage, const Save& save) {
    each(save, [&](uint32_t at, const auto& value, unsigned bytes) {
        for (unsigned i = 0; i < bytes; ++i) storage.state[at + i] = uint8_t(uint32_t(value) >> 8 * i);
    });
    for (unsigned i = 0; i < 5 * mostObjects && i / 5 < save.objects.size(); ++i) storage.setWord(objects + 4 * i, save.objects[i / 5][i % 5]);
}

} // namespace app::field_save
