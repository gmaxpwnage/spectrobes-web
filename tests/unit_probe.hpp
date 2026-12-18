#pragma once

#include "../game/battle/unit.hpp"
#include <cassert>

namespace unit_test {
using namespace spectrobes::battle;

struct Script {
    unsigned trace = 0;
    void restart(int id) { trace = trace * 31 + id; }
    Instruction next() { trace *= 31; return {Instruction::Op::wait, 3, 7}; }
    template<class Object> bool execute(Object&, Instruction) { return false; }
};

inline void testUnit() {
    Script host;
    Unit unit;
    unit.timers = {3, 0, 1, 2};
    unit.fallback = 8;
    unit.countdown(host);
    assert(unit.wait == 1 && host.trace == 8);
    assert(unit.request(0x204));
    assert(!unit.request(0x1ff));
    unit.runScript(host);
    assert(unit.action == 4 && unit.wait == 3 && unit.frameValue == 7 && host.trace == (8*31+4)*31);
    unit.present = unit.hidden = unit.retire = true;
    unit.finish();
    assert(!unit.present && !unit.hidden && !unit.retire);
}

#ifdef REFERENCE_TEST
struct Program {
    int cursor = 0, id = 0;
    void restart(int target) { id = target; cursor = 0; }
    Instruction next() {
        using Op = Instruction::Op;
        ++cursor;
        if (id == 1) {
            if (cursor == 1) return {Op::remember};
            if (cursor == 2) return {Op::setParameter, 143};
            return {Op::jump, 2};
        }
        if (id == 3) return {Op::fallback};
        return {Op::wait, uint16_t(5 + id), uint32_t(100 + id)};
    }
    bool execute(Unit&, Instruction) { return false; }
};

extern "C" void unitCommands(int* p) {
    Program program;
    Unit u;
    u.action = p[0];
    u.fallback = 2;
    u.pending = p[1];
    u.request(p[2]);
    u.effects = p[3];
    u.wait = p[4];
    for (int i = 0; i < 4; ++i) u.timers[i] = p[5+i];
    u.countdown(program);
    u.runScript(program);
    const int result[] = {u.action, u.pending, u.fallback, u.state, u.wait, u.parameter,
        int(u.frameValue), u.timers[0], u.timers[1], u.timers[2], u.timers[3], program.id};
    for (int v : result) *p++ = v;
}

extern "C" void unitMotion(int* p, const uint8_t* atan, const int32_t* sin, const int32_t* scales) {
    Unit u;
    u.flags = p[0];
    u.state = p[1];
    u.direction = p[2];
    u.thrust = p[3];
    u.friction = p[4];
    u.velocity = {p[5], p[6]};
    u.limit = p[7];
    u.speed = p[8];
    u.lift = p[9];
    u.gravity = p[10];
    u.bounce = p[11];
    u.vertical = p[12];
    u.radius = p[13];
    u.push = {p[14], p[15]};
    u.offset = {p[16], p[18], p[17]};
    u.center = {p[19], p[20]};
    u.altitude = p[21];
    for (int i = 0; i < 3; ++i) {
        int* a = p + 22 + 4*i;
        u.rotation[i] = {a[0], a[1], a[2], a[3], p[34+i]};
    }
    MovementTables tables{atan, sin};
    u.move(tables);
    u.publish({70, 60, 35*4096, 1341, {-4, 2, 5}, scales}, tables);
    const int result[] = {u.state, u.velocity.x, u.velocity.y, u.speed, u.vertical, u.center.x,
        u.center.y, u.altitude, u.position.x, u.position.y, u.position.z, u.shadowScale,
        u.shadow.x, u.shadow.y, u.shadow.z};
    for (int v : result) *p++ = v;
    for (auto& axis : u.rotation) {
        *p++ = axis.angle;
        *p++ = axis.velocity;
    }
}
#endif
} // namespace unit_test
