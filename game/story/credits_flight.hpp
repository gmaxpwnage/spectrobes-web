// The 3D scene behind the names in the credits (`Seq_Staff`, overlay 6):
// the part of 020C1E78 that starts a flight at its time (020C66EC) and
// moves it (020C45C0), and the 70 particles around it (020C6428,
// 020C7EB0, 020C7F24, 020C7FE4).
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <climits>
#include <cstring>
#include <functional>
#include <initializer_list>

#include "../core/angles.hpp"
#include "../core/geometry.hpp"
#include "../graphics/scene_camera.hpp"

namespace spectrobes::credits {

// 020DB3C0: when each flight starts, in tenths of a millisecond since the
// scene began; the last two never come.
constexpr std::array<int64_t, 8> flightTimes{1020000, 1300000, 1580000, 1860000, 2120000, 2420000, 99990000, 99990000};

// 020DB400: where each flight starts and the model it shows.
struct FlightStart {
    int32_t x, y, z;
    uint32_t model;
};
constexpr std::array<FlightStart, 6> flightStarts{{{-20480, 409600, 1392640, 10},
                                                   {61440, 573440, 1228800, 9},
                                                   {-20480, 450560, 1228800, 6},
                                                   {2048, 647168, 1228800, 5},
                                                   {49152, 614400, 1228800, 3},
                                                   {-20480, 573440, 1146880, 4}}};

struct Vector {
    int32_t x = 0, y = 0, z = 0;
    bool operator==(const Vector& o) const { return x == o.x && y == o.y && z == o.z; }
};

// The fields of the scene's work area that the flights use.
struct Flight {
    uint8_t state = 0;       // work+0x1812: 0 waiting, 1 starting, 2 flying
    uint16_t next = 0;       // work+0x1860, the next time to wait for
    int32_t index = 0;       // work+0x5E0, the flight under way
    uint16_t tilt = 0;       // work+0x1B4, about X
    uint16_t turn = 0;       // work+0x1B6, about Y
    Vector position;         // work+0x594
    Vector copyA, copyB;     // work+0x78C and work+0x984, which follow model 6
    uint8_t model = 0;       // the view's +0x150
};

struct Host {
    std::function<void()> loadModel; // 020C253C(work, work+0x3F0)
};

// A 4x3 matrix of 4096ths: three rows of turn, then the translation.
using Matrix43 = std::array<int32_t, 12>;

// 0203864C. Each entry's 64-bit sum shifted down by 12; the translation row adds b's.
inline Matrix43 concat(const Matrix43& a, const Matrix43& b) {
    Matrix43 out{};
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 3; ++j) {
            uint64_t sum = 0;
            for (unsigned k = 0; k < 3; ++k) sum += uint64_t(int64_t(a[3 * i + k]) * b[3 * k + j]);
            out[3 * i + j] = int32_t(uint32_t(sum >> 12));
            if (i == 3) out[3 * i + j] = int32_t(uint32_t(out[3 * i + j]) + uint32_t(b[9 + j]));
        }
    return out;
}

// 020C45C0. The flight moves back along the way its angles face, 2867/4096
// of a unit a frame; flight model 6 carries two copies of the place, and
// the flight ends behind the camera (z below -73728).
inline void fly(Flight& f, const AngleTables& angles) {
    const auto pair = [&](uint16_t angle) {
        const unsigned entry = angle >> 4;
        return std::array<int32_t, 2>{angles.sinCos[2 * entry], angles.sinCos[2 * entry + 1]};
    };
    const auto y = pair(f.turn), x = pair(f.tilt);
    const Matrix43 aboutY{y[1], 0, -y[0], 0, 4096, 0, y[0], 0, y[1], 0, 0, 0};  // 02038560
    const Matrix43 aboutX{4096, 0, 0, 0, x[1], x[0], 0, -x[0], x[1], 0, 0, 0};  // 02038540
    Matrix43 ahead{4096, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 4096};
    ahead = concat(concat(ahead, aboutX), aboutY);
    // 02039484: k times the way, shifted down by 12, plus the place.
    constexpr int64_t k = -2867;
    const auto step = [&](int32_t& value, int32_t way) {
        value = int32_t(uint32_t(value) + uint32_t(uint64_t(k * way) >> 12));
    };
    step(f.position.x, ahead[9]);
    step(f.position.y, ahead[10]);
    step(f.position.z, ahead[11]);
    if (flightStarts[unsigned(f.index)].model == 6) f.copyA = f.copyB = f.position;
    if (f.position.z < -73728) f.state = 0;
}

// 020C66EC. The next flight's model is loaded and it starts at its place.
inline void start(Flight& f, const Host& host) {
    ++f.index;
    const FlightStart& s = flightStarts[unsigned(f.index)];
    f.model = uint8_t(s.model);
    host.loadModel();
    f.position = {s.x, s.y, s.z};
    f.state = 2;
}

// The flight part of 020C1E78, with `elapsed` the scene's time (the view's +0x158).
inline void frame(Flight& f, int64_t elapsed, const AngleTables& angles, const Host& host) {
    switch (f.state) {
    case 0:
        if (elapsed >= flightTimes[f.next]) {
            f.state = 1;
            ++f.next;
        }
        break;
    case 1: start(f, host); break;
    case 2: fly(f, angles); break;
    default: break;
    }
}

// One of the 70 particles at work+0x9D8, 52 bytes each.
struct Particle {
    Vector origin;              // +0, where it was last sent from
    Vector position;            // +12
    std::array<int16_t, 3> trail{};  // +24, from the head back to the tail
    int32_t range = 0;          // +0x20, how far it goes before it is sent again
    int32_t spread = 0;         // +0x24, a sixteenth of the farthest start
    uint16_t kind = 0;          // +40, where it is sent from (1 the scene's anchor, 3 its origin)
    uint16_t mode = 0;          // +42, how it moves
    uint16_t turn = 0, tilt = 0;  // +44 about Y, +46 about X, for mode 5
    int32_t length = 0;         // +0x30, of the trail
};

// The camera rig at work+0x1814.
struct Rig {
    uint8_t mode = 0, altMode = 0;  // +0, and +1 while view flag bit 0 is set
    uint16_t angle = 0;             // +2
    Vector eye, look;               // +4, +0x10
    std::array<int32_t, 7> reach{}; // +0x1C to +0x34: rises, lifts and distances
    Vector saved;                   // +0x38, mode 5's eye while bit 0 is clear
};

// One record of the path below.
using PathPoint = std::array<int32_t, 4>;

