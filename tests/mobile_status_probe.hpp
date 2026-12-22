#pragma once

#include <cassert>
#include <vector>

#include "../game/mobile_status.hpp"

namespace mobile_status_test {

using spectrobes::MobileStatus;

// Every event as a kind and a value.
struct StatusHost {
    std::vector<std::array<int, 2>> events;
    void sound(int id) { events.push_back({0, id}); }
    void showModel(int slot) { events.push_back({1, slot}); }
    void showGear(int gear) { events.push_back({2, gear}); }
};

inline void testMobileStatus() {
    StatusHost host;
    MobileStatus screen({true, true, false, false, false, false, false}, {true, false, true});
    auto run = [&](const MobileStatus::Input& input = {}) { host.events.clear(), screen.update(input, host); };
    auto tap = [](int x, int y) { MobileStatus::Input input; input.x = x, input.y = y, input.pressed = true; return input; };
    MobileStatus::Input shoulder;
    shoulder.shoulder = shoulder.shoulderHeld = true;

    // The second glove is missing.
    run(shoulder);
    assert(screen.shownGear() == 2 && host.events.size() == 2);
    run(tap(190, 80)); // Nobody is there.
    assert(screen.shown() == 0 && host.events.empty());
    run(tap(64, 84));
    run();
    assert(screen.shown() == 2 && host.events == (std::vector<std::array<int, 2>>{{1, 2}}));

    // The text appears a frame after L, and its model is loaded again.
    run(shoulder);
    assert(!screen.modelVisible() && !screen.detailsVisible());
    shoulder.shoulder = false;
    run(shoulder);
    assert(screen.modelVisible() && screen.detailsVisible());
    run(), run();
    assert(!screen.detailsVisible());

    MobileStatus::Input back;
    back.back = true;
    run(back);
    for (int i = 0; i < 60 && !screen.closed(); ++i) run();
    assert(screen.closed());
}

} // namespace mobile_status_test

struct StatusScene {
    mobile_status_test::StatusHost host;
    spectrobes::MobileStatus screen;
};

extern "C" {

__declspec(dllexport) StatusScene* mobileStatusCreate(int team, int gear) {
    std::array<bool, 7> members;
    std::array<bool, 3> gloves;
    for (unsigned i = 0; i < 7; ++i) members[i] = team >> i & 1;
    for (unsigned i = 0; i < 3; ++i) gloves[i] = gear >> i & 1;
    return new StatusScene{{}, {members, gloves}};
}
__declspec(dllexport) void mobileStatusDestroy(StatusScene* self) { delete self; }

// `in`: x, y, pressed, B, L or R pressed, L or R held.
__declspec(dllexport) int mobileStatusUpdate(StatusScene* self, const int* in, int* events, int* state) {
    self->host.events.clear();
    self->screen.update({in[0], in[1], in[2] != 0, in[3] != 0, in[4] != 0, in[5] != 0}, self->host);
    for (const auto& [kind, value] : self->host.events) *events++ = kind, *events++ = value;
    const auto& screen = self->screen;
    const int values[]{screen.closed(), screen.shown(), screen.shownGear(), screen.detailsVisible(), screen.modelVisible()};
    std::copy(std::begin(values), std::end(values), state);
    return int(self->host.events.size());
}

}
