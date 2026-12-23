#pragma once

#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>
#include "../game/story/credits_flight.hpp"

namespace credits_flight_test {
using namespace spectrobes::credits;

inline void testCreditsFlight() {
    std::vector<int16_t> sinCos(8192);
    const double turn = 2 * 3.14159265358979323846;
    for (int i = 0; i < 4096; ++i) {
        sinCos[2 * i] = int16_t(std::lround(std::sin(i * turn / 4096) * 4096));
        sinCos[2 * i + 1] = int16_t(std::lround(std::cos(i * turn / 4096) * 4096));
    }
    std::vector<int16_t> arctangent(129);
    for (int i = 0; i < 129; ++i) arctangent[i] = int16_t(std::lround(std::atan(i / 128.0) / turn * 65536));
    const spectrobes::AngleTables angles{arctangent.data(), sinCos.data()};
    Flight f;
    int loads = 0;
    const Host host{[&] { ++loads; }};
    frame(f, 1019999, angles, host);
    assert(f.state == 0 && f.next == 0);
    frame(f, 1020000, angles, host);
    assert(f.state == 1 && f.next == 1);
    f.index = -1;
    frame(f, 0, angles, host);
    assert(f.state == 2 && f.index == 0 && f.model == 10 && f.position.z == 1392640 && loads == 1);
    // Facing straight ahead, the flight comes toward the camera by 2867 a frame.
    frame(f, 0, angles, host);
    assert(f.position.x == -20480 && f.position.y == 409600 && f.position.z == 1392640 - 2867);
    f.position.z = -73728 + 2866;
    fly(f, angles);
    assert(f.state == 0);

    // A particle in mode 2 goes ahead by 2458 along z; its trail points back.
    Particle particle;
    particle.mode = 2, particle.length = 4;
    moveParticle(particle, Scene{}, angles);
    assert(particle.position.z == 2458 && particle.trail[2] == -2458 * 4);
    // Gone its range, a kind 3 particle is scattered around its origin.
    particle.kind = 3, particle.range = 1000, particle.spread = 100, particle.origin = {5000, 0, 0};
    keepParticle(particle, Scene{}, [] { return uint16_t(1234); }, angles);
    const int gone = spectrobes::vectorDistance({particle.position.x, particle.position.y, particle.position.z},
                                                {5000, 0, 0});
    assert(gone >= 99 && gone <= 1601 && particle.origin.x == 5000);

    // Phase 3 turns to the other side and waits; a repeated draw is drawn again.
    Scene swing;
    swing.phase = 3, swing.swingSide = 1, swing.anchor.y = 30000;
    uint16_t ticks = 7;
    const auto timer = [&] { return ticks; };
    swing.lastRandom = creditsRandom(swing.lastRandom, 5010, timer);
    ticks = 8;
    swingAnchor(swing, angles, timer);
    assert(swing.swingSide == 2 && swing.phase == 1 && swing.timer >= 6680 && swing.timer < 6680 + 5010);
    assert(swing.anchor.z == 24576 && swing.anchor.y == 30000);

    // Phase 2 of the nod raises the anchor 492 a step on side 1.
    Scene nod;
    nod.phase = 2, nod.nodSide = 1, nod.tilt = 58422, nod.anchor.y = 30000;
    nodAnchor(nod, angles, timer);
    assert(nod.anchor.y == 30492 && nod.phase == 2 && nod.shownTilt == 58422);

    // The bob turns around above 50.
    Scene bob;
    bob.rising = 1, bob.count = 50;
    bobAnchor(bob, angles);
    assert(bob.anchor.y == 37 && bob.rising == 0 && bob.count == 50);

    // The path flight takes the next point once it reaches the target.
    const PathPoint path[3] = {{1, 0, 0, 1000}, {1, 0, 0, 5000}, {-1, 0, 0, 9000}};
    Scene flight;
    flight.speed = 1000, flight.flags = 0x60, flight.target = {0, 0, 1000};
    flyPath(flight, path, angles);
    assert(flight.anchor.z == 1000 && flight.at == 1 && flight.target.z == 5000 && flight.flags == 0x60);

    // Rounding of the software floats, and their saturation.
    assert(detail::ratio(4096, 8192) == 2048 && detail::ratio(-4096, 8192) == -2048 && detail::ratio(1, 0) == -1);
    assert(detail::floatToInteger(-2.75f) == -2 && detail::floatToInteger(1e20f) == INT32_MAX);
    // A target straight to the side turns the anchor 728 a step.
    Scene steering;
    steering.speed = 4096, steering.target = {0, 0, 0}, steering.anchor = {0, 0, -40960};
    steering.turn = 8000;
    steer(steering, angles);
    assert(steering.turnTarget == 0 && steering.turn == 8000 - 728 && steering.turnWay == -1 && steering.roll == 6552);

    // Scene 1's setup only stops and waits; scene 14 starts the opening.
    std::array<Particle, 70> swarm{};
    std::array<Model, 4> models{};
    spectrobes::SceneCamera camera;
    SetupHost setupHost;
    int modelLoads = 0;
    setupHost.loadModel = [&] { ++modelLoads; };
    Scene setting;
    setting.scene = 1, setting.speed = 900, setting.flags = 0xFF;
    setupScene(setting, swarm, models, camera, angles, setupHost);
    assert(setting.speed == 0 && setting.flags == 0x41 && setting.timer == 10020);
    setting.scene = 14, setting.anchor = {-5, 0, 0};
    setupScene(setting, swarm, models, camera, angles, setupHost);
    assert(modelLoads == 1 && setting.opening == 1 && setting.pathAddress == 0x020DB340 && setting.swingSide == 1);
    assert(setting.target.x == 90112 && models[1].anchor.z == 819200 && swarm[69].mode == 5);

    // Each particle takes 18 writes, and its trail is cleared.
    swarm[3].trail = {5, -6, 7};
    int writes = 0;
    drawParticles(swarm, [&](uint32_t, uint32_t) { ++writes; });
    assert(writes == 70 * 18 && swarm[3].trail[0] == 0 && swarm[3].trail[2] == 0);
}
} // namespace credits_flight_test