// The fields of the scene's work area that its moves share.
struct Scene {
    uint16_t tilt = 0, turn = 0;    // work+0x1B4 about X, work+0x1B6 about Y
    uint16_t roll = 0;              // work+0x1B8, also the swing's angle
    uint16_t tiltTarget = 0, turnTarget = 0;  // work+0x1BA, work+0x1BC
    int8_t turnWay = 0, tiltWay = 0;  // work+0x1B1, work+0x1B2
    int8_t count = 0;               // work+0x1B3, the bob's
    int32_t speed = 0;              // work+0x1A0
    Vector anchor;                  // work+0x1A4
    Vector target;                  // work+0x1C0; its y is the rest height
    uint32_t flags = 0;             // work+0x1CC
    int32_t timer = 0;              // work+0x1D0
    uint16_t nodSide = 0;           // work+0x1D4
    uint16_t swingSide = 0;         // work+0x1D6: 1 swings one way, 2 the other
    int32_t rising = 0;             // work+0x1D8: the bob's direction, 1 up, 0 down
    std::size_t at = 0;             // work+0x1E8, as a record of `path`
    int32_t phase = 0;              // work+0x1F0
    uint8_t passed = 0;             // work+0x1F4
    uint8_t settle = 0;             // work+0x1F5
    uint16_t wobble = 0;            // work+0x1F6
    uint16_t spin = 0;              // work+0x1862, started by a skip in the path
    uint32_t lastRandom = 0;        // work+0x1864
    Rig rig;                        // work+0x1814; scene 2's pad flips its mode
    uint8_t ending = 0;             // work+0x1811: 1 sends scene 1 on to the ending
    uint8_t viewMode = 0;           // the view's +0x157
    uint8_t viewModel = 0;          // the view's +0x150, the flight's model
    uint32_t opening = 0;           // work+0x185C, the opening's phase
    int32_t countdown = 0;          // the view's +0x160
    uint16_t titleVariant = 0;      // work+0x91A: 1 or 2 places the title
    int32_t titleWait = 0;          // work+0x55C
    struct Title {                  // the sprite at work+0x558
        uint32_t callback = 0;      // +8
        int32_t x = 0, y = 0;       // +0x14, +0x18
        uint16_t shown = 0;         // +36
        uint8_t flags = 0;          // +0x26
    } title;
    uint16_t shownTilt = 0, shownTurn = 0, shownRoll = 0;  // work+0x0A, work+0x0C, work+0x0E
    uint32_t viewFlags = 0;         // the view's +0x14C
    const PathPoint* path = nullptr;  // work+0x1E8 with `at`
    uint32_t pathAddress = 0;       // where `path` is in the cartridge
    uint32_t head = 0;              // work+0, how model 0 is drawn (4 hides it)
    std::array<int32_t, 3> scale{}; // work+0x10, model 0's
    Vector position;                // work+0x40, where model 0 is drawn
    int32_t shakeX = 0, shakeY = 0; // work+0x1DC, work+0x1E0
    uint8_t scene = 0;              // the view's +0x151
    uint8_t frameState = 0;         // work+0x1810
};

namespace detail {
inline Matrix43 aboutX(const AngleTables& angles, uint16_t angle) {  // 02038540
    const int32_t s = angles.sinCos[2 * (angle >> 4)], c = angles.sinCos[2 * (angle >> 4) + 1];
    return {4096, 0, 0, 0, c, s, 0, -s, c, 0, 0, 0};
}
inline Matrix43 aboutY(const AngleTables& angles, uint16_t angle) {  // 02038560
    const int32_t s = angles.sinCos[2 * (angle >> 4)], c = angles.sinCos[2 * (angle >> 4) + 1];
    return {c, 0, -s, 0, 4096, 0, s, 0, c, 0, 0, 0};
}
inline Matrix43 aboutZ(const AngleTables& angles, uint16_t angle) {  // 0203857C
    const int32_t s = angles.sinCos[2 * (angle >> 4)], c = angles.sinCos[2 * (angle >> 4) + 1];
    return {c, s, 0, -s, c, 0, 0, 0, 4096, 0, 0, 0};
}
// (0, 0, 4096), or `start`, turned by each matrix in turn.
inline Vector ahead(std::initializer_list<Matrix43> turns, Vector start = {0, 0, 4096}) {
    Matrix43 m{4096, 0, 0, 0, 4096, 0, 0, 0, 4096, start.x, start.y, start.z};
    for (const Matrix43& t : turns) m = concat(m, t);
    return {m[9], m[10], m[11]};
}
// 02039484: base plus k times the way, the product shifted down by 12.
inline Vector along(Vector base, int32_t k, Vector way) {
    const auto one = [k](int32_t b, int32_t w) { return int32_t(uint32_t(b) + uint32_t(uint64_t(int64_t(k) * w) >> 12)); };
    return {one(base.x, way.x), one(base.y, way.y), one(base.z, way.z)};
}
} // namespace detail

// 020C6428. Modes 1 and 2 go back and forth along the scene's angles,
// mode 5 back along the particle's own, mode 3 along the camera's line of
// sight; 2458/4096 of a unit a frame. The trail points back the other way.
// Modes 4 and above 5 move by whatever the caller left in a register and
// on the stack, so they are left out; the scenes never use them.
inline void moveParticle(Particle& p, const Scene& scene, const AngleTables& angles) {
    Vector way;
    int32_t k;
    switch (p.mode) {
    case 0: return;
    case 1:
    case 2:
        way = detail::ahead({detail::aboutX(angles, scene.tilt), detail::aboutY(angles, scene.turn)});
        k = p.mode == 1 ? -2458 : 2458;
        break;
    case 3: {
        const Vector3 v = normalizedVector({int32_t(uint32_t(scene.rig.eye.x) - uint32_t(scene.rig.look.x)),
                                            int32_t(uint32_t(scene.rig.eye.y) - uint32_t(scene.rig.look.y)),
                                            int32_t(uint32_t(scene.rig.eye.z) - uint32_t(scene.rig.look.z))});
        way = {v.x, v.y, v.z};
        k = 2458;
        break;
    }
    case 5:
        way = detail::ahead({detail::aboutX(angles, p.tilt), detail::aboutY(angles, p.turn)});
        k = -2458;
        break;
    default: return;
    }
    p.position = detail::along(p.position, k, way);
    const Vector tail = detail::along({}, int32_t(uint32_t(-k) * uint32_t(p.length)), way);
    p.trail = {int16_t(tail.x), int16_t(tail.y), int16_t(tail.z)};
}

// The SDK's 64-bit linear congruential generator, as 020C7FE4 inlines it.
struct Random64 {
    uint64_t state;
    uint32_t next() {
        state = state * 0x5D588B656C078965ull + 0x269EC3;
        return uint32_t(state >> 32);
    }
};

// 020C7FE4. Seeded with timer 0 (02040F40), three random angles turn
// (0, 0, 4096) about X, Y and Z, and the particle starts 1 to 16 times its
// spread along that way from `from`.
inline void scatter(Particle& p, Vector from, uint16_t timer, const AngleTables& angles) {
    Random64 random{timer};
    const auto angle = [&] { return uint16_t((uint64_t(random.next()) * 0xFFFF) >> 32); };
    const uint16_t x = angle(), y = angle(), z = angle();
    const Vector way = detail::ahead({detail::aboutX(angles, x), detail::aboutY(angles, y), detail::aboutZ(angles, z)});
    const uint32_t times = (random.next() >> 28) + 1;
    p.position = detail::along(from, int32_t(uint32_t(p.spread) * times), way);
}

// 020C7F24. Kind 1 scatters around the scene's anchor, kind 3 around
// `from`; any other kind leaves the particle where it is. Either way it
// remembers the kind and `from`.
inline void send(Particle& p, uint16_t kind, Vector from, const Scene& scene,
                 const std::function<uint16_t()>& timer, const AngleTables& angles) {
    if (kind == 1) scatter(p, scene.anchor, timer(), angles);
    if (kind == 3) scatter(p, from, timer(), angles);
    p.kind = kind;
    p.origin = from;
}

