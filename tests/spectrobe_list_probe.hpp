#pragma once

#include "../game/storage/spectrobe_list.hpp"

namespace spectrobe_list_test {

using namespace spectrobes;

inline void testSpectrobeList() {
    using Step = SpectrobeList::Step;
    Collection collection;
    auto add = [&](unsigned place, uint16_t species, uint8_t level, uint16_t number) {
        auto& record = collection.stored[place];
        record.species = species, record.level = level, record.number = number;
    };
    add(0, 203, 9, 11);
    add(1, 101, 4, 12);
    add(2, 3, 20, 13);
    add(3, 1, 4, 14);
    add(4, 2, 1, 15);
    collection.stored[4].location = 2; // In the team.
    SpectrobeList::Team team{};
    team[0].species = 2, team[0].friendNumber = 11;

    std::vector<uint8_t> table(80 * 232);
    SpectrobeList list(SpectrobeList::Purpose::release, collection, {table.data(), table.size()});
    bool mayRelease = false;
    auto play = [&](int x, int y, bool pressed, bool released, bool held = false) {
        SpectrobeList::Input input;
        input.x = x, input.y = y, input.pressed = pressed, input.released = released, input.held = held;
        list.update(input, collection, team, mayRelease, [](auto) {});
    };
    auto tap = [&](int x, int y) { play(x, y, true, false, true), play(x, y, false, true); };
    auto is = [&](std::vector<uint16_t> places) { return list.entries() == places; };

    // By family, by species and by level. Equal ones keep their order.
    assert(is({3, 1, 2, 0}));
    tap(30, 10);
    assert(is({3, 2, 1, 0}));
    for (int i = 0; i < 8; ++i) play(0, 0, false, false);
    tap(80, 10);
    assert(is({2, 0, 3, 1}));

    // With L or R the description stays open.
    play(72, 60, true, false, true);
    play(72, 60, false, true, true);
    assert(list.selected() == 1);
    play(72, 60, false, false);
    assert(list.selected() == -1);

    auto release = [&] { play(72, 60, true, false, true), play(129, 17, false, true); };
    release();
    assert(list.step() == Step::tell);
    tap(0, 100);
    mayRelease = true;
    release();
    tap(60, 175);
    tap(60, 175);
    assert(list.step() == Step::choose && is({1, 0, 2}) && collection.stored[0].number == 12);
    assert(team[0].friendNumber == 0);

    collection.partCounts[5] = 3;
    SpectrobeList parts(SpectrobeList::Purpose::parts, collection, {});
    assert(parts.entries() == std::vector<uint16_t>{5});
}

#ifdef REFERENCE_TEST
struct ListVisit {
    Collection collection;
    SpectrobeList::Team team;
    SpectrobeList list;
    bool mayRelease;
};

extern "C" ListVisit* listCreate(int purpose, const SpectrobeRecord* stored, const SpectrobeRecord* team, const uint8_t* parts,
                                 const uint8_t* table, unsigned size, int mayRelease) {
    Collection collection;
    std::copy_n(stored, collection.stored.size(), collection.stored.begin());
    std::copy_n(parts, 138, collection.partCounts.begin());
    SpectrobeList::Team members;
    std::copy_n(team, members.size(), members.begin());
    return new ListVisit{collection, members, SpectrobeList(SpectrobeList::Purpose(purpose), collection, {table, size}),
                         mayRelease != 0};
}
extern "C" void listDestroy(ListVisit* visit) { delete visit; }
// Pressed, released, x, y, accept, back, left, right and held. Returns the number of sounds.
extern "C" int listUpdate(ListVisit* visit, const int* in, uint8_t* sounds) {
    SpectrobeList::Input input;
    static_cast<list_screen::Input&>(input) = {bool(in[0]), bool(in[1]), in[2], in[3], bool(in[4]), bool(in[5]), bool(in[6]), bool(in[7])};
    input.held = in[8];
    int count = 0;
    visit->list.update(input, visit->collection, visit->team, visit->mayRelease, [&](auto sound) { sounds[count++] = uint8_t(sound); });
    return count;
}
extern "C" void listRead(const ListVisit* visit, int* out) {
    const auto& list = visit->list;
    for (int value : {int(list.step()), int(list.pen()), int(list.order()), list.selected(), list.scroll(), int(list.yes()),
                      list.tabDelay(), list.bubbleX(), list.bubbleY(), int(list.entries().size()), int(list.opensViewer())})
        *out++ = value;
}
extern "C" void listEntries(const ListVisit* visit, uint16_t* out) {
    std::copy(visit->list.entries().begin(), visit->list.entries().end(), out);
}
extern "C" void listRecords(const ListVisit* visit, SpectrobeRecord* stored, SpectrobeRecord* team) {
    std::copy(visit->collection.stored.begin(), visit->collection.stored.end(), stored);
    std::copy(visit->team.begin(), visit->team.end(), team);
}
#endif

} // namespace spectrobe_list_test
