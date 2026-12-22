#pragma once

#include <cassert>
#include <vector>

#include "../game/incubator/room.hpp"

namespace room_test {

using namespace spectrobes;
using namespace spectrobes::incubator;

// Every event as a kind and two values.
struct RoomHost {
    std::vector<std::array<int, 3>> events;
    void sound(int id) { events.push_back({0, id, 0}); }
    void voice(int partner) { events.push_back({1, partner, 0}); }
    void express(int partner, int feeling) { events.push_back({2, partner, feeling}); }
};

inline void testRoom() {
    Chamber chamber;
    chamber.partners[0].emplace().record.species = 101;
    chamber.partners[1].emplace().record.species = 1;
    const std::array<uint8_t, 2> calm{7, 7};
    RoomHost host;
    auto tap = [](int x, int y, std::optional<uint8_t> partner = {}) {
        Room::Input input;
        input.pressed = input.down = true, input.x = x, input.y = y, input.partner = partner;
        return input;
    };
    const Room::Input nothing{};

    // The menu slides in by 32 pixels.
    Room room(false, {}, true, false);
    for (int i = 0; i < 40; ++i) room.update(nothing, chamber, calm, host);
    assert(room.buttons[3]->x >> 16 == 224 && room.buttons[3]->y >> 16 == 96 && !room.buttons[4]);

    // Only the grown one can wear a custom part.
    room.update(tap(230, 100), chamber, calm, host);
    room.update(nothing, chamber, calm, host);
    assert(room.step() == Room::Step::asking && room.candidates() == 1);
    room.update(tap(50, 100, uint8_t(1)), chamber, calm, host);
    assert(room.step() == Room::Step::idle);

    // Stroking works from the sixteenth frame on.
    auto hold = tap(50, 100, uint8_t(1));
    for (int i = 0; i < 15; ++i) room.update(hold, chamber, calm, host);
    assert(!room.strokes(1));
    room.update(hold, chamber, calm, host);
    assert(room.strokes(1) && host.events.back() == (std::array<int, 3>{2, 1, 3}));
    room.update(nothing, chamber, calm, host);

    // One who wants to evolve.
    room.update(tap(50, 100, uint8_t(0)), chamber, {5, 7}, host);
    assert(room.phase() == Room::Phase::evolving && room.partner() == uint8_t(0));
    for (int i = 0; i <= 100; ++i) room.update(nothing, chamber, calm, host);
    assert(room.phase() == Room::Phase::closed && room.choice() == Room::Choice::none);

    // A mineral has to be eaten before the player can leave.
    Room meal(true, {0, 9, 0, 0, 0}, false, false);
    auto take = tap(120, 5);
    take.mineral = 1;
    meal.update(take, chamber, calm, host);
    assert(!meal.minerals[1].onGround);
    Room::Input drag = tap(120, 60);
    drag.pressed = false;
    meal.update(drag, chamber, calm, host);
    meal.update(nothing, chamber, calm, host);
    meal.update(nothing, chamber, calm, host);
    assert(meal.minerals[1].state == Room::Mineral::State::laid && meal.minerals[1].position.y == 28 * 4096);
    meal.update(tap(210, 5), chamber, calm, host);
    assert(meal.step() == Room::Step::laying);
    meal.minerals[1].state = Room::Mineral::State::gone;
    meal.update(nothing, chamber, calm, host);
    assert(meal.view() == Room::View::overview);
}

#ifdef REFERENCE_TEST
struct RoomVisit {
    Room room;
    Chamber chamber;
    RoomHost host;
};
// partners: for each whether it is there, its species and its mood.
extern "C" RoomVisit* roomCreate(int feeding, const uint8_t* tray, int hasParts, int hasLights, const int* partners) {
    std::array<uint8_t, 5> minerals;
    std::copy_n(tray, 5, minerals.begin());
    auto* v = new RoomVisit{Room(feeding, minerals, hasParts, hasLights), {}, {}};
    for (unsigned i = 0; i < 2; ++i) {
        if (!partners[3 * i]) continue;
        auto& partner = v->chamber.partners[i].emplace();
        partner.record.species = uint16_t(partners[3 * i + 1]), partner.mood = Mood(partners[3 * i + 2]);
    }
    return v;
}
extern "C" void roomDestroy(RoomVisit* v) { delete v; }
// input: pressed, down, x, y, B, partner, mineral, both feelings, near point. Returns the number of events.
extern "C" int roomUpdate(RoomVisit* v, const int* in, int* events) {
    Room::Input input;
    input.pressed = in[0], input.down = in[1], input.x = in[2], input.y = in[3], input.back = in[4];
    if (in[5] >= 0) input.partner = uint8_t(in[5]);
    if (in[6] >= 0) input.mineral = uint8_t(in[6]);
    input.nearPoint = {in[9], in[10], in[11]};
    v->host.events.clear();
    v->room.update(input, v->chamber, {uint8_t(in[7]), uint8_t(in[8])}, v->host);
    for (const auto& event : v->host.events) events = std::copy(event.begin(), event.end(), events);
    return int(v->host.events.size());
}
extern "C" void roomFinishMeal(RoomVisit* v, int mineral) { v->room.minerals[unsigned(mineral)].state = Room::Mineral::State::gone; }
extern "C" void roomRead(const RoomVisit* v, int* out) {
    const auto& r = v->room;
    for (int value : {int(r.phase()), int(r.view()), int(r.step()), int(r.choice()), r.partner() ? *r.partner() + 1 : 0,
                      int(r.candidates()), r.frames(), int(r.strokes(0)), int(r.strokes(1))})
        *out++ = value;
    for (const auto& button : r.buttons) *out++ = button ? button->x : 0, *out++ = button ? button->y : 0;
    for (const auto& mineral : r.minerals) {
        const bool there = mineral.state != Room::Mineral::State::gone;
        *out++ = int(mineral.state);
        for (int value : {mineral.position.x, mineral.position.y, mineral.position.z, int(mineral.onGround)}) *out++ = there ? value : 0;
    }
}
#endif

} // namespace room_test