// 020C7EB0. A particle that has gone its range is sent again from its origin.
inline void keepParticle(Particle& p, const Scene& scene, const std::function<uint16_t()>& timer,
                         const AngleTables& angles) {
    const int distance = vectorDistance({p.position.x, p.position.y, p.position.z}, {p.origin.x, p.origin.y, p.origin.z});
    if (distance < p.range) return;
    send(p, p.kind, p.origin, scene, timer, angles);
}

// 020C7E3C. One step of the generator from timer 0, times n over 2^32
// (or the whole step when n is 0); drawn again until it differs from the
// last one (work+0x1864).
inline uint32_t creditsRandom(uint32_t& last, uint32_t n, const std::function<uint16_t()>& timer) {
    for (;;) {
        Random64 random{timer()};
        uint32_t value = random.next();
        if (n) value = uint32_t((uint64_t(value) * n) >> 32);
        if (value != last) return last = value;
    }
}

// 020C4FC4. Every 167 ticks of the timer, phase 3 turns to the other side
// and waits a random time (020C7E3C), phase 1 swings 910 a step toward the
// side's turning point and raises the anchor on the way, and phase 2 eases
// the anchor across, turning to the next scene once it has crossed. The
// anchor moves along the scene's turn about Y and stays within its bounds.
inline void swingAnchor(Scene& s, const AngleTables& angles, const std::function<uint16_t()>& timer) {
    const auto cosine = [&](uint16_t angle) { return int32_t(angles.sinCos[2 * (angle >> 4) + 1]); };
    const Vector way = detail::ahead({detail::aboutY(angles, s.turn)}, {4096, 0, 0});
    int32_t k = 0;
    s.timer -= 167;
    if (s.timer <= 0) {
        s.timer = 0;
        switch (s.phase) {
        case 1: {
            int32_t sign = 0, far = 0, near = 0;
            if (s.swingSide == 0) s.phase = 3;
            else if (s.swingSide == 1) sign = 1, far = 62790, near = 60970;
            else if (s.swingSide == 2) sign = -1, far = 2730, near = 4550;
            s.roll = uint16_t(s.roll - sign * 910);
            if (s.settle == 1) {
                if (s.passed == 1 && -int32_t(s.roll) * sign < -near * sign)
                    s.anchor.y = s.target.y;
                else
                    s.anchor.y = int32_t(uint32_t(s.anchor.y) + uint32_t(cosine(s.roll) / 4));
            }
            int32_t step = cosine(s.roll) - angles.sinCos[1];
            if (step == 0) step = 328;
            if (step < 0) step = -step;
            k = sign * (step / 6);
            const int32_t at = -int32_t(s.roll) * sign;
            if (s.passed == 0) {
                if (at > -near * sign) s.passed = 1;
            } else if (at > -far * sign && at < -near * sign) {
                s.phase = 2;
            }
            break;
        }
        case 2: {
            int32_t sign = 0, limit = 0, edge = 20480;
            if (s.swingSide == 1) limit = 546, sign = 1;
            else if (s.swingSide == 2) edge = -20480, sign = -1, limit = 64974;
            s.wobble = uint16_t(s.wobble + 100);
            s.roll = uint16_t(sign * (cosine(s.wobble) / 30) + s.roll);
            const int32_t at = sign * -int32_t(s.roll);
            const int32_t ease = cosine(s.wobble) / 12;
            if (at > -limit * sign) s.roll = 0;
            k = -sign * ease;
            if (int32_t(uint32_t(-s.anchor.x) * uint32_t(sign)) > -edge * sign) {
                s.scene = 1;
                s.frameState = 1;
                s.anchor.x = edge;
                s.roll = 0;
                k = 0;
                s.phase = 0;
            }
            break;
        }
        case 3:
            s.swingSide = s.swingSide == 1 ? 2 : 1;
            s.timer = int32_t(creditsRandom(s.lastRandom, 5010, timer) + 6680);
            s.phase = 1;
            break;
        default: break;
        }
    }
    s.anchor = detail::along(s.anchor, k, way);
    if (s.swingSide == 1 && s.anchor.x > 28672) s.anchor.x = 28672;
    if (s.swingSide == 2 && s.anchor.x < -28672) s.anchor.x = -28672;
    s.anchor.z = 24576;
    if (s.phase == 1) return;
    if (s.anchor.y > 42598) s.anchor.y = 42598;
    else if (s.anchor.y < 24576) s.anchor.y = 24576;
}

// 020C5430. Every 167 ticks: phase 4 turns to the other side and waits a
// random time; phase 1 tilts 364 a step (182 between the side's two
// marks) until the tilt leaves 58,422 to 63,882; phase 2 moves the anchor
// up or down 492 a step to 41,779 or 25,395; phase 3 tilts back 91 a step,
// raising the anchor by the tilt's distance from its mark, and moves to the
// next scene once the tilt is 61,152. With no side, phases 1 and 3 compare
// against registers that the caller left, so those are left out.
inline void nodAnchor(Scene& n, const AngleTables& angles, const std::function<uint16_t()>& timer) {
    constexpr uint16_t low = 58422, high = 63882, rest = 61152;
    const Vector way = detail::ahead({detail::aboutY(angles, n.tilt)}, {0, 4096, 0});
    int32_t k = 0;
    n.timer -= 167;
    if (n.timer <= 0) {
        n.timer = 0;
        switch (n.phase) {
        case 1: {
            uint16_t inner = 0, outer = 0, settle = 0;
            int32_t sign = 0;
            if (n.nodSide == 1) inner = low, outer = 61151, settle = low, sign = 1;
            else if (n.nodSide == 2) outer = high, inner = 61153, settle = high, sign = -1;
            else { n.phase = 4; settle = rest; }
            const uint16_t t = n.tilt;
            n.tilt = uint16_t(t - sign * (t > inner && t < outer ? 182 : 364));
            if (n.tilt <= low || n.tilt >= high) {
                n.tilt = settle;
                n.phase = 2;
            }
            break;
        }
        case 2: {
            int32_t sign = 0, target = 0;
            if (n.nodSide == 1) sign = 1, target = 41779;
            else if (n.nodSide == 2) sign = -1, target = 25395;
            else if (n.nodSide == 0) n.phase = 4;
            k = sign * 492;
            if (int32_t(uint32_t(-n.anchor.y) * uint32_t(sign)) < -target * sign) {
                n.phase = 3;
                k = 0;
            }
            break;
        }
        case 3: {
            uint16_t from = 0, to = 0;
            int32_t sign = 0;
            if (n.nodSide == 1) from = low, to = 61151, sign = -1;
            else if (n.nodSide == 2) from = 61153, to = high, sign = 1;
            else n.phase = 4;
            n.tilt = uint16_t(n.tilt - sign * 91);
            const uint16_t t = n.tilt;
            if (t < from || t > to) {
                n.tilt = rest;
                k = 0;
            } else if (sign < 0) {
                k = ((int32_t(t - from) / 182) << 12) / 150;
            } else if (sign > 0) {
                k = -((int32_t(to - t) / 182) << 12) / 150;
            }
            if (n.tilt == rest) {
                n.scene = 1;
                n.frameState = 1;
                n.phase = 0;
            }
            break;
        }
        case 4:
            n.nodSide = n.nodSide == 1 ? 2 : 1;
            n.timer = int32_t(creditsRandom(n.lastRandom, 5010, timer) + 6680);
            n.phase = 1;
            break;
        default: break;
        }
    }
    n.anchor = detail::along(n.anchor, k, way);
    if (n.anchor.y > 42598) n.anchor.y = 42598;
    else if (n.anchor.y < 24576) n.anchor.y = 24576;
    n.shownTilt = n.tilt;
}

