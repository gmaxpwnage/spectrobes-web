// How the planets stand when the selection opens.
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/planets/planet_screen.hpp"

namespace planet_bodies_test {
inline void testPlanetBodies() {
    using namespace spectrobes;
    std::vector<int16_t> sines(8192);
    for (int i = 0; i < 4096; ++i) sines[2 * i + 1] = 4096;
    AngleTables angles{};
    angles.sinCos = sines.data();
    std::array<planet::Body, 10> bodies{};
    planet::arrangeBodies(bodies, angles, true);
    assert(bodies[5].position.z == 380 * 4096 && bodies[7].position.z == 381 * 4096);
    assert(bodies[9].position.x == 500 * 4096 && bodies[9].position.z == 440 * 4096 && bodies[9].roll == 0x3FFC);
}
} // namespace planet_bodies_test

#ifdef REFERENCE_TEST
// The bodies in the game's layout, with addresses for parents
extern "C" void planetBodiesArrange(uint8_t* record, uint32_t address, const int16_t* sines, int event269) {
    using namespace spectrobes;
    AngleTables angles{};
    angles.sinCos = sines;
    std::array<planet::Body, 10> bodies{};
    for (int i = 0; i < 10; ++i) {
        std::memcpy(&bodies[i].centre, record + 64 * i + 12, 12);
        std::memcpy(&bodies[i].tilt, record + 64 * i + 0x32, 2);
    }
    planet::arrangeBodies(bodies, angles, event269);
    for (int i = 0; i < 10; ++i) {
        const auto& b = bodies[i];
        auto put = [&](int to, const auto& value) { std::memcpy(record + 64 * i + to, &value, sizeof value); };
        put(0, b.position), put(12, b.centre), put(0x18, uint32_t(b.parent < 0 ? 0 : address + 64 * b.parent)), put(0x1C, b.radius);
        put(0x30, b.angle), put(0x32, b.tilt), put(0x36, b.roll);
    }
}
#endif