#ifdef REFERENCE_TEST
// The flight as 15 values: state, next, index, tilt, turn, the place, the
// two copies, the model. Returns the number of model loads.
extern "C" int creditsFlightRun(int* v, long long elapsed, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Flight f;
    f.state = uint8_t(v[0]), f.next = uint16_t(v[1]), f.index = v[2], f.tilt = uint16_t(v[3]), f.turn = uint16_t(v[4]);
    f.position = {v[5], v[6], v[7]}, f.copyA = {v[8], v[9], v[10]}, f.copyB = {v[11], v[12], v[13]};
    f.model = uint8_t(v[14]);
    int loads = 0;
    frame(f, elapsed, {nullptr, sinCos}, Host{[&] { ++loads; }});
    const int out[15] = {f.state, f.next, f.index, f.tilt, f.turn, f.position.x, f.position.y, f.position.z,
                         f.copyA.x, f.copyA.y, f.copyA.z, f.copyB.x, f.copyB.y, f.copyB.z, f.model};
    for (unsigned i = 0; i < 15; ++i) v[i] = out[i];
    return loads;
}

// The particle as 16 values (origin, position, trail, range, spread, kind,
// mode, turn, tilt, length) and the scene as 11 (tilt, turn, anchor, eye,
// look). Operation 0 moves it, 1 keeps it within its range.
extern "C" void creditsParticleRun(int* v, const int* scene, int operation, int timer, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Particle p;
    p.origin = {v[0], v[1], v[2]}, p.position = {v[3], v[4], v[5]};
    p.trail = {int16_t(v[6]), int16_t(v[7]), int16_t(v[8])};
    p.range = v[9], p.spread = v[10], p.kind = uint16_t(v[11]), p.mode = uint16_t(v[12]);
    p.turn = uint16_t(v[13]), p.tilt = uint16_t(v[14]), p.length = v[15];
    Scene s;
    s.tilt = uint16_t(scene[0]), s.turn = uint16_t(scene[1]);
    s.anchor = {scene[2], scene[3], scene[4]}, s.rig.eye = {scene[5], scene[6], scene[7]}, s.rig.look = {scene[8], scene[9], scene[10]};
    const spectrobes::AngleTables angles{nullptr, sinCos};
    if (operation == 0)
        moveParticle(p, s, angles);
    else
        keepParticle(p, s, [timer] { return uint16_t(timer); }, angles);
    const int out[16] = {p.origin.x, p.origin.y, p.origin.z, p.position.x, p.position.y, p.position.z,
                         p.trail[0], p.trail[1], p.trail[2], p.range, p.spread, p.kind, p.mode, p.turn, p.tilt, p.length};
    for (unsigned i = 0; i < 16; ++i) v[i] = out[i];
}