// 020C5820. The step is 0.009 times the direction in software floats
// (0205E81C, 0205E864), times 4096 and rounded away from zero (0205DB40,
// 0205D728, 0205EA50, 0205E728): 37 either way. It moves the anchor along
// (0, 4096, 0) turned about Y. The count turns the bob around below 0 and
// above 50. With any other direction the step is whatever the caller left
// in a register, so those are left out.
inline void bobAnchor(Scene& b, const AngleTables& angles) {
    const int32_t sign = b.rising == 1 ? 1 : -1;
    const Vector way = detail::ahead({detail::aboutY(angles, b.turn)}, {0, 4096, 0});
    b.anchor = detail::along(b.anchor, sign * 37, way);
    b.count = int8_t(b.count + sign);
    if ((b.count < 0 && sign < 0) || (b.count > 50 && sign > 0)) {
        b.rising = b.rising == 1 ? 0 : 1;
        b.count = int8_t(b.count - sign);
    }
}

// The anchor's flight along a path of 16-byte records (`PathPoint`): a
// kind (1 next, 2 skip ahead by the next record's kind and start a spin,
// -1 the end) and a point.

// 020C5B80. With bit 6 set, the next place is close enough to the target
// once both the step and a jump of the target's whole distance along it
// come within the speed and a tenth.
inline bool reached(const Scene& f, Vector next) {
    if (!(f.flags & 0x40)) return false;
    const auto v3 = [](Vector v) { return Vector3{v.x, v.y, v.z}; };
    const Vector3 unit = normalizedVector({int32_t(uint32_t(next.x) - uint32_t(f.anchor.x)),
                                           int32_t(uint32_t(next.y) - uint32_t(f.anchor.y)),
                                           int32_t(uint32_t(next.z) - uint32_t(f.anchor.z))});
    const int32_t step = vectorDistance(v3(f.anchor), v3(next));
    const int32_t left = vectorDistance(v3(f.anchor), v3(f.target));
    const int32_t reach = int32_t(uint32_t(f.speed) + uint32_t(f.speed / 10));
    if (int32_t(uint32_t(step) + uint32_t(reach)) <= left) return false;
    const Vector jump = detail::along(f.anchor, left, {unit.x, unit.y, unit.z});
    return reach > vectorDistance(v3(jump), v3(f.target));
}

// 020C59A0. The anchor flies `speed` along the scene's tilt and turn.
// Unless bit 7 is set, reaching the target takes the next record's point
// while bit 5 is set (clearing it at the end) and stops otherwise.
inline void flyPath(Scene& f, const PathPoint* path, const AngleTables& angles) {
    const Vector way = detail::ahead({detail::aboutX(angles, f.tilt), detail::aboutY(angles, f.turn)});
    const Vector next = detail::along(f.anchor, f.speed, way);
    if (!(f.flags & 0x80) && reached(f, next)) {
        if (!(f.flags & 0x20)) {
            f.speed = 0;
            f.flags &= ~2u;
        } else {
            const int32_t kind = path[f.at][0];
            if (kind == 1) {
                ++f.at;
                f.target = {path[f.at][1], path[f.at][2], path[f.at][3]};
            } else if (kind == 2) {
                f.at += 1 + std::size_t(path[f.at + 1][0]);
                f.target = {path[f.at][1], path[f.at][2], path[f.at][3]};
                f.spin = 1;
            }
            if (path[f.at][0] == -1) f.flags &= ~0x20u;
        }
    }
    f.anchor = next;
}

// 020C5C44. Within 81,920 of the target, with bit 6 set and bit 5 clear,
// the anchor loses a tenth of its speed a frame and sets bit 2. Below 292
// it stops (bit 1 cleared), and with bit 4 set the scene's setup in
// 020DB2C8 runs (`startScene`, with the view's +0x151).
inline void brake(Scene& f, const std::function<void()>& startScene) {
    if ((f.flags & 0x20) || !(f.flags & 0x40)) return;
    const auto v3 = [](Vector v) { return Vector3{v.x, v.y, v.z}; };
    if (vectorDistance(v3(f.anchor), v3(f.target)) >= 81920) return;
    f.speed -= f.speed / 10;
    f.flags |= 4;
    if (f.speed >= 292) return;
    f.speed = 0;
    f.flags &= ~2u;
    if (f.flags & 0x10) startScene();
}

// 020C5D24. A stopped anchor with bit 1 set starts at 2,048; below 9,011
// and without bit 2 it gains a tenth a frame.
inline void accelerate(Scene& f) {
    if (f.speed == 0 && (f.flags & 2)) f.speed = 2048;
    if (f.speed >= 9011 || (f.flags & 4)) return;
    f.speed += f.speed / 10;
}

namespace detail {
// 0205E728: a float to an integer, truncating, saturating past the range
// by the sign alone (so the positive NaN that 0205E2EC makes of 0/0 gives
// the largest integer).
inline int32_t floatToInteger(float value) {
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    const uint32_t magnitude = bits & 0x7FFFFFFF;
    const int32_t shift = 158 - int32_t(magnitude >> 23);
    if (shift <= 0) return int32_t(bits) < 0 ? INT32_MIN : INT32_MAX;
    const uint32_t mantissa = (magnitude << 8) | 0x80000000u;
    const uint32_t whole = shift >= 32 ? 0 : mantissa >> shift;
    return int32_t(int32_t(bits) < 0 ? 0u - whole : whole);
}

// a/4096 over b/4096 in the cartridge's software floats (0205E81C,
// 0205E2EC), times 4096 and rounded away from zero, kept to 16 bits.
inline int16_t ratio(int32_t a, int32_t b) {
    const float over = (float(a) / 4096.0f) / (float(b) / 4096.0f);
    if (over != over) return int16_t(INT32_MAX & 0xFFFF);  // 0/0: the cartridge's NaN is positive
    const float scaled = 4096.0f * over;
    return int16_t(floatToInteger(over > 0 ? 0.5f + scaled : scaled - 0.5f));
}

// The way to turn toward `target`: 1 up, -1 down (by the half turn less 8).
inline int8_t turnToward(uint16_t now, uint16_t target) {
    if (int32_t(target) - int32_t(now) < 0) return int32_t(target) + 32760 < int32_t(now) ? 1 : -1;
    return int32_t(now) + 32760 > int32_t(target) ? 1 : -1;
}

// Steps `angle` toward `target` by `step`, snapping within a step. Returns
// whether it is still turning.
inline bool stepToward(uint16_t& angle, uint16_t target, int8_t& way, int32_t step) {
    const auto within = [&] { return angle >= int32_t(target) - step && angle <= int32_t(target) + step; };
    if (!within()) angle = uint16_t(angle + way * step);
    if (within()) {
        angle = target;
        way = 0;
        return false;
    }
    return true;
}
} // namespace detail

