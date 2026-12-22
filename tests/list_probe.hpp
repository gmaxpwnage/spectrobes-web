#pragma once

#include <cassert>

#include "../game/title/list_carousel.hpp"

inline spectrobes::title::ListCarousel listCarousel;
inline spectrobes::title::ListEntrance listEntrance;

// Every field in the order of `STATE` in list_reference.py.
template<class Visit>
void visitList(Visit visit) {
    auto& l = listCarousel;
    for (auto& slot : l.slots) {
        visit(slot.index), visit(slot.angle), visit(slot.radius);
        visit(slot.label.playing), visit(slot.label.rate), visit(slot.label.frame);
    }
    visit(l.motion), visit(l.frames), visit(l.velocity), visit(l.steps), visit(l.speed);
    visit(l.turnDirection), visit(l.tapDirection), visit(l.stepFrames), visit(l.frontAngle);
    visit(l.selected), visit(l.front), visit(l.rolling), visit(l.rollUp), visit(l.unroll);
    visit(l.focused), visit(l.next), visit(l.ringRate);
    visit(l.origin.x), visit(l.origin.y), visit(l.pen.x), visit(l.pen.y);
    visit(l.dragging), visit(l.pending), visit(l.holdingFront), visit(l.itemCount);
}

extern "C" void listPage(const int* present, const int* links, int mobile) {
    for (int i = 0; i < 5; ++i) {
        listCarousel.slots[i].present = present[i];
        listCarousel.links[i] = links[i];
    }
    listCarousel.unrolledFrame = mobile ? 32768 : 24576;
    listCarousel.silentNudge = mobile;
}
extern "C" void listState(int* values, int store) {
    visitList([&](auto& field) {
        if (store) field = std::decay_t<decltype(field)>(*values);
        else *values = int(field);
        ++values;
    });
}
// Returns the event, plus 16 if the phase is finished.
extern "C" int listTick(int phase, int argument, const int* v) {
    using namespace spectrobes::title;
    auto event = ListCarousel::Event::none;
    bool done = false;
    if (phase == 0) listCarousel.open(argument);
    if (phase == 1) done = listCarousel.arrive(argument, event);
    if (phase == 2) done = listCarousel.leave(event);
    if (phase == 3) {
        Input input;
        input.pen = {v[0], v[1]};
        input.touched = v[2], input.released = v[3], input.held = uint16_t(v[4]);
        event = listCarousel.input(input, v[5], v[6], [&](int slot, spectrobes::Point) { return v[7] >> slot & 1; });
    }
    if (phase == 4) listCarousel.rollLabel(argument);
    return int(event) + 16 * done;
}
extern "C" int listEntranceTick(int* v, int appear) {
    listEntrance = {v[0], v[1]};
    const bool done = appear ? listEntrance.appear() : listEntrance.vanish();
    v[0] = listEntrance.depth, v[1] = listEntrance.ringScale;
    return done;
}

inline void testListCarousel() {
    using namespace spectrobes::title;
    using Event = ListCarousel::Event;
    ListCarousel list;
    list.links = {0, 1, 3, 4, 2};
    for (int i = 1; i < 5; ++i) list.slots[i].present = true;
    list.open(4);
    Event event;
    int ticks = 0;
    while (!list.arrive(1, event)) assert(++ticks < 100);
    assert(list.focused == 4);

    // The first input tick puts the second item in front and unrolls its label.
    const auto all = [](int, spectrobes::Point) { return false; };
    list.input({}, true, ListCarousel::none, all);
    assert(list.front == 4 && list.slots[4].label.playing && !list.slots[4].index);

    // Tapping the front model chooses it. Tapping another turns it to the front.
    const auto tap = [&](int wanted) {
        const auto hit = [&](int slot, spectrobes::Point) { return slot == wanted; };
        Input touch;
        touch.pen = {100, 100};
        touch.touched = true;
        list.input(touch, true, ListCarousel::none, hit);
        touch.touched = false, touch.released = true;
        return list.input(touch, true, ListCarousel::none, hit);
    };
    assert(tap(4) == Event::chosen);
    list.input({}, true, ListCarousel::none, all);
    assert(tap(1) == Event::turnStarted);
    for (ticks = 0; list.front != 1 || list.motion != ListCarousel::Motion::begin; ++ticks) {
        assert(ticks < 100);
        list.input({}, true, ListCarousel::none, all);
    }
    assert(!list.slots[1].index && list.slots[1].radius == ListCarousel::restRadius);

    ListEntrance entrance;
    for (ticks = 1; !entrance.appear(); ++ticks) {}
    assert(ticks == 17);
    for (ticks = 1; !entrance.vanish(); ++ticks) {}
    assert(ticks == 2);
}