// The swing as 15 values: turn, swing, side, wobble, timer, phase, passed,
// settle, the anchor, rest, the last random value, scene, frame state.
// `ticks` are the timer's readings in turn; returns how many were read.
extern "C" int creditsSwingRun(int* v, const uint16_t* ticks, int count, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    s.turn = uint16_t(v[0]), s.roll = uint16_t(v[1]), s.swingSide = uint16_t(v[2]), s.wobble = uint16_t(v[3]);
    s.timer = v[4], s.phase = v[5], s.passed = uint8_t(v[6]), s.settle = uint8_t(v[7]);
    s.anchor = {v[8], v[9], v[10]}, s.target.y = v[11], s.lastRandom = uint32_t(v[12]);
    s.scene = uint8_t(v[13]), s.frameState = uint8_t(v[14]);
    int read = 0;
    swingAnchor(s, {nullptr, sinCos}, [&]() -> uint16_t { return ticks[read < count ? read++ : (read++, count - 1)]; });
    const int out[15] = {s.turn, s.roll, s.swingSide, s.wobble, s.timer, s.phase, s.passed, s.settle, s.anchor.x,
                         s.anchor.y, s.anchor.z, s.target.y, int(s.lastRandom), s.scene, s.frameState};
    for (unsigned i = 0; i < 15; ++i) v[i] = out[i];
    return read;
}

// The nod as 11 values: tilt, side, timer, phase, the anchor, the last
// random value, scene, frame state and the shown tilt.
extern "C" int creditsNodRun(int* v, const uint16_t* ticks, int count, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene n;
    n.tilt = uint16_t(v[0]), n.nodSide = uint16_t(v[1]), n.timer = v[2], n.phase = v[3];
    n.anchor = {v[4], v[5], v[6]}, n.lastRandom = uint32_t(v[7]), n.scene = uint8_t(v[8]);
    n.frameState = uint8_t(v[9]), n.shownTilt = uint16_t(v[10]);
    int read = 0;
    nodAnchor(n, {nullptr, sinCos}, [&]() -> uint16_t { return ticks[read < count ? read++ : (read++, count - 1)]; });
    const int out[11] = {n.tilt, n.nodSide, n.timer, n.phase, n.anchor.x, n.anchor.y, n.anchor.z, int(n.lastRandom),
                         n.scene, n.frameState, n.shownTilt};
    for (unsigned i = 0; i < 11; ++i) v[i] = out[i];
    return read;
}

// The speed of the path flight: 8 values (speed, flags, the anchor and
// the target); operation 0 brakes, 1 accelerates. Returns 1 when the
// scene's setup ran.
extern "C" int creditsSpeedRun(int* v, int operation) {
    using namespace spectrobes::credits;
    Scene f;
    f.speed = v[0], f.flags = uint32_t(v[1]), f.anchor = {v[2], v[3], v[4]}, f.target = {v[5], v[6], v[7]};
    int started = 0;
    if (operation == 0)
        brake(f, [&] { ++started; });
    else
        accelerate(f);
    v[0] = f.speed, v[1] = int(f.flags);
    return started;
}

// The steering as 18 values: tilt, turn, roll, the tilt's and turn's
// targets, the ways of tilting and turning, speed, flags, the anchor, the
// target, rest, and the shown tilt and turn.
extern "C" void creditsSteerRun(int* v, const int16_t* arctangent, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    s.tilt = uint16_t(v[0]), s.turn = uint16_t(v[1]), s.roll = uint16_t(v[2]);
    s.tiltTarget = uint16_t(v[3]), s.turnTarget = uint16_t(v[4]), s.tiltWay = int8_t(v[5]), s.turnWay = int8_t(v[6]);
    s.speed = v[7], s.flags = uint32_t(v[8]), s.anchor = {v[9], v[10], v[11]}, s.target = {v[12], v[13], v[14]};
    s.target.y = v[15], s.shownTilt = uint16_t(v[16]), s.shownTurn = uint16_t(v[17]);
    steer(s, {arctangent, sinCos});
    const int out[18] = {s.tilt, s.turn, s.roll, s.tiltTarget, s.turnTarget, s.tiltWay, s.turnWay, s.speed,
                         int(s.flags), s.anchor.x, s.anchor.y, s.anchor.z, s.target.x, s.target.y, s.target.z,
                         s.target.y, s.shownTilt, s.shownTurn};
    for (unsigned i = 0; i < 18; ++i) v[i] = out[i];
}