// 020C5DA0. While the anchor moves, the turn heads 728 a step for the
// target's direction across the ground, and the tilt 1,092 a step for its
// height above the rest height against the distance along z. Both
// directions come from 02039E04 on ratios made in software floats. The
// roll leans -6,552 per way of turning. With bit 3 set, turning loses a
// ninth of the speed (once a frame).
inline void steer(Scene& s, const AngleTables& angles) {
    if (s.speed == 0) return;
    const auto v3 = [](Vector v) { return Vector3{v.x, v.y, v.z}; };
    const auto minus = [](int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); };
    bool slowed = false;
    const auto slow = [&] {
        s.speed -= s.speed / 9;
        slowed = true;
    };
    {
        const Vector level{s.target.x, s.anchor.y, s.target.z};
        const int32_t across = vectorDistance(v3(level), v3(s.anchor));
        const int16_t z = detail::ratio(minus(s.target.z, s.anchor.z), across);
        const int16_t x = detail::ratio(minus(s.target.x, s.anchor.x), across);
        s.turnTarget = angles.direction(x, z);
        s.turnWay = detail::turnToward(s.turn, s.turnTarget);
        if (detail::stepToward(s.turn, s.turnTarget, s.turnWay, 728) && (s.flags & 8)) slow();
    }
    s.shownTurn = s.turn;
    s.roll = uint16_t(s.turnWay * -6552);
    {
        const Vector upright{s.anchor.x, s.target.y, s.target.z};
        const int32_t along = vectorDistance(v3(s.anchor), v3(upright));
        const int32_t ahead = s.target.z < s.anchor.z ? minus(s.anchor.z, s.target.z) : minus(s.target.z, s.anchor.z);
        const int16_t z = detail::ratio(ahead, along);
        const int16_t y = detail::ratio(minus(s.anchor.y, s.target.y), along);
        s.tiltTarget = angles.direction(y, z);
        s.tiltWay = detail::turnToward(s.tilt, s.tiltTarget);
        if (detail::stepToward(s.tilt, s.tiltTarget, s.tiltWay, 1092) && (s.flags & 8) && !slowed) slow();
    }
    s.shownTilt = s.tilt;
}

// What a frame of the scene needs from its host.
struct SceneHost {
    std::function<uint16_t()> timer;    // timer 0 (02040F40)
    std::function<void()> startScene;   // the setup in 020DB2C8 for the view's +0x151
    uint16_t pressed = 0;               // the pad's new presses (020845FC+6)
};

namespace detail {
// The move most scenes share: steer, speed up, brake and fly the path.
inline void move(Scene& s, const PathPoint* path, const AngleTables& angles, const SceneHost& host) {
    steer(s, angles);
    accelerate(s);
    brake(s, host.startScene);
    flyPath(s, path, angles);
}
inline void moveParticles(Scene& s, std::array<Particle, 70>& particles, const AngleTables& angles,
                          const SceneHost& host) {
    for (Particle& p : particles) {
        moveParticle(p, s, angles);
        keepParticle(p, s, host.timer, angles);
    }
}
inline void nextScene(Scene& s, uint8_t scene) {
    s.scene = scene;
    s.frameState = 1;
}
} // namespace detail

// 020C22D4 runs the scene's frame from the table at 020DB304 by the view's
// +0x151. Scene 14, the opening (020C4718), is `runOpening`.
inline void runScene(Scene& s, std::array<Particle, 70>& particles, const PathPoint* path, const AngleTables& angles,
                     const SceneHost& host) {
    switch (s.scene) {
    case 0:  // 020C4CEC
        detail::move(s, path, angles, host);
        detail::moveParticles(s, particles, angles, host);
        if (!(s.flags & 2)) detail::nextScene(s, 1);
        break;
    case 1:  // 020C4C90 and 020C4D60
        s.timer -= 167;
        if (s.timer <= 0) {
            static constexpr std::array<int8_t, 4> next{1, 11, 12, 13};  // 020DAE10
            detail::nextScene(s, s.ending == 1 ? 14 : uint8_t(next[creditsRandom(s.lastRandom, 4, host.timer)]));
        }
        detail::moveParticles(s, particles, angles, host);
        if (!(s.flags & 2)) bobAnchor(s, angles);
        break;
    case 2:  // 020C4C08
        detail::move(s, path, angles, host);
        if (host.pressed & 4) s.rig.mode = s.rig.mode == 0 ? 1 : 0;
        break;
    case 3:  // 020C4BE0
        detail::move(s, path, angles, host);
        break;
    case 4:  // 020C4B78
        detail::move(s, path, angles, host);
        if (!(s.flags & 2)) {
            detail::nextScene(s, 10);
            s.viewMode = 3;
        }
        break;
    case 5: {  // 020C4B38
        static constexpr std::array<int8_t, 4> next{6, 7, 8, 9};  // 020DAE0C
        detail::nextScene(s, uint8_t(next[creditsRandom(s.lastRandom, 4, host.timer)]));
        break;
    }
    case 6: case 7: case 8:  // 020C4AB8, 020C4A38, 020C49B8
    case 9:                  // 020C4918, which also spins
        detail::move(s, path, angles, host);
        if (s.scene == 9 && s.spin != 0) {
            s.spin = uint16_t(s.spin + 1456);
            s.roll = s.spin;
        }
        if (!(s.flags & 2)) detail::nextScene(s, 10);
        detail::moveParticles(s, particles, angles, host);
        break;
    case 11:  // 020C48B8
        nodAnchor(s, angles, host.timer);
        detail::moveParticles(s, particles, angles, host);
        if (!(s.flags & 2)) bobAnchor(s, angles);
        break;
    case 12: case 13:  // 020C4878, 020C4838
        swingAnchor(s, angles, host.timer);
        detail::moveParticles(s, particles, angles, host);
        break;
    default: break;  // 10 (020C4914) does nothing
    }
}

