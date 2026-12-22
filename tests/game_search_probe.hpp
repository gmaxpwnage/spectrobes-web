// The title screen's search for a nearby wireless game (overlay 6).
#pragma once

#include <cassert>
#include <vector>

#include "../game/title/game_search.hpp"

namespace game_search_test {
using spectrobes::title::GameSearch;

inline void testGameSearch() {
    using Request = GameSearch::Request;
    std::vector<Request> asked;
    int found = 0;
    const GameSearch::Host host{
        [&](Request r) {
            asked.push_back(r);
            return r == Request::listen || r == Request::finish ? GameSearch::accepted : GameSearch::waiting;
        },
        [] { return uint16_t(1 << 0 | 1 << 6 | 1 << 12); }, [] { return uint16_t(35); }, [] { return uint16_t(200); }, [&] { ++found; }};
    GameSearch search;
    search.open(), search.join(host);
    search.answer(Request::enable, {}, {}, host), search.answer(Request::powerOn, {}, {}, host);
    assert(asked.back() == Request::scan && search.channel == 1);
    search.answer(Request::scan, {0, 0, 4, 0}, {}, host);
    assert(search.channel == 7);
    search.answer(Request::scan, {0, 0, 5, 0}, {8, 0x40120}, host);
    assert(found == 1 && asked.back() == Request::endScan);
    // Ending takes the library down step by step.
    assert(!search.close(host));
    search.answer(Request::endScan, {}, {}, host), search.answer(Request::powerOff, {}, {}, host);
    search.answer(Request::disable, {}, {}, host);
    assert(search.state == GameSearch::State::stopped && search.close(host) && asked.back() == Request::finish);
}
} // namespace game_search_test

#ifdef REFERENCE_TEST
// `f`: state, goal, guest, hosted, error, channel, time, period, found. `log` gets the requests.
extern "C" int gameSearchRun(int what, uint32_t* f, const uint16_t* event, uint32_t length, uint32_t game,
                             const uint16_t* values, const int* results, int* log) {
    using spectrobes::title::GameSearch;
    GameSearch s;
    s.state = GameSearch::State(f[0]), s.goal = GameSearch::Goal(f[1]);
    s.guest = uint16_t(f[2]), s.hosted = uint16_t(f[3]), s.error = f[4];
    s.channel = uint16_t(f[5]), s.time = uint16_t(f[6]), s.period = uint16_t(f[7]);
    int count = 0;
    const GameSearch::Host host{[&](GameSearch::Request r) { return log[count] = int(r), results[count++]; },
                                [&] { return values[0]; }, [&] { return values[1]; }, [&] { return values[2]; },
                                [&] { f[8] = 2; }};
    if (what == 100) s.join(host);
    else if (what == 101) s.host(host);
    else if (what == 102) f[9] = s.close(host);
    else if (what == 103) s.open();
    else s.answer(GameSearch::Request(what), {event[0], event[1], event[2], event[3]}, {uint16_t(length), game}, host);
    const uint32_t after[] = {uint32_t(s.state), uint32_t(s.goal), s.guest, s.hosted, s.error, s.channel, s.time, s.period};
    std::copy(std::begin(after), std::end(after), f);
    return count;
}
#endif