namespace credits_flight_test {
// The scene as 40 values, in the order of the comparison's layout.
inline void loadScene(spectrobes::credits::Scene& s, const int* v) {
    s.tilt = uint16_t(v[0]), s.turn = uint16_t(v[1]), s.roll = uint16_t(v[2]);
    s.tiltTarget = uint16_t(v[3]), s.turnTarget = uint16_t(v[4]);
    s.turnWay = int8_t(v[5]), s.tiltWay = int8_t(v[6]), s.count = int8_t(v[7]), s.speed = v[8];
    s.anchor = {v[9], v[10], v[11]}, s.target = {v[12], v[13], v[14]}, s.flags = uint32_t(v[15]), s.timer = v[16];
    s.nodSide = uint16_t(v[17]), s.swingSide = uint16_t(v[18]), s.rising = v[19], s.at = std::size_t(v[20]);
    s.phase = v[21], s.passed = uint8_t(v[22]), s.settle = uint8_t(v[23]), s.wobble = uint16_t(v[24]);
    s.spin = uint16_t(v[25]), s.lastRandom = uint32_t(v[26]), s.rig.mode = uint8_t(v[27]);
    s.rig.eye = {v[28], v[29], v[30]}, s.rig.look = {v[31], v[32], v[33]}, s.ending = uint8_t(v[34]);
    s.viewMode = uint8_t(v[35]), s.shownTilt = uint16_t(v[36]), s.shownTurn = uint16_t(v[37]);
    s.scene = uint8_t(v[38]), s.frameState = uint8_t(v[39]);
}
inline void saveScene(const spectrobes::credits::Scene& s, int* v) {
    const int out[40] = {s.tilt, s.turn, s.roll, s.tiltTarget, s.turnTarget, s.turnWay, s.tiltWay, s.count, s.speed,
                         s.anchor.x, s.anchor.y, s.anchor.z, s.target.x, s.target.y, s.target.z, int(s.flags), s.timer,
                         s.nodSide, s.swingSide, s.rising, int(s.at), s.phase, s.passed, s.settle, s.wobble, s.spin,
                         int(s.lastRandom), s.rig.mode, s.rig.eye.x, s.rig.eye.y, s.rig.eye.z, s.rig.look.x, s.rig.look.y, s.rig.look.z,
                         s.ending, s.viewMode, s.shownTilt, s.shownTurn, s.scene, s.frameState};
    for (unsigned i = 0; i < 40; ++i) v[i] = out[i];
}
} // namespace credits_flight_test

// A frame of the scene: 40 values, 70 particles of 16 values, the path,
// the timer's readings and the pad's presses. Returns the readings taken;
// `setups` gets how many times the scene's setup ran.
extern "C" int creditsSceneRun(int* v, int* particles, const int* path, const uint16_t* ticks, int count,
                               int pressed, int* setups, const int16_t* arctangent, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    credits_flight_test::loadScene(s, v);
    std::array<Particle, 70> all;
    for (unsigned i = 0; i < 70; ++i) {
        const int* q = particles + 16 * i;
        Particle& p = all[i];
        p.origin = {q[0], q[1], q[2]}, p.position = {q[3], q[4], q[5]};
        p.trail = {int16_t(q[6]), int16_t(q[7]), int16_t(q[8])};
        p.range = q[9], p.spread = q[10], p.kind = uint16_t(q[11]), p.mode = uint16_t(q[12]);
        p.turn = uint16_t(q[13]), p.tilt = uint16_t(q[14]), p.length = q[15];
    }
    int read = 0;
    *setups = 0;
    SceneHost host;
    host.timer = [&]() -> uint16_t { return ticks[read < count ? read++ : (read++, count - 1)]; };
    host.startScene = [&] { ++*setups; };
    host.pressed = uint16_t(pressed);
    runScene(s, all, reinterpret_cast<const PathPoint*>(path), {arctangent, sinCos}, host);
    credits_flight_test::saveScene(s, v);
    for (unsigned i = 0; i < 70; ++i) {
        const Particle& p = all[i];
        const int out[16] = {p.origin.x, p.origin.y, p.origin.z, p.position.x, p.position.y, p.position.z,
                             p.trail[0], p.trail[1], p.trail[2], p.range, p.spread, p.kind, p.mode, p.turn, p.tilt,
                             p.length};
        for (unsigned j = 0; j < 16; ++j) particles[16 * i + j] = out[j];
    }
    return read;
}