// The camera modes in the table at 020DAF90. Each fills the view's scene
// camera (view+12) and builds it (02019568, `apply`). `alternate` is bit 0
// of the view's flags (+0x14C), which picks the rig's second set of reaches.
inline void aimCamera(uint8_t mode, const Scene& s, Rig& rig, SceneCamera& camera, bool alternate,
                      const AngleTables& angles, const std::function<void(const SceneCamera&)>& apply) {
    using detail::ahead;
    using detail::along;
    const auto r = [&](unsigned offset) { return rig.reach[(offset - 0x1C) / 4]; };
    const auto v3 = [](Vector v) { return Vector3{v.x, v.y, v.z}; };
    const auto raised = [](Vector v, int32_t by) { return Vector3{v.x, int32_t(uint32_t(v.y) + uint32_t(by)), v.z}; };
    switch (mode) {
    case 0: {  // 020C8A40: straight back along -z from the eye (or the look)
        camera.type = SceneCamera::Type::perspective;
        const Vector way = ahead({detail::aboutY(angles, 0)}, {0, 0, -4096});
        const Vector base = alternate ? rig.look : rig.eye;
        const int32_t distance = alternate ? r(0x24) : r(0x34), lift = alternate ? r(0x20) : r(0x30),
                      rise = alternate ? r(0x1C) : r(0x2C);
        camera.target = raised(base, lift);
        camera.eye = raised(along(base, distance, way), rise);
        break;
    }
    case 1: {  // 020C8940: the rig's eye 8 units behind the anchor, looking at it
        camera.type = SceneCamera::Type::perspective;
        const Vector way = ahead({detail::aboutY(angles, s.turn)}, {0, 0, -4096});
        rig.eye = along(s.anchor, 32768, way);
        camera.target = v3(s.anchor);
        camera.eye = raised(rig.eye, r(0x2C));
        break;
    }
    case 2: {  // 020C8830: looking ahead along the rig's angle
        camera.type = SceneCamera::Type::perspective;
        const Vector way = ahead({detail::aboutY(angles, rig.angle)}, {0, 0, 4096});
        const Vector seen = along(rig.eye, r(0x28), way);
        camera.target = raised(seen, r(0x20));
        camera.eye = raised(along(seen, r(0x24), way), r(0x1C));
        break;
    }
    case 3: case 4: {  // 020C8704, 020C85DC: behind the eye along the rig's angle
        camera.type = SceneCamera::Type::perspective;
        int32_t distance = r(0x34), lift = r(0x30), rise = r(0x2C);
        if (alternate) {
            distance = r(0x24);
            rise = int32_t(uint32_t(r(0x1C)) + uint32_t(r(0x28)));
            lift = mode == 3 ? int32_t(uint32_t(r(0x20)) + uint32_t(r(0x28))) : r(0x20);
        }
        const Vector way = ahead({detail::aboutY(angles, rig.angle)}, {0, 0, -4096});
        camera.target = raised(rig.eye, lift);
        camera.eye = raised(along(rig.eye, distance, way), rise);
        break;
    }
    case 5: {  // 020C836C: following the anchor, upright to its tilt
        camera.type = SceneCamera::Type::perspective;
        rig.angle = s.turn;
        Vector back, up;
        int32_t distance, lift, rise;
        if (alternate) {
            back = ahead({detail::aboutY(angles, rig.angle)}, {4096, 0, 0});
            up = {0, 4096, 0};
            distance = r(0x24), lift = r(0x20), rise = r(0x1C);
        } else {
            back = ahead({detail::aboutX(angles, s.tilt), detail::aboutY(angles, rig.angle)}, {0, 0, -4096});
            up = ahead({detail::aboutX(angles, s.tilt), detail::aboutY(angles, rig.angle)}, {0, 4096, 0});
            distance = r(0x34), lift = r(0x30), rise = r(0x2C);
        }
        rig.eye = s.anchor;
        const Vector eye = along(along(s.anchor, rise, up), distance, back);
        camera.target = raised(rig.eye, lift);
        camera.eye = v3(eye);
        camera.up = v3(up);
        if (!alternate) rig.saved = eye;
        apply(camera);
        camera.up = {0, 4096, 0};
        return;
    }
    case 6:  // 020C827C: a frustum, its box by the view's flag
        camera.type = SceneCamera::Type::scaledFrustum;
        camera.box = alternate ? SceneCamera::Box{4506, 410, -2048, 2048, r(0x34), r(0x24), 4096}
                               : SceneCamera::Box{0, -4096, -2048, 2048, r(0x34), r(0x24), 4096};
        camera.target = v3(rig.look);
        camera.eye = v3(rig.eye);
        break;
    case 7:  // 020C8214: the rig's eye and look as they are
        camera.type = SceneCamera::Type::scaledFrustum;
        camera.target = v3(rig.look);
        camera.eye = v3(rig.eye);
        break;
    default: return;
    }
    apply(camera);
}

// The fields of the other model records (504 bytes each after work+0)
// that the frame copies.
struct Model {
    uint32_t head = 0;              // +0
    uint16_t shownTilt = 0, shownTurn = 0;  // +10, +12
    std::array<int32_t, 3> scale{}; // +0x10
    Vector position;                // +0x40
    Vector anchor;                  // +0x1A4
    uint16_t tilt = 0, turn = 0, roll = 0;  // +0x1B4, +0x1B6, +0x1B8
};

// 020C1F74: the camera and the models after each frame of the scene.
// `models` are models 1 to 4; model 2's anchor is the flight's position.
// `flags` are the view's (+0x14C).
inline void followFrame(Scene& s, std::array<Model, 4>& models, Rig& rig, SceneCamera& camera, uint32_t flags,
                        const AngleTables& angles, const std::function<void(const SceneCamera&)>& apply) {
    const bool alternate = flags & 1;
    aimCamera(alternate ? rig.altMode : rig.mode, s, rig, camera, alternate, angles, apply);
    if (!alternate) {  // 020C225C: the ship shakes
        s.shakeX = s.shakeX >= 0 ? -82 : 82;
        s.shakeY = s.shakeY >= 0 ? -82 : 82;
    }
    models[1].position = models[1].anchor;
    models[2].position = models[2].anchor;
    models[3].position = models[3].anchor;
    Model& shadow = models[0];
    shadow.position = s.anchor;
    shadow.turn = s.turn, shadow.shownTurn = s.turn;
    shadow.tilt = s.tilt, shadow.shownTilt = s.tilt;
    shadow.scale = s.scale;
    shadow.roll = uint16_t(shadow.roll + 6552);
    // 020C213C: model 0 sits at the anchor, moved by the shake.
    const Vector side = detail::ahead({detail::aboutY(angles, s.turn)}, {4096, 0, 0});
    const Vector up = detail::ahead({detail::aboutY(angles, s.turn)}, {0, 4096, 0});
    s.position = detail::along(detail::along(s.anchor, s.shakeX, side), s.shakeY, up);
    if (flags & 2) {  // 020C20A4: models 0 and 1 hide when too deep, or by their height
        const int32_t level = int32_t(uint32_t(rig.reach[3]) + uint32_t(rig.reach[0] / 2));
        const uint32_t above = alternate ? 0 : 4, below = alternate ? 4 : 0;
        const auto show = [&](uint32_t& head, Vector at) {
            if (at.z > 1048576) head = 4;
            else head = at.y > level ? above : below;
        };
        show(s.head, s.position);
        show(shadow.head, shadow.position);
    }
}

// The paths of the scenes, as the cartridge holds them.
namespace paths {
constexpr PathPoint scene6[] = {{1, 0, 40960, 204800}, {-1, -245760, 61440, 409600}};             // 020DAFD0
constexpr PathPoint scene7[] = {{1, -40960, -143360, 204800}, {-1, 24576, 163840, -40960}};        // 020DAFB0
constexpr PathPoint scene8[] = {{1, 12288, 20480, 389120}, {-1, -106496, -40960, -163840}};        // 020DAFF0
constexpr PathPoint scene9[] = {{2, -327680, -81920, 266240}, {1, -204800, 0, 327680},
                                {-1, 204800, 0, 327680}};                                           // 020DB25C
constexpr PathPoint openingLeft[] = {{1, -90112, 122880, 196608}, {1, -102400, 188416, 307200},
                                     {1, -90112, 278528, 450560}, {-1, 0, 491520, 614400}};       // 020DB380
constexpr PathPoint openingRight[] = {{1, 90112, 122880, 196608}, {1, 102400, 188416, 307200},
                                      {1, 90112, 278528, 450560}, {-1, 0, 491520, 614400}};       // 020DB340
} // namespace paths

