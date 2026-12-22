// The child Spectrobe on the map (overlay 1).
#pragma once

#include <cassert>
#include <vector>

#include "../game/map/partner.hpp"

namespace partner_test {
using namespace spectrobes;

struct Host {
    std::vector<int> events, chances;
    std::optional<int> below, above;
    size_t next = 0;
    int random(int limit) { return events.insert(events.end(), {1, limit}), chances.at(next++); }
    void sound(int id) { events.insert(events.end(), {2, id}); }
    void stopSound(int id) { events.insert(events.end(), {3, id}); }
    void show(int clip) { events.insert(events.end(), {4, clip}); }
    std::optional<int> ground(Vector3 p, bool up) {
        events.insert(events.end(), {5, up, p.x, p.y, p.z});
        return up ? above : below;
    }
};

inline void testPartner() {
    std::array<int16_t, 129> arctangent{};
    const RadianTable table{arctangent.data()};
    std::array<Vector3, 16> trail{};
    std::array<bool, 16> valid{};
    map::Partner partner;
    map::Partner::Map map;
    map.trail = &trail, map.valid = &valid;
    trail[0] = {40960, 0, 0}, valid[0] = true;
    Host host;
    // It speeds up to its pace, and drops the place once it is near.
    for (int i = 0; i < 60; ++i) partner.update(map, {}, 4096, {0, 0}, table, host);
    assert(partner.clip == 5 + 8 && partner.speed == 42 * 9 && valid[0]);
    while (valid[0]) partner.update(map, {}, 4096, {0, 0}, table, host);
    assert(partner.trail == 1 && partner.position.x > 40960 - 8192 - 400);
    // The first body plays an ending after the search.
    partner = {}, map.searches = true, host.events.clear();
    partner.update(map, {}, 4096, {0, 0}, table, host);
    assert(partner.searching && partner.clip == 1);  // the first frame keeps the old clip
    for (auto mark : {map::ClipMark{4, 2}, map::ClipMark{}}) partner.update(map, mark, 4096, {0, 0}, table, host);
    assert(partner.clip == 18);
    map.searches = false;
    for (auto mark : {map::ClipMark{27, 3}, map::ClipMark{4, 3}}) partner.update(map, mark, 4096, {0, 0}, table, host);
    assert(!partner.searching && partner.state == 2);
}
} // namespace partner_test

#ifdef REFERENCE_TEST
// `v` is the partner and what it reads, both changed in place; see partner_reference.py for the order.
extern "C" int partnerUpdate(int* v, int* trail, uint8_t* valid, const int16_t* arctangent, int* model, int* events) {
    using namespace spectrobes;
    map::Partner p;
    partner_test::Host host;
    p.body = unsigned(v[0]), p.position = {v[1], v[2], v[3]}, p.speed = v[4], p.moving = v[5], p.searching = v[6];
    p.facing = v[7], p.shown = uint16_t(v[8]), p.clip = uint16_t(v[9]), p.trail = uint16_t(v[10]);
    p.state = uint16_t(v[11]), p.count = uint16_t(v[12]);
    std::array<Vector3, 16> places;
    std::array<bool, 16> known;
    for (unsigned i = 0; i < 16; ++i) places[i] = {trail[3 * i], trail[3 * i + 1], trail[3 * i + 2]}, known[i] = valid[i];
    map::Partner::Map m{{v[13], v[14], v[15]}, &places, &known, uint16_t(v[16]), v[17] != 0, v[18] != 0, v[19] != 0, v[20] != 0};
    if (v[26]) host.below = v[27];
    if (v[28]) host.above = v[29];
    host.chances = {v[30]};
    const auto shown = p.update(m, {uint16_t(v[21]), uint16_t(v[22])}, v[23], {v[24], v[25]}, RadianTable{arctangent}, host);
    map::Partner::Circle circle{v[31] != 0, {v[32], v[33]}};
    if (!m.still && v[34]) {
        const auto pen = v[35] ? std::optional<Point>({v[36], v[37]}) : std::nullopt;
        const auto at = v[39] ? std::optional<Point>({v[40], v[41]}) : std::nullopt;
        p.call(pen, v[38], at, m.searches, circle, host);
    }
    v[1] = p.position.x, v[2] = p.position.y, v[3] = p.position.z, v[4] = p.speed, v[5] = p.moving, v[6] = p.searching;
    v[7] = p.facing, v[8] = p.shown, v[9] = p.clip, v[10] = p.trail, v[11] = p.state, v[12] = p.count;
    v[31] = circle.held, v[32] = circle.at.x, v[33] = circle.at.y;
    for (unsigned i = 0; i < 16; ++i) valid[i] = known[i];
    const int out[] = {shown.heading, shown.body.x, shown.body.y, shown.body.z, shown.shadow.x, shown.shadow.y, shown.shadow.z};
    std::copy(std::begin(out), std::end(out), model);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
#endif
