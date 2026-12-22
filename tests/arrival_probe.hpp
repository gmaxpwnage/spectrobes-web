// Where the player and the partner stand when the map begins (overlay 1).
#pragma once

#include <cassert>
#include <iterator>
#include <set>

#include "../game/map/arrival.hpp"

namespace arrival_test {
using namespace spectrobes;

inline void testArrival() {
    map::Ground ground;
    ground.materials = {{7, 0, 0, 0}, {9, 0, 0, 0}};
    ground.regions = {{0, 0, 0, 0, {{{0, 5, 0}, {8192, 5, 0}, {0, 5, 8192}, 0}, {{0, 5, 0}, {0, 5, 8192}, {8192, 5, 0}, 1}}}};
    const auto door = map::Arrival::entrance(ground, 9);
    assert(door && door->x == 2048 && door->z == 2048 && !map::Arrival::entrance(ground, 8));

    std::set<unsigned> flags{228};
    const auto flag = [&](unsigned event) { return flags.count(event) != 0; };
    map::Arrival::Saved saved;
    saved.before = 26, saved.entrance = 9;
    map::CameraRig camera;
    map::Field field;
    const auto arrival = map::Arrival::player(saved, {}, ground, flag, camera, field);
    assert(arrival.settles && arrival.position.z == 2048 + 28672 && !arrival.heading && saved.position.y == 0);
    flags = {167};
    saved.event = 170;
    assert(map::Arrival::partner(saved, {}, true, flag).x == 67584);
    flags.insert(168);
    assert(map::Arrival::partner(saved, {1, 2, 3}, false, flag).x == 1);
}
} // namespace arrival_test

#ifdef REFERENCE_TEST
// v: before, event, entrance, position (3), heading, eye (3), target (3), partner (3), distance of the camera,
// height of the model, place so far (3), its heading: 21 numbers. `flags` holds a byte for each event.
// Returns 0 without a ground, else 1, or 2 if the player is not above it.
extern "C" int arrivalRun(const uint8_t* file, int size, int variant, const uint8_t* angles, const int* v,
                          const uint8_t* flags, int* out) {
    using namespace spectrobes;
    const auto ground = map::Ground::load({file, size_t(size)}, unsigned(variant), {angles, 258});
    if (!ground) return 0;
    const auto vector = [](const int* a) { return Vector3{a[0], a[1], a[2]}; };
    const auto flag = [&](unsigned event) { return flags[event] != 0; };
    map::Arrival::Saved saved{unsigned(v[0]), uint16_t(v[1]), uint32_t(v[2]), vector(v + 3), uint16_t(v[6]),
                              vector(v + 7), vector(v + 10), vector(v + 13)};
    map::CameraRig camera;
    camera.distance = v[16];
    map::Field field;
    auto arrival = map::Arrival::player(saved, vector(v + 18), *ground, flag, camera, field);
    int result = 1;
    if (arrival.settles && !map::Arrival::settle(arrival.position, v[17], *ground)) result = 2;
    const auto partner = map::Arrival::partner(saved, arrival.position, arrival.keepsPartner, flag);
    const auto &p = arrival.position, &s = saved.position, &c = camera.destination;
    const int row[] = {p.x, p.y, p.z, arrival.heading.value_or(uint16_t(v[21])), arrival.keepsPartner, arrival.clearsSurface,
                       arrival.visible, s.x, s.y, s.z, camera.pan, camera.remaining, c.x, c.y, c.z, camera.alternate,
                       field.eye.x, field.eye.y, field.eye.z, field.shopFocus.x, field.shopFocus.y, field.shopFocus.z,
                       partner.x, partner.y, partner.z};
    std::copy(std::begin(row), std::end(row), out);
    return result;
}
#endif
