#pragma once

#include "../game/items/item_screen.hpp"

namespace item_screen_test {

using namespace spectrobes;

inline void testItemScreen() {
    using List = ItemScreen::List;
    using Step = ItemScreen::Step;
    map::Save save;
    save.location.flags = 0x2000;
    save.party.inventory[0] = 1;  // 47 leaves the field.
    save.party.inventory[20] = 2; // 67 heals the Spectrobes by 50 points.
    save.party.selectedItem = 67;
    save.unlocked[1] = 1;
    save.vitals[0] = {10, 100};
    save.vitals[1] = {0, 100};
    save.vitals[2] = {80, 100};
    auto use = [](int item) { return item == 47 ? ItemUse{0, false, true, false} : ItemUse{50, true, false, false}; };
    ItemScreen screen(save, false);
    auto play = [&](ItemScreen::Input input = {}) { screen.update(input, save, use, [](auto) {}); };
    auto tap = [&](int x, int y) { play({true, false, x, y}), play({false, true, x, y}); };
    auto drag = [&](int x, int y, int toX, int toY) { play({true, false, x, y}), play({false, true, toX, toY}); };

    assert(screen.size() == 2 && screen.entries()[1].id == 67 && screen.entries()[1].count == 2);
    drag(72, 60, 82, 16);
    assert(save.vitals[0].hp == 60 && save.vitals[1].hp == 0 && save.vitals[2].hp == 100);
    assert(screen.size() == 2 && screen.selected() < 0);
    // The last one is gone, also from the place for quick use.
    drag(72, 60, 82, 16);
    assert(save.vitals[0].hp == 100 && screen.size() == 1 && !save.party.selectedItem);

    // The second tab shows the equipment.
    tap(30, 10);
    assert(screen.list() == List::equipment && screen.size() == 1 && screen.entries()[0].id == 33);
    for (int i = 0; i < 8; ++i) play();
    tap(10, 10);
    assert(screen.list() == List::items);

    // Leaving the field takes a question. The cursor starts on No.
    drag(24, 60, 82, 16);
    assert(screen.step() == Step::ask && screen.message() == ItemScreen::Message::leaveField && !screen.yes());
    tap(160, 175);
    assert(screen.step() == Step::choose);
    drag(24, 60, 82, 16);
    tap(60, 175);
    assert(screen.yes());
    tap(60, 175);
    assert(screen.step() == Step::closed && screen.leavesField());

    // Early in the story, fossils cannot be thrown away.
    save.fossils[0] = {501, 70, 0};
    save.fossils[1] = {502, 90, 1};
    ItemScreen findings(save, true);
    auto discard = [&] {
        findings.update({true, false, 24, 60}, save, use, [](auto) {});
        findings.update({false, true, 146, 16}, save, use, [](auto) {});
    };
    discard();
    assert(findings.step() == Step::tell);
    findings.update({true, false, 0, 0}, save, use, [](auto) {});
    save.complete(162);
    discard();
    findings.update({false, false, 0, 0, false, false, true}, save, use, [](auto) {});
    findings.update({false, false, 0, 0, true}, save, use, [](auto) {});
    assert(findings.size() == 1 && save.fossils[0].id == 502 && findings.entries()[0].customPart);
}

#ifdef REFERENCE_TEST
// What the screen reads and changes in the save.
struct ItemSave {
    uint16_t mapId, hp, maxHp;
    uint8_t mayDiscard, selectedItem;
    uint32_t unlocked[2];
    uint8_t inventory[35], counts[72];
    struct { uint16_t id; uint8_t quality, flags; } fossils[99];
    uint16_t vitals[14];
};

struct ItemVisit {
    map::Save save;
    ItemScreen screen;
    Bytes table;
};

extern "C" ItemVisit* itemsCreate(const ItemSave* in, int findings, const uint8_t* table, unsigned size) {
    map::Save save;
    save.location.flags = in->mapId;
    save.party.hp = in->hp;
    save.maxHp = in->maxHp;
    save.setFlag(162, in->mayDiscard);
    save.party.selectedItem = in->selectedItem;
    std::copy_n(in->unlocked, 2, save.unlocked.begin());
    std::copy_n(in->inventory, 35, save.party.inventory.begin());
    std::copy_n(in->counts, 72, save.itemCounts.begin());
    for (unsigned i = 0; i < 99; ++i) save.fossils[i] = {in->fossils[i].id, in->fossils[i].quality, in->fossils[i].flags};
    for (unsigned i = 0; i < 7; ++i) save.vitals[i] = {in->vitals[2 * i], in->vitals[2 * i + 1]};
    return new ItemVisit{save, ItemScreen(save, findings != 0), {table, size}};
}
extern "C" void itemsDestroy(ItemVisit* visit) { delete visit; }
// Pressed, released, x, y, accept, back, left and right. Returns the number of sounds.
extern "C" int itemsUpdate(ItemVisit* visit, const int* in, uint8_t* sounds) {
    int count = 0;
    visit->screen.update({bool(in[0]), bool(in[1]), in[2], in[3], bool(in[4]), bool(in[5]), bool(in[6]), bool(in[7])}, visit->save,
                         [&](int item) { return ItemUse::decode(visit->table, unsigned(item)); },
                         [&](auto sound) { sounds[count++] = uint8_t(sound); });
    return count;
}
extern "C" void itemsRead(const ItemVisit* visit, int* out) {
    const auto& screen = visit->screen;
    for (int value : {int(screen.list()), int(screen.step()), int(screen.message()), int(screen.pen()), screen.selected(),
                      screen.scroll(), int(screen.yes()), screen.tabDelay(), screen.bubbleX(), screen.bubbleY(),
                      int(screen.size()), int(screen.leavesField())})
        *out++ = value;
}
extern "C" void itemsEntries(const ItemVisit* visit, int* out) {
    for (const auto& entry : visit->screen.entries())
        for (int value : {entry.id, entry.count, entry.quality, int(entry.customPart)}) *out++ = value;
}
extern "C" void itemsSave(const ItemVisit* visit, ItemSave* out) {
    const auto& save = visit->save;
    out->hp = save.party.hp;
    out->selectedItem = save.party.selectedItem;
    std::copy_n(save.party.inventory.begin(), 35, out->inventory);
    for (unsigned i = 0; i < 99; ++i) out->fossils[i] = {save.fossils[i].id, save.fossils[i].value, save.fossils[i].flags};
    for (unsigned i = 0; i < 7; ++i) out->vitals[2 * i] = save.vitals[i].hp, out->vitals[2 * i + 1] = save.vitals[i].maxHp;
}
#endif

} // namespace item_screen_test