namespace credits_flight_test {
// The scene camera's type, box, eye, target and up as 17 values.
inline void saveCamera(const spectrobes::SceneCamera& c, int* v) {
    const int out[17] = {int(c.type), c.box.top, c.box.bottom, c.box.left, c.box.right, c.box.nearZ, c.box.farZ,
                         c.box.scale, c.eye.x, c.eye.y, c.eye.z, c.target.x, c.target.y, c.target.z, c.up.x, c.up.y,
                         c.up.z};
    for (unsigned i = 0; i < 17; ++i) v[i] = out[i];
}
} // namespace credits_flight_test

// A camera mode: the scene's tilt, turn and anchor (5 values), the rig (19:
// modes, angle, eye, look, reaches, saved eye) and the camera (17). Returns
// how often the camera was built; `applied` gets it as it was built.
extern "C" int creditsCameraRun(int mode, const int* scene, int* rig, int* camera, int alternate, int* applied,
                                const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    s.tilt = uint16_t(scene[0]), s.turn = uint16_t(scene[1]), s.anchor = {scene[2], scene[3], scene[4]};
    Rig r;
    r.mode = uint8_t(rig[0]), r.altMode = uint8_t(rig[1]), r.angle = uint16_t(rig[2]);
    r.eye = {rig[3], rig[4], rig[5]}, r.look = {rig[6], rig[7], rig[8]};
    for (unsigned i = 0; i < 7; ++i) r.reach[i] = rig[9 + i];
    r.saved = {rig[16], rig[17], rig[18]};
    spectrobes::SceneCamera c;
    c.type = spectrobes::SceneCamera::Type(camera[0]);
    c.box = {camera[1], camera[2], camera[3], camera[4], camera[5], camera[6], camera[7]};
    c.eye = {camera[8], camera[9], camera[10]}, c.target = {camera[11], camera[12], camera[13]};
    c.up = {camera[14], camera[15], camera[16]};
    int built = 0;
    aimCamera(uint8_t(mode), s, r, c, alternate != 0, {nullptr, sinCos}, [&](const spectrobes::SceneCamera& now) {
        credits_flight_test::saveCamera(now, applied);
        ++built;
    });
    const int out[19] = {r.mode, r.altMode, r.angle, r.eye.x, r.eye.y, r.eye.z, r.look.x, r.look.y, r.look.z,
                         r.reach[0], r.reach[1], r.reach[2], r.reach[3], r.reach[4], r.reach[5], r.reach[6],
                         r.saved.x, r.saved.y, r.saved.z};
    for (unsigned i = 0; i < 19; ++i) rig[i] = out[i];
    credits_flight_test::saveCamera(c, camera);
    return built;
}

