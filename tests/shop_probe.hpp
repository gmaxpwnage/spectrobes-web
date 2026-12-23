#pragma once

#include <cassert>

#include "../game/shop/money_counter.hpp"
#include "../game/shop/shop.hpp"

namespace shop_test {

using namespace spectrobes;

inline void testShop() {
    map::Save save;
    int32_t money = 1000;
    auto play = [&](Shop& shop, Shop::Input input = {}) { shop.update(input, save, money); };
    auto pen = [](int x, int y) { return Shop::Input{true, false, x, y}; };
    // Drags the ware at (x, 60) to a box and waits for the question.
    auto drag = [&](Shop& shop, int x, int box) {
        play(shop, pen(x, 60));
        play(shop, {false, false, box, 20});
        play(shop, {false, true, box, 20});
        play(shop);
    };
    const Shop::Input yes = pen(60, 170);

    // Three of the second item. The pen has to press "yes" twice.
    Shop items(ShopKind::items);
    items.stock(0, {wareOnSale(ShopKind::items, 67, 50, save), wareOnSale(ShopKind::items, 68, 200, save)});
    play(items);
    drag(items, 60, 80);
    assert(items.message() == Shop::Message::question && items.quoted() == 600);
    play(items, yes);
    play(items, yes);
    assert(money == 400 && save.party.inventory[68 - 47] == 3);
    play(items);
    drag(items, 60, 80);
    assert(items.message() == Shop::Message::tooExpensive);

    // A part is sold once.
    Shop equipment(ShopKind::equipment);
    equipment.stock(0, {wareOnSale(ShopKind::equipment, 33, 300, save)});
    for (int i = 0; i < 10; ++i) play(equipment);
    drag(equipment, 10, 130);
    play(equipment, yes);
    play(equipment, yes);
    assert(money == 100 && save.unlocked[1] == 1 && equipment.ware().bought);

    // The last mineral disappears from the list.
    save.itemCounts[4] = 1;
    Shop minerals(ShopKind::minerals);
    minerals.stock(0, {{5, 70, 1}, {9, 10, 2}});
    play(minerals);
    drag(minerals, 10, 30);
    play(minerals, yes);
    play(minerals, yes);
    assert(money == 170 && !save.itemCounts[4] && minerals.place(0).id == 9 && !minerals.ware().id);

    play(minerals, {false, false, 0, 0, false, true});
    assert(minerals.step() == Shop::Step::leave);

    MoneyCounter counter{100};
    while (counter.shown != money) counter.update(money, false);
}

#ifdef REFERENCE_TEST
struct Play {
    map::Save save;
    int32_t money;
    Shop shop;
};
extern "C" Play* shopCreate(int kind, const uint8_t* data, const uint8_t* rows, int size) {
    auto* play = new Play{{}, 0, Shop(ShopKind(kind))};
    auto& save = play->save;
    const Bytes bytes{data, 0x1C00};
    play->money = int32_t(bytes.word(0x12E4));
    std::copy_n(data + 0x1504, 64, save.itemCounts.begin());
    std::copy_n(data + 0x1554, save.party.inventory.size(), save.party.inventory.begin());
    for (unsigned i = 0; i < 2; ++i) save.unlocked[i] = bytes.word(0x154C + 4 * i);
    for (unsigned i = 0; i < save.progress.size(); ++i) save.progress[i] = bytes.word(8 + 4 * i);
    const Bytes table{rows, size_t(size)};
    auto stock = [&](unsigned page, const auto& ids) {
        std::vector<Ware> wares;
        for (uint8_t id : ids)
            if (id) wares.push_back(wareOnSale(ShopKind(kind), id, table.half(80 * (id - 1u) + 70), save));
        play->shop.stock(page, wares);
    };
    switch (ShopKind(kind)) {
    case ShopKind::items: stock(0, itemsOnSale(save)); break;
    case ShopKind::tools: stock(0, std::array{62, 63, 64, 65, 66}); break;
    case ShopKind::equipment:
        for (unsigned page = 0; page < 4; ++page) stock(page, map::shopStock(save)[page]);
        break;
    case ShopKind::minerals: play->shop.stock(0, mineralsToSell(save, {table})); break;
    }
    return play;
}
extern "C" void shopDestroy(Play* play) { delete play; }
// Pressed, released, x, y and the buttons A, B, left and right.
extern "C" void shopUpdate(Play* play, const int* in) {
    play->shop.update({bool(in[0]), bool(in[1]), in[2], in[3], bool(in[4]), bool(in[5]), bool(in[6]), bool(in[7])},
                      play->save, play->money);
}
extern "C" void shopRead(const Play* play, int* out, uint8_t* bag) {
    const auto& shop = play->shop;
    const auto& ware = shop.ware();
    for (int value : {int(shop.step()), int(shop.message()), int(shop.page()), shop.scroll(), int(shop.selected()),
                      int(shop.dragging()), shop.amount(), int(shop.yes()), int(shop.quoted()), int(ware.id),
                      int(ware.count), int(ware.price), int(ware.bought), int(play->money)})
        *out++ = value;
    bag = std::copy_n(play->save.itemCounts.begin(), 64, bag);
    bag = std::copy_n(play->save.party.inventory.begin(), 35, bag);
    for (auto word : play->save.unlocked)
        for (int shift = 0; shift < 32; shift += 8) *bag++ = uint8_t(word >> shift);
}
extern "C" void shopPlaces(const Play* play, int* out) {
    for (unsigned i = 0; i < Shop::places; ++i) {
        const auto& ware = play->shop.place(i);
        for (int value : {int(ware.id), ware.id ? int(ware.count) : 0, ware.id ? int(ware.price) : 0}) *out++ = value;
    }
}
extern "C" void moneyCounter(int start, const int* money, const int* pressed, int count, int* shown) {
    MoneyCounter counter{start};
    for (int i = 0; i < count; ++i) {
        counter.update(money[i], pressed[i]);
        shown[i] = counter.shown;
    }
}
#endif

} // namespace shop_test
