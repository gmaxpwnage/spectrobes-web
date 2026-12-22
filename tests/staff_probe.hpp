#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

#include "../game/staff_roll.hpp"

namespace staff_test {

using spectrobes::StaffRoll;

inline void testStaffRoll() {
    using Kind = StaffRoll::Kind;
    using State = StaffRoll::State;
    StaffRoll roll({{Kind::title, 0, 100}, {Kind::role, 1, 50}, {Kind::name, 1, 80}, {Kind::name, 1, 60}, {Kind::title, 1, 0}});
    auto until = [&](State state) {
        int frames = 0;
        do roll.update(), assert(++frames < 400);
        while (roll.current() != state);
        return frames;
    };
    assert(roll.rows().size() == 1 && roll.textStarts()[0] == 62);
    assert(until(State::holding) == 1 && roll.rows()[0].x == 128);
    until(State::turning);
    until(State::sliding);
    assert(roll.rows().size() == 3 && roll.rows()[0].y == 64 && roll.rows()[1].x == 352 && roll.textStarts()[2] == 112);
    until(State::holding);
    assert(roll.flight() == StaffRoll::Flight::names && roll.timeLeft() == 40354);
    for (const auto& row : roll.rows()) assert(row.x == 128 && row.textShown);
    assert(until(State::turning) == 242 && roll.rows()[2].leaving);
    until(State::sliding);
    assert(roll.rows().size() == 1 && !roll.rows()[0].hasText);
}

} // namespace staff_test

#ifdef REFERENCE_TEST

extern "C" {

// `data`: kind, page and width of every line.
__declspec(dllexport) spectrobes::StaffRoll* staffCreate(const int* data, int count, int time) {
    std::vector<spectrobes::StaffRoll::Line> lines;
    for (int i = 0; i < count; ++i, data += 3) lines.push_back({spectrobes::StaffRoll::Kind(data[0]), data[1], data[2]});
    return new spectrobes::StaffRoll(std::move(lines), time);
}
__declspec(dllexport) void staffDestroy(spectrobes::StaffRoll* self) { delete self; }
__declspec(dllexport) int staffRead(const spectrobes::StaffRoll* self, int* out) {
    *out++ = int(self->current()), *out++ = int(self->flight()), *out++ = self->timeLeft();
    for (int i = 0; i < int(self->rows().size()); ++i) {
        const auto& row = self->rows()[i];
        for (int value : {row.x, row.y, int(row.kind), int(row.textShown), int(row.leaving), self->textStarts()[i]}) *out++ = value;
    }
    return int(self->rows().size());
}
__declspec(dllexport) void staffUpdate(spectrobes::StaffRoll* self) { self->update(); }

}

#endif