// The frame's camera and models: the scene (16 values: tilt, turn, anchor,
// shown tilt and turn, head, scale, position, shake), models 1 to 4 (15
// each: head, shown tilt and turn, scale, position, anchor, tilt, turn,
// roll), the rig (19) and the camera (17).
extern "C" int creditsFollowRun(int* scene, int* models, int* rig, int* camera, unsigned flags, int* applied,
                                const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    s.tilt = uint16_t(scene[0]), s.turn = uint16_t(scene[1]), s.anchor = {scene[2], scene[3], scene[4]};
    s.shownTilt = uint16_t(scene[5]), s.shownTurn = uint16_t(scene[6]), s.head = uint32_t(scene[7]);
    s.scale = {scene[8], scene[9], scene[10]}, s.position = {scene[11], scene[12], scene[13]};
    s.shakeX = scene[14], s.shakeY = scene[15];
    std::array<Model, 4> all;
    for (unsigned i = 0; i < 4; ++i) {
        const int* m = models + 15 * i;
        Model& o = all[i];
        o.head = uint32_t(m[0]), o.shownTilt = uint16_t(m[1]), o.shownTurn = uint16_t(m[2]);
        o.scale = {m[3], m[4], m[5]}, o.position = {m[6], m[7], m[8]}, o.anchor = {m[9], m[10], m[11]};
        o.tilt = uint16_t(m[12]), o.turn = uint16_t(m[13]), o.roll = uint16_t(m[14]);
    }
    Rig r;
    r.mode = uint8_t(rig[0]), r.altMode = uint8_t(rig[1]), r.angle = uint16_t(rig[2]);
    r.eye = {rig[3], rig[4], rig[5]}, r.look = {rig[6], rig[7], rig[8]};
    for (unsigned i = 0; i < 7; ++i) r.reach[i] = rig[9 + i];
    r.saved = {rig[16], rig[17], rig[18]};
    spectrobes::SceneCamera c;
    c.type = spectrobes::SceneCamera::Type(camera[0]);
    c.box = {camera[1], camera[2], camera[3], camera[4], camera[5], camera[6], camera[7]};
    c.eye = {camera[8], camera[9], camera[10]}, c.target = {camera[11], camera[12], camera[13]};
    c.up = {camera[14], camera[15], camera[16]};
    int built = 0;
    followFrame(s, all, r, c, flags, {nullptr, sinCos}, [&](const spectrobes::SceneCamera& now) {
        credits_flight_test::saveCamera(now, applied);
        ++built;
    });
    const int out[16] = {s.tilt, s.turn, s.anchor.x, s.anchor.y, s.anchor.z, s.shownTilt, s.shownTurn, int(s.head),
                         s.scale[0], s.scale[1], s.scale[2], s.position.x, s.position.y, s.position.z, s.shakeX,
                         s.shakeY};
    for (unsigned i = 0; i < 16; ++i) scene[i] = out[i];
    for (unsigned i = 0; i < 4; ++i) {
        const Model& o = all[i];
        const int m[15] = {int(o.head), o.shownTilt, o.shownTurn, o.scale[0], o.scale[1], o.scale[2], o.position.x,
                           o.position.y, o.position.z, o.anchor.x, o.anchor.y, o.anchor.z, o.tilt, o.turn, o.roll};
        for (unsigned j = 0; j < 15; ++j) models[15 * i + j] = m[j];
    }
    const int rout[19] = {r.mode, r.altMode, r.angle, r.eye.x, r.eye.y, r.eye.z, r.look.x, r.look.y, r.look.z,
                          r.reach[0], r.reach[1], r.reach[2], r.reach[3], r.reach[4], r.reach[5], r.reach[6],
                          r.saved.x, r.saved.y, r.saved.z};
    for (unsigned i = 0; i < 19; ++i) rig[i] = rout[i];
    credits_flight_test::saveCamera(c, camera);
    return built;
}

