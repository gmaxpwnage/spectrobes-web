#pragma once

#include "../game/items/equipment_screen.hpp"

namespace equipment_screen_test {

using namespace spectrobes;

inline void testEquipmentScreen() {
    using Slot = EquipmentScreen::Slot;
    std::vector<uint8_t> table(80 * 76);
    auto set = [&](unsigned id, unsigned offset, unsigned value) {
        table[80 * (id - 1) + offset] = uint8_t(value), table[80 * (id - 1) + offset + 1] = uint8_t(value >> 8);
    };
    for (unsigned id : {31, 32}) set(id, 76, 1 << 12);
    set(31, 64, 50), set(32, 64, 80);
    set(1, 76, 1 << 9), set(1, 62, 20);
    set(55, 76, 1 << 14);

    map::Save save;
    save.unlocked = {1u | 1u << 30 | 1u << 31, 0};
    save.gear[0] = 1, save.party.equipment = 32;
    save.party.hp = 170, save.maxHp = 180;
    EquipmentScreen screen(save, {table.data(), table.size()});
    auto play = [&](bool pressed, bool released, int x, int y) { screen.update({pressed, released, x, y}, save, [](auto) {}); };
    auto drag = [&](int x, int y, int toX, int toY) { play(true, false, x, y), play(false, true, toX, toY); };

    assert(screen.slot() == Slot::guard && screen.worn() == 0 && screen.tabs() == 5);
    assert(screen.stats(save).health == 180 && screen.stats(save).defense == 50 && screen.stats(save).attack == 15);
    drag(80, 10, 80, 10);
    assert(screen.slot() == Slot::armor && screen.entries().size() == 2 && screen.worn() == 1);
    // The weaker armor also takes the health that goes beyond it.
    drag(24, 60, 159, 16);
    assert(save.party.equipment == 31 && save.maxHp == 150 && save.party.hp == 150 && screen.worn() == 0);

    save.party.inventory[8] = 1;
    EquipmentScreen later(save, {table.data(), table.size()});
    later.update({true, false, 130, 10}, save, [](auto) {});
    assert(later.tabs() == 6 && later.slot() == Slot::ultimate && later.entries()[0].id == 55 && later.worn() == -1);
}

#ifdef REFERENCE_TEST
// What the screen reads and changes in the save.
struct EquipmentSave {
    uint32_t unlocked[2];
    uint16_t hp, maxHp;
    uint8_t inventory[35], worn[6]; // In the order of the slots.
};

struct EquipmentVisit {
    map::Save save;
    EquipmentScreen screen;
};

extern "C" EquipmentVisit* equipmentCreate(const EquipmentSave* in, const uint8_t* table, unsigned size) {
    map::Save save;
    std::copy_n(in->unlocked, 2, save.unlocked.begin());
    std::copy_n(in->inventory, 35, save.party.inventory.begin());
    save.party.hp = in->hp, save.maxHp = in->maxHp;
    for (unsigned i = 0; i < 6; ++i) EquipmentScreen::worn(save, EquipmentScreen::Slot(i)) = in->worn[i];
    return new EquipmentVisit{save, EquipmentScreen(save, {table, size})};
}
extern "C" void equipmentDestroy(EquipmentVisit* visit) { delete visit; }
// Pressed, released, x, y and back. Returns the number of sounds.
extern "C" int equipmentUpdate(EquipmentVisit* visit, const int* in, uint8_t* sounds) {
    int count = 0;
    list_screen::Input input{bool(in[0]), bool(in[1]), in[2], in[3]};
    input.back = in[4];
    visit->screen.update(input, visit->save, [&](auto sound) { sounds[count++] = uint8_t(sound); });
    return count;
}
extern "C" void equipmentRead(const EquipmentVisit* visit, int* out) {
    const auto& screen = visit->screen;
    const auto stats = screen.stats(visit->save);
    for (int value : {int(screen.slot()), int(screen.step()), int(screen.pen()), screen.selected(), screen.worn(), screen.scroll(),
                      screen.tabDelay(), screen.bubbleX(), screen.bubbleY(), int(screen.entries().size()), stats.health,
                      stats.attack, stats.defense})
        *out++ = value;
}
extern "C" void equipmentEntries(const EquipmentVisit* visit, int* out) {
    for (const auto& entry : visit->screen.entries()) *out++ = entry.id, *out++ = entry.count;
}
extern "C" void equipmentSave(const EquipmentVisit* visit, EquipmentSave* out) {
    auto save = visit->save;
    out->hp = save.party.hp, out->maxHp = save.maxHp;
    for (unsigned i = 0; i < 6; ++i) out->worn[i] = EquipmentScreen::worn(save, EquipmentScreen::Slot(i));
}
#endif

} // namespace equipment_screen_test
