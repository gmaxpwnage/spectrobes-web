#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/incubator/feeding.hpp"
#include "../game/incubator/mineral_tray.hpp"

namespace incubator_test {

using namespace spectrobes;
using namespace spectrobes::incubator;

// Every event as a kind, two indices or values.
struct Host {
    std::vector<std::array<int, 3>> events;
    void sound(int id) { events.push_back({0, id, 0}); }
    void stop(int id) { events.push_back({1, id, 0}); }
    void showChange(unsigned partner, Trait trait) { events.push_back({2, int(partner), int(trait)}); }
    void levelUp(unsigned partner, Trait trait) { events.push_back({3, int(partner), int(trait)}); }
    void express(unsigned partner, int feeling) { events.push_back({4, int(partner), feeling}); }
};

inline void testIncubator() {
    std::array<uint8_t, 80> species{};
    auto put = [](auto& row, unsigned at, uint16_t value) { row[at] = uint8_t(value), row[at + 1] = uint8_t(value >> 8); };
    for (unsigned at : {26u, 34u, 42u}) put(species, at, 50), put(species, at + 2, 100), put(species, at + 4, 5), put(species, at + 6, 10);
    put(species, 54, 900), put(species, 78, 1);
    auto rules = [&](uint16_t) { return Rules::decode({species.data(), species.size()}); };

    SpectrobeStorage storage{};
    for (unsigned i : {0u, 1u}) {
        auto& record = storage[10 + i];
        record.species = uint16_t(1 + i), record.hp = record.maxHp = record.attack = record.defense = 60;
        record.level = 5, record.number = uint16_t(100 + i), record.secondsLeft = 600;
        record.location = 9, record.flags = uint8_t(1 | i << 3);
    }
    Chamber chamber;
    Chamber::Saved saved;
    saved.light = 1; // Good for the element of both.
    saved.left = 1000;
    chamber.enter(storage, 1, saved, rules);
    assert(chamber.partners[0]->mood == Mood::happy && chamber.untilFriendship == Chamber::framesToFriendship);
    chamber.catchUp(saved, 1000 + 400); // 400 seconds count for 600.
    assert(chamber.partners[0]->canEvolve() && chamber.partners[1]->canEvolve());

    // An attack mineral worth 8 points gives 12 to a happy one.
    std::array<uint8_t, 80 * 64> rows{};
    rows[60] = 8;
    std::array<uint8_t, 5> tray{1};
    Feeding feeding;
    Host host;
    feeding.offer(0, 1);
    feeding.reach(0, 1);
    for (int i = 0; i < 13; ++i) feeding.update(chamber, {{rows.data(), rows.size()}}, tray, host);
    const auto& fed = chamber.partners[1]->record;
    assert(fed.attack == 65 && fed.attackPoints == 2 && fed.level == 6 && !tray[0]);

    Collection collection;
    chamber.evolve(0, collection, rules);
    assert(chamber.partners[0]->record.species == 101 && chamber.partners[0]->record.maxHp == 58);
    assert(collection.knows(101));
    chamber.leave(storage, saved, 2000);
    assert(storage[10].species == 101 && storage[11].attack == 65 && saved.left == 2000);
}

inline void testMineralTray() {
    using Refusal = MineralTray::Refusal;
    MineralTray::Stock stock{};
    stock[0] = 7, stock[4] = 1, stock[38] = 1, stock[60] = 1;
    MineralTray::Saved saved{5};
    MineralTray tray;
    tray.open(stock, saved); // The one from last time makes two.
    assert(tray.count == 1 && tray.list[1].left == 1 && !saved[0]);
    assert(tray.add(2) == Refusal::precious && tray.add(3) == Refusal::alone);
    for (int i = 0; i < 4; ++i) assert(tray.add(0) == Refusal::none);
    assert(tray.add(0) == Refusal::full);
    tray.remove(0);
    assert(tray.count == 4 && tray.tray[0] == 1 && tray.list[1].left == 2);
    assert(tray.confirm(stock, saved) == Refusal::none && stock[0] == 3 && stock[4] == 2 && saved[3] == 1);
    tray.clear();
    assert(tray.confirm(stock, saved) == Refusal::nothingChosen && tray.add(3) == Refusal::none);
}

#ifdef REFERENCE_TEST
extern "C" MineralTray* trayOpen(uint8_t* stock, uint8_t* saved) {
    auto* tray = new MineralTray;
    MineralTray::Stock s;
    MineralTray::Saved t;
    std::copy_n(stock, s.size(), s.begin());
    std::copy_n(saved, t.size(), t.begin());
    tray->open(s, t);
    std::copy(s.begin(), s.end(), stock);
    std::copy(t.begin(), t.end(), saved);
    return tray;
}
extern "C" void trayDestroy(MineralTray* tray) { delete tray; }
// 0 adds a cell, 1 removes a place, 2 clears, 3 confirms. Returns the refusal.
extern "C" int trayAct(MineralTray* tray, int action, int index, uint8_t* stock, uint8_t* saved) {
    if (action == 0) return int(tray->add(unsigned(index)));
    if (action == 1) tray->remove(unsigned(index));
    if (action == 2) tray->clear();
    if (action != 3) return 0;
    MineralTray::Stock s;
    MineralTray::Saved t;
    std::copy_n(stock, s.size(), s.begin());
    std::copy_n(saved, t.size(), t.begin());
    const auto refusal = tray->confirm(s, t);
    std::copy(s.begin(), s.end(), stock);
    std::copy(t.begin(), t.end(), saved);
    return int(refusal);
}
extern "C" void trayRead(const MineralTray* tray, uint16_t* out) {
    for (const auto& cell : tray->list) *out++ = cell.mineral, *out++ = cell.left;
    for (const auto mineral : tray->tray) *out++ = mineral;
    *out = uint16_t(tray->count);
}

struct State {
    Chamber chamber;
    Feeding feeding;
    Collection collection;
    Chamber::Saved saved;
    Bytes species, minerals;
    Rules rules(uint16_t number) const {
        for (std::size_t at = 0; at + 80 <= species.size; at += 80)
            if (species.half(at) == number) return Rules::decode(species.slice(at, 80));
        return {};
    }
};
// saved: light, has left, left, has friendship time, friendship time.
extern "C" State* incubatorEnter(const uint8_t* species, int speciesSize, const uint8_t* minerals, const uint8_t* storage,
                                 int chamber, const int* saved) {
    auto* s = new State;
    s->species = {species, std::size_t(speciesSize)};
    s->minerals = {minerals, 64 * 80};
    std::memcpy(s->collection.stored.data(), storage, sizeof s->collection.stored);
    s->saved.light = uint8_t(saved[0]);
    if (saved[1]) s->saved.left = saved[2];
    if (saved[3]) s->saved.untilFriendship = uint32_t(saved[4]);
    s->chamber.enter(s->collection.stored, unsigned(chamber), s->saved, [&](uint16_t n) { return s->rules(n); });
    return s;
}
extern "C" void incubatorDestroy(State* s) { delete s; }
extern "C" void incubatorCatchUp(State* s, int now) { s->chamber.catchUp(s->saved, now); }
extern "C" void incubatorTick(State* s) { s->chamber.tick(); }
extern "C" void incubatorChange(State* s, int partner, int kind, int value) {
    if (kind == 0) s->chamber.evolve(unsigned(partner), s->collection, [&](uint16_t n) { return s->rules(n); });
    if (kind == 1) s->chamber.changeColor(unsigned(partner), uint8_t(value), s->collection);
    if (kind == 2) s->chamber.changePart(unsigned(partner), uint8_t(value), s->collection);
}
// For both partners: mood, seconds, ticks, what is being digested, whether it can evolve and the record.
extern "C" void incubatorRead(const State* s, int* out, uint8_t* records) {
    *out++ = s->chamber.untilFriendship ? int(*s->chamber.untilFriendship) : -1;
    for (const auto& partner : s->chamber.partners) {
        std::array<int, 7> values{};
        if (partner) {
            values = {int(partner->mood), int(partner->secondsLeft), partner->ticks, partner->digesting[0],
                      partner->digesting[1], partner->digesting[2], partner->canEvolve()};
            std::memcpy(records, &partner->record, 64);
        }
        out = std::copy(values.begin(), values.end(), out);
        records += 64;
    }
}
extern "C" void incubatorLeave(State* s, int now, uint8_t* storage, uint32_t* known, int* saved) {
    s->chamber.leave(s->collection.stored, s->saved, now);
    std::memcpy(storage, s->collection.stored.data(), sizeof s->collection.stored);
    const auto& c = s->collection;
    known = std::copy(c.known.begin(), c.known.end(), known);
    known = std::copy(c.alsoKnown.begin(), c.alsoKnown.end(), known);
    known = std::copy(c.knownColors.begin(), c.knownColors.end(), known);
    std::copy(c.knownParts.begin(), c.knownParts.end(), known);
    saved[0] = int(*s->saved.left);
    saved[1] = s->saved.untilFriendship ? int(*s->saved.untilFriendship) : -1;
}
extern "C" void incubatorOffer(State* s, int place, int mineral) { s->feeding.offer(unsigned(place), uint8_t(mineral)); }
extern "C" void incubatorReach(State* s, int place, int partner) { s->feeding.reach(unsigned(place), uint8_t(partner)); }
// Returns the number of events. `change` becomes partner, kind and color, or -1.
extern "C" int incubatorFeed(State* s, uint8_t* tray, int* events, int* meals, int* change) {
    Host host;
    std::array<uint8_t, 5> own;
    std::copy_n(tray, 5, own.begin());
    s->feeding.update(s->chamber, {s->minerals}, own, host);
    std::copy(own.begin(), own.end(), tray);
    for (const auto& event : host.events) events = std::copy(event.begin(), event.end(), events);
    for (const auto& meal : s->feeding.meals) *meals++ = int(meal.state), *meals++ = meal.taste;
    const auto& c = s->feeding.change;
    change[0] = c ? c->partner : -1;
    change[1] = c ? int(c->kind) : -1;
    change[2] = c ? c->color : -1;
    s->feeding.change.reset();
    return int(host.events.size());
}
#endif

} // namespace incubator_test