// A scene's setup: the scene (40 values, with the path as its address and
// record), 6 more (shown roll, head, view flags, model 1's head, shown tilt
// and turn), 70 particles of 16, the rig (19) and the camera (17, then the
// lens's sine and cosine). Returns the timer readings; `built` gets how
// often the camera was built.
// `more` (13 values) holds model 2's head, shown tilt and anchor, the
// scales of models 0 and 1, the view's model and the opening's phase;
// `loads` gets how often the opening loaded its model.
extern "C" int creditsSetupRun(int* v, int* extra, int* particles, int* rig, int* camera, unsigned pathAddress,
                               const uint16_t* ticks, int count, int* built, int* more, int* loads,
                               const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    credits_flight_test::loadScene(s, v);
    s.pathAddress = pathAddress;
    s.shownRoll = uint16_t(extra[0]), s.head = uint32_t(extra[1]), s.viewFlags = uint32_t(extra[2]);
    std::array<Model, 4> models;
    models[0].head = uint32_t(extra[3]), models[0].shownTilt = uint16_t(extra[4]), models[0].shownTurn = uint16_t(extra[5]);
    models[1].head = uint32_t(more[0]), models[1].shownTilt = uint16_t(more[1]);
    models[1].anchor = {more[2], more[3], more[4]};
    s.scale = {more[5], more[6], more[7]}, models[0].scale = {more[8], more[9], more[10]};
    s.viewModel = uint8_t(more[11]), s.opening = uint32_t(more[12]);
    *loads = 0;
    std::array<Particle, 70> all;
    for (unsigned i = 0; i < 70; ++i) {
        const int* q = particles + 16 * i;
        Particle& p = all[i];
        p.origin = {q[0], q[1], q[2]}, p.position = {q[3], q[4], q[5]};
        p.trail = {int16_t(q[6]), int16_t(q[7]), int16_t(q[8])};
        p.range = q[9], p.spread = q[10], p.kind = uint16_t(q[11]), p.mode = uint16_t(q[12]);
        p.turn = uint16_t(q[13]), p.tilt = uint16_t(q[14]), p.length = q[15];
    }
    Rig& r = s.rig;
    r.mode = uint8_t(rig[0]), r.altMode = uint8_t(rig[1]), r.angle = uint16_t(rig[2]);
    r.eye = {rig[3], rig[4], rig[5]}, r.look = {rig[6], rig[7], rig[8]};
    for (unsigned i = 0; i < 7; ++i) r.reach[i] = rig[9 + i];
    r.saved = {rig[16], rig[17], rig[18]};
    spectrobes::SceneCamera c;
    c.type = spectrobes::SceneCamera::Type(camera[0]);
    c.box = {camera[1], camera[2], camera[3], camera[4], camera[5], camera[6], camera[7]};
    c.eye = {camera[8], camera[9], camera[10]}, c.target = {camera[11], camera[12], camera[13]};
    c.up = {camera[14], camera[15], camera[16]};
    c.lens.sine = camera[17], c.lens.cosine = camera[18];
    int read = 0;
    *built = 0;
    SetupHost host;
    host.timer = [&]() -> uint16_t { return ticks[read < count ? read++ : (read++, count - 1)]; };
    host.apply = [&](const spectrobes::SceneCamera&) { ++*built; };
    host.loadModel = [&] { ++*loads; };
    setupScene(s, all, models, c, {nullptr, sinCos}, host);
    const int further[13] = {int(models[1].head), models[1].shownTilt, models[1].anchor.x, models[1].anchor.y,
                             models[1].anchor.z, s.scale[0], s.scale[1], s.scale[2], models[0].scale[0],
                             models[0].scale[1], models[0].scale[2], s.viewModel, int(s.opening)};
    for (unsigned i = 0; i < 13; ++i) more[i] = further[i];
    credits_flight_test::saveScene(s, v);
    v[20] = int(s.pathAddress + 16 * s.at);
    const int six[6] = {s.shownRoll, int(s.head), int(s.viewFlags), int(models[0].head), models[0].shownTilt,
                         models[0].shownTurn};
    for (unsigned i = 0; i < 6; ++i) extra[i] = six[i];
    for (unsigned i = 0; i < 70; ++i) {
        const Particle& p = all[i];
        const int out[16] = {p.origin.x, p.origin.y, p.origin.z, p.position.x, p.position.y, p.position.z,
                             p.trail[0], p.trail[1], p.trail[2], p.range, p.spread, p.kind, p.mode, p.turn, p.tilt,
                             p.length};
        for (unsigned j = 0; j < 16; ++j) particles[16 * i + j] = out[j];
    }
    const int rout[19] = {r.mode, r.altMode, r.angle, r.eye.x, r.eye.y, r.eye.z, r.look.x, r.look.y, r.look.z,
                          r.reach[0], r.reach[1], r.reach[2], r.reach[3], r.reach[4], r.reach[5], r.reach[6],
                          r.saved.x, r.saved.y, r.saved.z};
    for (unsigned i = 0; i < 19; ++i) rig[i] = rout[i];
    credits_flight_test::saveCamera(c, camera);
    camera[17] = c.lens.sine, camera[18] = c.lens.cosine;
    return read;
}

