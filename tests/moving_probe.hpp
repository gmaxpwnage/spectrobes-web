#pragma once

#include <cassert>
#include <cstring>

#include "../game/incubator/moving.hpp"

namespace moving_test {

using namespace spectrobes;
using namespace spectrobes::incubator;

inline void testMoving() {
    using Spot = Moving::Spot;
    SpectrobeStorage storage{};
    auto add = [&](unsigned place, uint16_t species, uint8_t location, uint8_t flags = 1) {
        auto& record = storage[place];
        record.species = species, record.hp = 10, record.location = location, record.flags = flags;
        record.number = uint16_t(100 + place);
    };
    add(0, 1, 1);          // The child that goes along.
    add(1, 102, 2);        // The only fighter.
    add(2, 3, 9, 1);       // A child in the second chamber.
    add(3, 104, 0);
    add(5, 105, 0);
    add(6, 106, 9, 9);

    Moving moving(storage, 1);
    auto play = [&](int x, int y, bool pressed, bool released) {
        Moving::Input input;
        input.x = x, input.y = y, input.pressed = pressed, input.released = released;
        moving.update(input, storage, true, [](auto) {});
    };
    auto drag = [&](int x, int y, int toX, int toY) {
        play(x, y, true, false), play(toX, toY, false, false), play(toX, toY, false, true);
    };
    play(0, 0, false, false);
    assert(moving.at({false, 0}) == 2 && moving.at({false, 1}) == 6 && moving.at({true, 1}) == 3 && moving.at({true, 2}) == 5);

    // A child cannot fight, and a grown one cannot take the place of the child.
    drag(90, 10, 10, 50);
    assert(moving.refusal() == Moving::Refusal::childInTeam);
    drag(140, 10, 220, 50);
    assert(moving.refusal() == Moving::Refusal::needsChild);
    storage[3].hp = 0;
    drag(50, 100, 90, 10);
    assert(moving.refusal() == Moving::Refusal::unconscious);

    // Into the storage, where it becomes the first one.
    drag(140, 10, 10, 100);
    assert(moving.refusal() == Moving::Refusal::none && moving.at({false, 1}) == Moving::nobody);
    assert(moving.at({true, 1}) == 6 && moving.at({true, 2}) == 3 && moving.at({true, 3}) == 5);
    // The other fighter goes into the chamber.
    drag(10, 50, 140, 10);
    assert(moving.at({false, 1}) == 1 && moving.at({false, 2}) == Moving::nobody);
    drag(150, 100, 90, 10); // The gap closes only for a free place in the chamber.
    assert(moving.at({false, 0}) == 5 && moving.at({true, 3}) == 2 && moving.selected() == Spot({true, 3}));

    // Nobody can fight, so the game asks.
    drag(230, 5, 230, 5);
    assert(moving.step() == Moving::Step::ask && !moving.yes());
    play(60, 178, true, false);
    play(60, 178, true, false);
    assert(moving.step() == Moving::Step::wait);
    for (int i = 0; i <= 30; ++i) play(0, 0, false, false);
    assert(moving.step() == Moving::Step::closed);
    moving.store(storage);
    assert(storage[5].location == 9 && storage[5].flags == 0 && storage[1].location == 9 && storage[1].flags == 8);
    assert(storage[2].location == 0 && storage[6].location == 0 && storage[0].location == 1);
}

#ifdef REFERENCE_TEST
struct Visit {
    SpectrobeStorage storage;
    Chamber home;
    Chamber::Saved saved;
    Moving moving;
    unsigned chamber;
};

// saved: light, seconds when the player left, has friendship time, friendship time.
extern "C" Visit* movingCreate(const SpectrobeRecord* records, int chamber, const int* saved) {
    SpectrobeStorage storage;
    std::copy_n(records, storage.size(), storage.begin());
    auto* v = new Visit{storage, {}, {}, Moving(storage, unsigned(chamber)), unsigned(chamber)};
    v->saved.light = uint8_t(saved[0]);
    if (saved[1]) v->saved.untilFriendship = uint32_t(saved[2]);
    v->home.enter(v->storage, v->chamber, v->saved, [](uint16_t) { return Rules{}; });
    // Every element likes the light differently, see `moodOf`.
    for (unsigned i = 0; i < 2; ++i)
        if (v->home.partners[i]) v->home.partners[i]->mood = moodOf(v->saved.light, uint8_t(saved[3 + i]));
    return v;
}
extern "C" void movingDestroy(Visit* v) { delete v; }
// input: pressed, released, x, y, A, B, left, right, any key. Returns the number of sounds.
extern "C" int movingUpdate(Visit* v, const int* in, int childJoined, uint8_t* sounds) {
    Moving::Input input;
    input.pressed = in[0], input.released = in[1], input.x = in[2], input.y = in[3];
    input.accept = in[4], input.back = in[5], input.left = in[6], input.right = in[7], input.key = in[8];
    int count = 0;
    v->moving.update(input, v->storage, childJoined, [&](Moving::Sound sound) { sounds[count++] = uint8_t(sound); });
    v->home.tick();
    return count;
}
extern "C" void movingRead(const Visit* v, int* out) {
    const auto& m = v->moving;
    const auto over = m.overTarget();
    for (int value : {int(m.step()), int(m.pen()), int(m.selected().listed), m.selected().index, int(over),
                      over ? int(m.target().listed) : 0, over ? m.target().index : 0, m.scroll(), int(m.yes()), int(m.refusal())})
        *out++ = value;
}
extern "C" void movingPlaces(const Visit* v, int16_t* out) {
    for (int i = 0; i < Moving::places; ++i) *out++ = v->moving.at({false, i});
    for (const auto who : v->moving.entries()) *out++ = who;
}
extern "C" void movingStore(Visit* v, int now, SpectrobeRecord* records, int* saved) {
    v->moving.store(v->storage);
    v->home.leaveAfterMoving(v->storage, v->chamber, v->saved, now);
    std::copy(v->storage.begin(), v->storage.end(), records);
    saved[0] = int(*v->saved.left), saved[1] = int(v->saved.untilFriendship.value_or(~0u));
}
#endif

} // namespace moving_test