// What a scene's setup needs from its host.
struct SetupHost {
    std::function<uint16_t()> timer;                // timer 0, for the particles
    std::function<void(const SceneCamera&)> apply;  // 02019568
    std::function<void()> loadModel;                // 020C253C(work, work+0x3F0), for the opening
};

// The setups of the scenes in the table at 020DB2C8 (020C6924 to 020C7C04):
// each places the anchor, its target or path, the flags and the rig, and
// some place the particles too. `models` are models 1 to 4. Scene 14 is
// the opening's (020C675C).
inline void setupScene(Scene& s, std::array<Particle, 70>& particles, std::array<Model, 4>& models,
                       SceneCamera& camera, const AngleTables& angles, const SetupHost& host) {
    Rig& r = s.rig;
    const auto setFlags = [&](uint32_t set) { s.flags = (s.flags & ~0xFEu) | set; };
    const auto showAngles = [&](uint32_t head) {
        models[0].shownTurn = s.turn, s.shownTurn = s.turn;
        models[0].shownTilt = s.tilt, s.shownTilt = s.tilt;
        s.shownRoll = 0;
        s.head = head, models[0].head = head;
    };
    const auto reach = [&](unsigned offset, int32_t value) { r.reach[(offset - 0x1C) / 4] = value; };
    const auto cameras = [&] {
        aimCamera(r.altMode, s, r, camera, s.viewFlags & 1, angles, host.apply);
        aimCamera(r.mode, s, r, camera, s.viewFlags & 1, angles, host.apply);
    };
    const auto frustumRig = [&](Vector eye, Vector look) {
        r.altMode = 6, r.mode = 6;
        reach(0x34, 4096), reach(0x24, 16777216);
        r.eye = eye, r.look = look;
    };
    const auto levelAngles = [&](uint16_t turn) { s.tiltTarget = 0, s.tilt = 0, s.turn = turn, s.turnTarget = 0; };
    // 020C73D8: every particle scatters around the anchor and drifts back.
    const auto placeParticles = [&] {
        for (Particle& p : particles) {
            send(p, 1, {0, 16384, 204800}, s, host.timer, angles);
            p.mode = 1, p.range = 225280, p.spread = 28672, p.length = 2;
        }
    };
    s.viewFlags &= ~2u;
    switch (s.scene) {
    case 0:  // 020C7C04
        s.anchor = {-24576, -40960, -143360};
        s.turnTarget = 2730, s.turn = 2730, s.tiltTarget = 0, s.tilt = 0;
        s.target = {-19661, 30720, 24576};
        s.count = 40, s.rising = 0, s.speed = 0;
        setFlags(2 | 64);
        showAngles(0);
        frustumRig({0, 0, -57344}, {0, 0, 0});
        cameras();
        for (Particle& p : particles) {
            send(p, 3, {0, 57344, 32768}, s, host.timer, angles);
            p.mode = 1, p.range = 163840, p.spread = 4915, p.length = 1;
            p.origin = {0, 57344, 102400};
        }
        break;
    case 1:  // 020C7B44
        s.speed = 0;
        setFlags(64);
        showAngles(0);
        s.timer = 10020;
        break;
    case 2: {  // 020C78F0
        camera.lens.sine = 2048, camera.lens.cosine = 3547;
        s.anchor = {-40960, 0, 122880};
        const int32_t sign = s.anchor.x > r.eye.x ? -1 : 1;
        s.turnTarget = 0, s.turn = 0, s.tiltTarget = 0, s.tilt = 0;
        const Vector way = detail::ahead({detail::aboutY(angles, uint16_t(s.turn + sign * 29120))});
        s.target = detail::along(s.anchor, 122880, way);
        s.speed = 9011;
        setFlags(2 | 16);
        showAngles(0);
        r.altMode = 2, r.mode = 0;
        reach(0x1C, 40960), reach(0x20, -12288), reach(0x2C, 40960), reach(0x30, -12288);
        reach(0x28, 102400), reach(0x34, 32768), reach(0x24, -102400);
        r.angle = 0, r.eye = {}, r.look = {};
        cameras();
        break;
    }
    case 3:  // 020C7738
        camera.lens.sine = 1266, camera.lens.cosine = 3896;
        s.anchor = {36864, 0, -65536};
        s.turnTarget = 0, s.turn = 0, s.tiltTarget = 0, s.tilt = 0;
        s.target = {-8192, s.anchor.y, 819200};
        s.speed = 0;
        setFlags(2 | 8 | 16 | 64);
        showAngles(0);
        r.altMode = 2, r.mode = 0;
        reach(0x1C, 81920), reach(0x20, 61440), reach(0x2C, 122880), reach(0x30, 20480);
        reach(0x28, 327680), reach(0x34, 122880), reach(0x24, -122880);
        r.angle = 0, r.eye = {0, 0, -40960}, r.look = {0, 0, -40960};
        cameras();
        break;
    case 4:  // 020C75C0
        s.anchor = {40960, 40960, 614400};
        s.target = {-45056, -40960, -286720};
        levelAngles(32760);
        s.roll = 0, s.speed = 0;
        setFlags(2 | 8 | 64);
        showAngles(0);
        frustumRig({0, 40960, 0}, {0, 0, 61440});
        cameras();
        break;
    case 5: case 10:  // 020C7470, 020C6BF0: parked out of sight
        s.anchor = {-1228800, -1228800, 1228800};
        s.turnTarget = 0, s.turn = 0, s.tiltTarget = 0, s.tilt = 0;
        s.speed = 0;
        setFlags(64);
        showAngles(4);
        r.altMode = 0, r.mode = 0;
        for (unsigned offset : {0x1Cu, 0x20u, 0x2Cu, 0x30u, 0x28u, 0x34u, 0x24u}) reach(offset, 0);
        r.angle = 0, r.eye = {};
        cameras();
        break;
    case 6: case 7: case 8: case 9: {  // 020C7238, 020C7094, 020C6EF0, 020C6D40: along a path
        struct Start {
            Vector anchor;
            const PathPoint* path;
            uint32_t address;
            uint16_t turn;
        };
        static const Start starts[] = {{{61440, -40960, -73728}, paths::scene6, 0x020DAFD0, 0},
                                       {{-204800, 266240, 675840}, paths::scene7, 0x020DAFB0, 32760},
                                       {{-225280, 40960, 512000}, paths::scene8, 0x020DAFF0, 16380},
                                       {{81920, -81920, -8192}, paths::scene9, 0x020DB25C, 60060}};
        const Start& start = starts[s.scene - 6];
        if (s.scene == 9) s.spin = 0;
        s.anchor = start.anchor;
        s.path = start.path, s.pathAddress = start.address, s.at = 0;
        s.target = {s.path[0][1], s.path[0][2], s.path[0][3]};
        if (s.path[0][0] == -1) s.flags &= ~32u;
        levelAngles(start.turn);
        s.roll = 0, s.speed = 0;
        setFlags(2 | 8 | 32 | 64);
        showAngles(0);
        frustumRig({0, 40960, 0}, {0, 0, 61440});
        cameras();
        placeParticles();
        break;
    }
    case 11:  // 020C6B14: the nod
        s.count = 40, s.rising = 0, s.speed = 0;
        setFlags(64);
        showAngles(0);
        s.nodSide = s.anchor.y > 36864 ? 1 : 2;
        s.timer = 0, s.phase = 4;
        break;
    case 12: case 13:  // 020C6A10, 020C6924: the swing
        if (s.scene == 12) s.target = s.anchor;
        s.count = 40, s.rising = 0, s.speed = 0;
        setFlags(64);
        showAngles(0);
        s.swingSide = s.anchor.x < 0 ? 2 : 1;
        s.timer = 0, s.phase = 3, s.passed = 0, s.settle = s.scene == 12 ? 1 : 0, s.wobble = 0;
        break;
    case 14: {  // 020C675C: the opening
        s.viewModel = 2;
        host.loadModel();
        models[1].anchor = {0, 491520, 819200};
        s.count = 40, s.rising = 0, s.speed = 0;
        setFlags(2 | 32 | 64);
        const bool left = s.anchor.x >= 0;
        s.path = left ? paths::openingLeft : paths::openingRight;
        s.pathAddress = left ? 0x020DB380 : 0x020DB340;
        s.at = 0;
        s.swingSide = left ? 2 : 1;
        s.target = {s.path[0][1], s.path[0][2], s.path[0][3]};
        if (s.path[0][0] == -1) s.flags &= ~32u;
        models[0].shownTurn = s.turn, s.shownTurn = s.turn;
        models[0].shownTilt = s.tilt, s.shownTilt = s.tilt;
        s.shownRoll = 0;
        models[1].shownTilt = 61516;
        s.scale = {4096, 4096, 4096}, models[0].scale = {4096, 4096, 4096};
        s.head = 0, models[0].head = 0, models[1].head = 0;
        for (Particle& p : particles) p.mode = 5, p.turn = s.turn, p.tilt = s.tilt;
        s.opening = 1;
        break;
    }
    default: break;
    }
}

