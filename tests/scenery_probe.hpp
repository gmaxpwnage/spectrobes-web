// The beams, rings and devices of the rooms (overlay 1).
#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

#include "../game/map/scenery.hpp"

namespace scenery_test {
using namespace spectrobes;

inline void testScenery() {
    std::vector<int16_t> sine(8192);
    for (size_t i = 0; i < 8192; i += 2) sine[i + 1] = 4096;
    std::vector<unsigned> hidden;
    map::Scenery scenery;
    const auto room = map::RoomScenery::of(0x3300);
    scenery.enter(room, sine.data(), [](unsigned) { return false; }, hidden);
    assert(scenery.device.present && !scenery.beam.present && hidden.empty() && scenery.foot.x == 204800 - 102400);
    scenery.enter(room, sine.data(), [](unsigned) { return true; }, hidden);
    assert(!scenery.device.present && scenery.rings.present && hidden == std::vector<unsigned>{10});
    const auto flat = [](int) { return map::RollingFloor::Offset{0, 100, 0}; };
    assert(!scenery.update({}, flat) && scenery.beamScale == 0x333 && scenery.ringTurns[1] == 65536 - 91);
    assert(scenery.update(10, flat) && !scenery.update(9, flat) && scenery.beamScale == 0x333 + 408 && !scenery.beamFrame);
    assert(scenery.beam.shown.z == -581632 - 100 && scenery.rings.shown.z == -581632 + 100);
    assert(map::RoomScenery::of(0x1200).pieces.empty());
}
} // namespace scenery_test

#ifdef REFERENCE_TEST
// Enters `room` and runs `frames` updates. `leaving` and the offsets of the floor (four words: the z asked
// for is written back to the first) are given for each frame.
extern "C" int sceneryRun(int room, const int16_t* sine, const uint8_t* flags, int frames, const int* leaving,
                          const int* offsets, int* asked, int* out, int* hiddenOut) {
    using namespace spectrobes;
    map::Scenery s;
    std::vector<unsigned> hidden;
    const auto scenery = map::RoomScenery::of(uint16_t(room));
    s.enter(scenery, sine, [&](unsigned id) { return flags[id] != 0; }, hidden);
    std::copy(hidden.begin(), hidden.end(), hiddenOut);
    int* o = out;
    const auto put = [&](Vector3 v) { *o++ = v.x, *o++ = v.y, *o++ = v.z; };
    for (int i = 0; i <= frames; ++i) {
        bool sound = false;
        if (i) {
            const int* row = offsets + 3 * (i - 1);
            sound = s.update(leaving[i - 1] < 0 ? std::nullopt : std::optional<int>(leaving[i - 1]), [&](int z) {
                *asked++ = z;
                return map::RollingFloor::Offset{row[0], row[1], uint16_t(row[2])};
            });
        }
        *o++ = s.device.present, *o++ = s.rings.present, *o++ = s.beam.present, *o++ = sound;
        put(s.device.present ? s.device.shown : s.ringPlaces[0]), put(s.ringPlaces[1]), put(s.beam.shown), put(s.foot);
        *o++ = s.device.present ? s.device.turn : s.ringTurns[0], *o++ = s.ringTurns[1];
        *o++ = s.beam.present ? s.beamFrame : -1, *o++ = s.beam.present ? s.beamScale : -1, *o++ = s.beamTilt;
    }
    return int(hidden.size()) | (scenery.leaksBeam ? 256 : 0);
}
extern "C" const char* sceneryMachine(int i, int* rule) {
    const auto& machine = spectrobes::map::RoomScenery::machines[i];
    rule[0] = machine.event, rule[1] = machine.shown;
    return machine.material;
}
extern "C" void sceneryFiles(int* out) {
    using S = spectrobes::map::Scenery;
    for (int file : S::ringFiles) *out++ = file;
    for (int file : S::beamFiles) *out++ = file;
    for (const auto& files : {S::deviceFiles, S::gateFiles, S::openGateFiles})
        for (int file : files) *out++ = file;
}
#endif
