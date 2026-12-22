#pragma once

#include <algorithm>
#include <array>
#include <cassert>
#include <vector>

#include "../game/cube_list.hpp"

namespace cube_list_test {

using spectrobes::CubeList;

// Every event as a kind and two values.
struct CubeHost {
    int pages = 2;
    std::vector<std::array<int, 3>> events;
    void sound(int id) { events.push_back({0, id, 0}); }
    int pick(int cube) { events.push_back({1, cube, 0}); return pages; }
    void showTitle(int cube) { events.push_back({2, cube, 0}); }
    void showPage(int cube, int line) { events.push_back({3, cube, line}); }
    void clearText() { events.push_back({4, 0, 0}); }
    void tint(CubeList::Glow colors, int level) { events.push_back({5, int(colors), level}); }
};

inline void testCubeList() {
    using State = CubeList::State;
    CubeHost host;
    CubeList list(0b1000001, 0b1000000);
    auto run = [&](const CubeList::Input& input = {}) { host.events.clear(), list.update(input, host); };
    auto until = [&](State state, const CubeList::Input& input = {}) {
        for (int i = 0; i < 300 && list.current() != state; ++i) run(input);
        assert(list.current() == state);
    };
    until(State::browsing);
    assert(list.buttonX() == 208 && list.marked(6) && !list.marked(0));

    // An empty place, then the cube in the second row.
    run({100, 60, true});
    assert(host.events == (std::vector<std::array<int, 3>>{{0, 4, 0}}));
    run();
    run({60, 100, true});
    assert(list.cube() == 6 && list.bubbleX() == 72 && list.bubbleY() == 129 && !list.marked(6));
    for (int i = 0; i < 20; ++i) run({24, 16, true});
    assert(list.overButton() && list.cubeSize() == 4096 && list.textStrength() == 16);

    // Dropped on the button it opens; after its two pages it is no longer new.
    run({24, 16});
    until(State::reading);
    for (int i = 0; i < 2; ++i) run({136, 16, true}), run();
    until(State::browsing);
    assert(!list.marked(6) && !list.cubeLoaded() == (list.cubeAlpha() == 0));

    run({0, 0, false, true});
    until(State::closed);
    assert(list.whiteness() == 31);
}

} // namespace cube_list_test

struct CubeScene {
    cube_list_test::CubeHost host;
    spectrobes::CubeList list;
};

extern "C" {

__declspec(dllexport) CubeScene* cubeListCreate(int found, int unread) { return new CubeScene{{}, {uint32_t(found), uint32_t(unread)}}; }
__declspec(dllexport) int cubeListBlend(int from, int to, int level) { return spectrobes::CubeList::blend(uint16_t(from), uint16_t(to), level); }
__declspec(dllexport) void cubeListDestroy(CubeScene* self) { delete self; }

// `in`: x, y, pen down, B, pages of a cube that is picked up.
__declspec(dllexport) int cubeListUpdate(CubeScene* self, const int* in, int* events, int* state) {
    self->host.events.clear();
    self->host.pages = in[4];
    self->list.update({in[0], in[1], in[2] != 0, in[3] != 0}, self->host);
    for (const auto& event : self->host.events) events = std::copy(event.begin(), event.end(), events);
    const auto& list = self->list;
    int marks = 0;
    for (int i = 0; i < list.cubes; ++i) marks |= list.marked(i) << i;
    const int values[]{int(list.current()), list.whiteness(), list.scrolled(), list.thumbY(), marks, list.cube(), list.bubbleVisible(),
                       list.bubbleX(), list.bubbleY(), list.cubeX(), list.cubeY(), list.overButton(), list.textStrength(), list.buttonX(),
                       list.pageButtonVisible(), list.onLastPage(), list.cubeLoaded(), list.cubeSize(), list.cubeAlpha(), list.cubeTurn(),
                       list.ringPose(), list.ringTime(), list.ringTurn(), list.standTime()};
    std::copy(std::begin(values), std::end(values), state);
    return int(self->host.events.size());
}

}
