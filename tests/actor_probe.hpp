#pragma once

#include "../game/battle/actor.hpp"

namespace actor_test {
using namespace spectrobes::battle;

struct Script {
    int id = 0, releases = 0;
    void restart(int next) { id = next; }
    Instruction next() { return {Instruction::Op::wait, uint16_t(3 + id), uint32_t(100 + id)}; }
    bool execute(Actor&, Instruction) { return false; }
    void releaseActor(Actor&) { ++releases; }
};

#ifdef REFERENCE_TEST
extern "C" void actorFrame(int* p, const int32_t* sine) {
    Actor a;
    Arena arena{70, 60, 0, 0, {-4, 2, 5}};
    std::vector<Unit> units(1);
    auto& owner = units[0];
    owner.center = {123456, 456789};
    owner.altitude = 512;
    owner.offset = {7, 9, 8};
    a.owner = 0;
    a.present = true;
    a.lifetime = p[0];
    a.flags = p[1];
    a.state = p[2];
    a.pending = p[3];
    a.wait = p[4];
    a.direction = p[5];
    a.thrust = p[6];
    a.friction = p[7];
    a.velocity = {p[8], p[9]};
    a.limit = p[10];
    a.speed = p[11];
    a.lift = p[12];
    a.gravity = p[13];
    a.bounce = p[14];
    a.vertical = p[15];
    a.offset = {p[16], p[18], p[17]};
    a.center = {p[19], p[20]};
    a.altitude = p[21];
    for (int i = 0; i < 3; ++i) {
        const auto* axis = p+22+i*4;
        a.rotation[i] = {axis[0], axis[1], axis[2], axis[3], p[34+i]};
        owner.rotation[i].angle = (i + 1) * 12345;
    }
    Script script;
    a.countdown();
    a.move(arena, {nullptr, sine});
    a.runScript(units, script);
    a.publish(arena);
    a.finish(script);
    const int out[] = {a.lifetime, a.state, a.velocity.x, a.velocity.y, a.speed, a.vertical,
        a.center.x, a.center.y, a.altitude, a.position.x, a.position.y, a.position.z,
        a.action, a.wait, int(a.frameValue), a.present, script.releases};
    for (int v : out) *p++ = v;
    for (const auto& axis : a.rotation) {
        *p++ = axis.angle;
        *p++ = axis.velocity;
    }
}
#endif
} // namespace actor_test
