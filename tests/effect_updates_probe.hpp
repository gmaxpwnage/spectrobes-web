// The updates of the effects in a battle (overlay 4).
#pragma once

#include <cassert>

#include "../game/battle/effect_updates.hpp"

namespace effect_updates_test {
using namespace spectrobes::battle;
struct Host {
    int sound = 0, bank = 0;
    uint32_t started = 0;
    void playSound(int number, int id) { bank = number, sound = id; }
    void burst(uint32_t definition) { started = definition; }
};

inline void testEffectUpdates() {
    std::vector<int32_t> sine(1024);
    sine[0] = 0x100000, sine[256] = 0x10000000;
    std::vector<uint8_t> atan(512);
    Actor actor;
    Unit owner;
    CameraRig camera(0);
    Host host;
    EffectUpdate<Host> update{actor, &owner, true, true, nullptr, false, camera, {atan.data(), sine.data()}, 0, host};
    assert(update.run(0x020B0BA0) && actor.velocity.x == 64 && actor.velocity.y == 16384 && actor.offset.y == 8192);
    owner.action = 16;
    assert(update.run(0x020AF248) && !actor.retire);
    owner.action = 15;
    assert(update.run(0x020AF248) && actor.retire);
    for (int i = 0; i < 6; ++i) assert(!host.sound && update.run(0x020AC5E0));
    assert(host.sound == 86);
    actor.scale = {};
    assert(update.run(0x020B2D50) && host.started == 0x020F4508 && host.sound == 91);
    assert(!update.run(0x020AC5E4));
}
} // namespace effect_updates_test

#ifdef REFERENCE_TEST
// 32 fields of the effect, then of its surroundings
extern "C" int effectUpdate(uint32_t tag, int* p, const int* q, const uint8_t* atan, const int32_t* sine, int* events) {
    using namespace spectrobes::battle;
    Actor a;
    int *const fields[] = {&a.direction, &a.velocity.x, &a.velocity.y, &a.vertical, &a.offset.x, &a.offset.z, &a.offset.y, &a.center.x,
                           &a.center.y, &a.altitude, &a.rotation[0].velocity, &a.rotation[0].angle, &a.rotation[1].angle,
                           &a.rotation[2].angle, &a.scale.x, &a.scale.y, &a.scale.z, &a.radius};
    int n = 0;
    for (int* field : fields) *field = p[n++];
    a.effectValue = p[n++], a.lifetime = p[n++], a.modelFlags = p[n++], a.pending = p[n++], a.retire = p[n++];
    Unit owner, target;
    owner.offset = {q[0], q[2], q[1]}, owner.center = {q[3], q[4]}, owner.altitude = q[5];
    for (int i = 0; i < 3; ++i) owner.rotation[i].angle = q[6 + i];
    owner.action = q[9], owner.timers[0] = q[10], owner.timers[1] = q[11], owner.present = q[12];
    target.center = {q[15], q[16]};
    CameraRig camera(0);
    camera.orbit.pitch = q[18], camera.orbit.yaw = q[19];
    effect_updates_test::Host host;
    EffectUpdate<effect_updates_test::Host> update{a, &owner, q[13] != 0, q[14] != 0, q[20] ? &target : nullptr, q[17] != 0 && q[20],
                                                    camera, {atan, sine}, q[21], host};
    if (!update.run(tag)) return -1;
    n = 0;
    for (int* field : fields) p[n++] = *field;
    p[n++] = a.effectValue, p[n++] = a.lifetime, p[n++] = a.modelFlags, p[n++] = a.pending, p[n++] = a.retire;
    events[0] = host.bank, events[1] = host.sound, events[2] = host.started;
    return n;
}
#endif