// The opening's frame: the scene (40 values), 15 more (scale, phase,
// countdown, title variant, title wait, the title's callback, x, y, shown
// and flags, model 2's anchor), 70 particles, the path, the timer's
// readings. Returns the readings; `setups` and `tasks` count the scene
// setups and tasks started.
extern "C" int creditsOpeningRun(int* v, int* more, int* particles, const int* path, const uint16_t* ticks,
                                 int count, int* setups, int* tasks, const int16_t* arctangent,
                                 const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene s;
    credits_flight_test::loadScene(s, v);
    s.scale = {more[0], more[1], more[2]}, s.opening = uint32_t(more[3]), s.countdown = more[4];
    s.titleVariant = uint16_t(more[5]), s.titleWait = more[6];
    s.title.callback = uint32_t(more[7]), s.title.x = more[8], s.title.y = more[9];
    s.title.shown = uint16_t(more[10]), s.title.flags = uint8_t(more[11]);
    std::array<Model, 4> models;
    models[1].anchor = {more[12], more[13], more[14]};
    std::array<Particle, 70> all;
    for (unsigned i = 0; i < 70; ++i) {
        const int* q = particles + 16 * i;
        Particle& p = all[i];
        p.origin = {q[0], q[1], q[2]}, p.position = {q[3], q[4], q[5]};
        p.trail = {int16_t(q[6]), int16_t(q[7]), int16_t(q[8])};
        p.range = q[9], p.spread = q[10], p.kind = uint16_t(q[11]), p.mode = uint16_t(q[12]);
        p.turn = uint16_t(q[13]), p.tilt = uint16_t(q[14]), p.length = q[15];
    }
    int read = 0;
    *setups = 0, *tasks = 0;
    SceneHost host;
    host.timer = [&]() -> uint16_t { return ticks[read < count ? read++ : (read++, count - 1)]; };
    host.startScene = [&] { ++*setups; };
    OpeningHost opening;
    opening.startTask = [&](uint32_t task) {
        if (task == 0x020C1C70) ++*tasks;
    };
    runOpening(s, all, models, reinterpret_cast<const PathPoint*>(path), {arctangent, sinCos}, host, opening);
    credits_flight_test::saveScene(s, v);
    const int out[15] = {s.scale[0], s.scale[1], s.scale[2], int(s.opening), s.countdown, s.titleVariant, s.titleWait,
                         int(s.title.callback), s.title.x, s.title.y, s.title.shown, s.title.flags,
                         models[1].anchor.x, models[1].anchor.y, models[1].anchor.z};
    for (unsigned i = 0; i < 15; ++i) more[i] = out[i];
    for (unsigned i = 0; i < 70; ++i) {
        const Particle& p = all[i];
        const int q[16] = {p.origin.x, p.origin.y, p.origin.z, p.position.x, p.position.y, p.position.z,
                           p.trail[0], p.trail[1], p.trail[2], p.range, p.spread, p.kind, p.mode, p.turn, p.tilt,
                           p.length};
        for (unsigned j = 0; j < 16; ++j) particles[16 * i + j] = q[j];
    }
    return read;
}

// Draws 70 particles given as position and trail (6 values each); the
// trails come back cleared. Returns the writes to the geometry engine.
extern "C" int creditsDrawRun(int* particles, unsigned* writes, int capacity) {
    using namespace spectrobes::credits;
    std::array<Particle, 70> all;
    for (unsigned i = 0; i < 70; ++i) {
        const int* q = particles + 6 * i;
        all[i].position = {q[0], q[1], q[2]};
        all[i].trail = {int16_t(q[3]), int16_t(q[4]), int16_t(q[5])};
    }
    int count = 0;
    drawParticles(all, [&](uint32_t address, uint32_t value) {
        if (count < capacity) writes[2 * count] = address, writes[2 * count + 1] = value;
        ++count;
    });
    for (unsigned i = 0; i < 70; ++i) {
        int* q = particles + 6 * i;
        q[0] = all[i].position.x, q[1] = all[i].position.y, q[2] = all[i].position.z;
        q[3] = all[i].trail[0], q[4] = all[i].trail[1], q[5] = all[i].trail[2];
    }
    return count;
}

// The bob as 6 values: turn, direction, count and the anchor.
extern "C" void creditsBobRun(int* v, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene b;
    b.turn = uint16_t(v[0]), b.rising = v[1], b.count = int8_t(v[2]), b.anchor = {v[3], v[4], v[5]};
    bobAnchor(b, {nullptr, sinCos});
    const int out[6] = {b.turn, b.rising, b.count, b.anchor.x, b.anchor.y, b.anchor.z};
    for (unsigned i = 0; i < 6; ++i) v[i] = out[i];
}

// The path flight as 12 values: tilt, turn, speed, flags, the anchor, the
// target, the record and the jump mark.
extern "C" void creditsPathRun(int* v, const int* path, const int16_t* sinCos) {
    using namespace spectrobes::credits;
    Scene f;
    f.tilt = uint16_t(v[0]), f.turn = uint16_t(v[1]), f.speed = v[2], f.flags = uint32_t(v[3]);
    f.anchor = {v[4], v[5], v[6]}, f.target = {v[7], v[8], v[9]}, f.at = std::size_t(v[10]), f.spin = uint16_t(v[11]);
    flyPath(f, reinterpret_cast<const PathPoint*>(path), {nullptr, sinCos});
    const int out[12] = {f.tilt, f.turn, f.speed, int(f.flags), f.anchor.x, f.anchor.y, f.anchor.z,
                         f.target.x, f.target.y, f.target.z, int(f.at), f.spin};
    for (unsigned i = 0; i < 12; ++i) v[i] = out[i];
}
#endif
