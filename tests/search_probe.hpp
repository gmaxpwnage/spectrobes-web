#pragma once

#include <cassert>
#include <cstring>

#include "../game/map/search.hpp"

namespace search_test {

using namespace spectrobes;
using namespace spectrobes::map;

struct Host {
    const int* points = nullptr; // Height, x, y and visibility of every mark.
    int played = 0, shown = 0;
    int projected = 0;

    int markHeight(unsigned index) {
        projected = int(index);
        return points ? points[4 * index] : 0;
    }
    ScreenPoint project(Vector3) {
        if (!points) return {{100, 100}, true};
        const int* p = points + 4 * projected;
        return {{p[1], p[2]}, bool(p[3])};
    }
    void sound(int id) { played = played * 100 + id; }
    void message(int id) { shown = id; }
};

inline void testSearch() {
    const std::vector<ItemKind> kinds{{-1, -1}, {1, 0}, {0, -1}};
    assert(kinds[0].bury(39).pack() == (39 | 0xC000) && kinds[0].bury(5).pack() == (5 | 0x4000));
    assert(kinds[1].bury(7).pack() == (7 | 0x3800) && kinds[2].bury(7).pack() == 7);

    std::vector<BuriedItem> items{{{0, 0, 2048}, 2, 7, 1}, {{0, 0, 900000}, 2, 8, 1}};
    Save save;
    Field field;
    Host host;
    SearchPulse pulse;
    pulse.active = true;
    pulse.range = searchRange(3);
    pulse.senses = 1;
    pulse.modelRadius = 8192;
    auto tick = [&](std::optional<Point> tap) {
        pulse.tick(save, field, items, kinds, {}, 0, false, true, tap, host);
    };
    int ticks = 0;
    while (!pulse.full) {
        assert(++ticks < 50);
        tick({});
    }
    assert(pulse.marks[0].visible && !pulse.marks[1].visible);
    tick(Point{120, 100});
    assert(field.request == Exit::idle);
    tick(Point{104, 96});
    assert(field.request == Exit::excavation && save.find == 7 && save.dug[0] == 1 && pulse.chosen == 0);
    tick({}); // The request ends the search, and the ring shrinks again.
    assert(!pulse.active && host.played == SearchPulse::endSound && !pulse.marks[0].visible);
}

#ifdef REFERENCE_TEST
// v holds the pulse in the order of `STATE` in search_reference.py.
extern "C" void searchTick(int* v, int* marks, uint32_t* objects, int count, const int8_t* kinds,
                           const int* points, const int* in, uint32_t* dug, int* out) {
    SearchPulse pulse;
    pulse.active = v[0], pulse.found = v[1], pulse.full = v[2];
    pulse.center = {v[3], v[4], v[5]};
    pulse.scale = v[6], pulse.range = v[7], pulse.senses = v[8], pulse.modelRadius = v[9];
    for (int i = 0; i < 3; ++i) pulse.waves[i] = {uint16_t(v[10 + 3 * i]), v[11 + 3 * i], v[12 + 3 * i]};
    pulse.chosen = v[19];
    std::vector<BuriedItem> items;
    for (int i = 0; i < count; ++i) {
        pulse.marks.push_back({bool(marks[3 * i]), {marks[3 * i + 1], marks[3 * i + 2]}});
        ObjectState words;
        std::memcpy(words.data(), objects + 5 * i, sizeof words);
        items.push_back(BuriedItem::from(words));
    }
    std::vector<ItemKind> rows;
    for (int i = 0; i < 8; ++i) rows.push_back({kinds[4 * i + 2], kinds[4 * i + 3]});
    Save save;
    Field field;
    Host host;
    host.points = points;
    field.request = Exit(in[0]);
    save.digs = uint16_t(in[9]);
    std::memcpy(save.dug.data(), dug, 16);
    std::optional<Point> tap;
    if (in[6]) tap = Point{in[7], in[8]};
    pulse.tick(save, field, items, rows, {in[1], in[2], in[3]}, in[4], in[5], in[10], tap, host);
    v[0] = pulse.active, v[1] = pulse.found, v[2] = pulse.full;
    v[3] = pulse.center.x, v[4] = pulse.center.y, v[5] = pulse.center.z, v[6] = pulse.scale;
    for (int i = 0; i < 3; ++i) {
        v[10 + 3 * i] = pulse.waves[i].delay;
        v[11 + 3 * i] = pulse.waves[i].opacity;
        v[12 + 3 * i] = pulse.waves[i].height;
    }
    v[19] = pulse.chosen;
    for (int i = 0; i < count; ++i) {
        marks[3 * i] = pulse.marks[i].visible;
        marks[3 * i + 1] = pulse.marks[i].pixel.x;
        marks[3 * i + 2] = pulse.marks[i].pixel.y;
    }
    std::memcpy(dug, save.dug.data(), 16);
    out[0] = int(field.request), out[1] = save.digs, out[2] = save.find, out[3] = host.played, out[4] = host.shown;
}
extern "C" int searchRangeFor(unsigned rank) { return searchRange(rank); }
#endif

} // namespace search_test
