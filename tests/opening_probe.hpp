// How a battle begins (overlay 4).
#pragma once

#include <cassert>
#include <vector>

#include "../game/battle/opening.hpp"

namespace opening_test {
struct Host {
    std::vector<int> events;
    std::array<uint8_t, 2> rule{};
    void clock(std::array<uint8_t, 2> time) { events.insert(events.end(), {1, time[0], time[1]}); }
    std::array<uint8_t, 2> limit() { return rule; }
    void refresh() { events.push_back(2); }
    void clear() { events.push_back(3); }
    void stage() { events.push_back(4); }
    void player(unsigned side) { events.insert(events.end(), {5, int(side)}); }
    void opponents(unsigned side) { events.insert(events.end(), {6, int(side)}); }
    void stored(unsigned side) { events.insert(events.end(), {7, int(side)}); }
};

inline void testOpening() {
    using spectrobes::battle::Opening;
    std::vector<uint8_t> save(0x2000);
    Host host;
    save[0x109C] = 3, save[0x109E] = 2, save[0x10CE] = 1;
    Opening::start(save.data(), 0, host);
    assert(save[0x10B2] == 19 && save[0xCA0] == 1 && save[0xCA0 + 888] == 2);
    assert((host.events == std::vector<int>{1, 0, 0, 3, 4, 5, 0, 6, 1}));
    host.events.clear();
    save[0x10AA] = Opening::linked, save[0x10A8] = Opening::resumed;
    Opening::start(save.data(), 0, host);
    assert((host.events == std::vector<int>{2, 4, 7, 0, 7, 1}));
}
} // namespace opening_test

#ifdef REFERENCE_TEST
extern "C" int battleBeginning(uint8_t* save, unsigned number, const uint8_t* rule, int* events) {
    opening_test::Host host;
    host.rule = {rule[0], rule[1]};
    spectrobes::battle::Opening::start(save, number, host);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
#endif