// What the opening needs from its host besides a scene's frame.
struct OpeningHost {
    std::function<void(uint32_t)> startTask;  // 02010AAC(task, work, 0)
};

namespace detail {
// 020C4E64: the ship shrinks while it steers on, slowing to 94%.
inline void shrink(Scene& s, const PathPoint* path, const AngleTables& angles, const SceneHost& host) {
    for (int32_t& axis : s.scale) axis -= 33;
    s.flags |= 2;
    steer(s, angles);
    accelerate(s);
    s.speed = int32_t(uint32_t(s.speed) * 94u) / 100;
    brake(s, host.startScene);
    flyPath(s, path, angles);
    if (s.swingSide == 1) s.roll = 1456;
    else if (s.swingSide == 2) s.roll = 64064;
    if (s.scale[0] < 33) {
        s.scale = {0, 0, 0};
        // 020C4F54: the title appears.
        if (s.titleVariant == 1) s.title.x = 5373952;
        else if (s.titleVariant == 2) s.title.x = 11403264;
        s.title.y = 6291456;
        s.title.callback = 0x020D53F4;
        s.title.shown = 1;
        s.countdown = 8350;
        s.opening = 3;
    }
}
} // namespace detail

// 020C4718, scene 14's frame. The ship bobs while stopped. Phase 1 flies
// model 2 toward the rig's eye at 3,277 a frame (020C4DD0), shrinking the
// ship once within 335,872 and going on to phase 2 within 98,304, and moves
// the particles; phase 2
// shrinks it until it is gone and the title shows; phase 3 waits out the
// view's countdown and lets the title go (its flag 2); phase 4 starts the
// task at 020C1C70.
inline void runOpening(Scene& s, std::array<Particle, 70>& particles, std::array<Model, 4>& models,
                       const PathPoint* path, const AngleTables& angles, const SceneHost& host,
                       const OpeningHost& opening) {
    if (!(s.flags & 2)) bobAnchor(s, angles);
    switch (s.opening) {
    case 1: {
        Model& flight = models[1];
        const Vector3 eye{s.rig.eye.x, s.rig.eye.y, s.rig.eye.z};
        const int32_t distance = vectorDistance({flight.anchor.x, flight.anchor.y, flight.anchor.z}, eye);
        if (distance <= 335872) detail::shrink(s, path, angles, host);
        if (distance <= 98304) {
            s.opening = 2;
        } else {
            const Vector3 unit = normalizedVector({int32_t(uint32_t(eye.x) - uint32_t(flight.anchor.x)),
                                                   int32_t(uint32_t(eye.y) - uint32_t(flight.anchor.y)),
                                                   int32_t(uint32_t(eye.z) - uint32_t(flight.anchor.z))});
            flight.anchor = detail::along(flight.anchor, 3277, {unit.x, unit.y, unit.z});
        }
        detail::moveParticles(s, particles, angles, host);
        break;
    }
    case 2: detail::shrink(s, path, angles, host); break;
    case 3:
        s.countdown -= 167;
        if (s.countdown >= 0) return;
        s.title.flags |= 2;
        s.titleWait = 0;
        s.opening = 4;
        break;
    case 4:
        opening.startTask(0x020C1C70);
        s.opening = 0;
        break;
    default: break;
    }
}

// 020C2984: every particle is drawn as a thin white triangle from its
// position along its trail, then its trail is cleared. `write` gets each
// register of the geometry engine and its value.
inline void drawParticles(std::array<Particle, 70>& particles,
                          const std::function<void(uint32_t, uint32_t)>& write) {
    for (Particle& p : particles) {
        write(0x04000444, 0);                               // MTX_PUSH
        write(0x04000470, uint32_t(p.position.x));          // MTX_TRANS
        write(0x04000470, uint32_t(p.position.y));
        write(0x04000470, uint32_t(p.position.z));
        for (int i = 0; i < 3; ++i) write(0x0400046C, 4096);  // MTX_SCALE
        write(0x040004A4, 0x3F1000D0);                      // POLYGON_ATTR: both sides, opaque
        write(0x04000500, 0);                               // BEGIN_VTXS: triangles
        write(0x04000480, 0x7FFF);                          // COLOR: white
        write(0x0400048C, 0), write(0x0400048C, 0);         // VTX_16 at the particle
        write(0x0400048C, uint32_t(uint16_t(p.trail[0])) | uint32_t(uint16_t(p.trail[1])) << 16);
        write(0x0400048C, uint16_t(p.trail[2]));            // the trail's end
        write(0x0400048C, 0), write(0x0400048C, 0);         // back at the particle
        write(0x04000504, 0);                               // END_VTXS
        write(0x04000448, 1);                               // MTX_POP
        p.trail = {0, 0, 0};
    }
}

} // namespace spectrobes::credits
