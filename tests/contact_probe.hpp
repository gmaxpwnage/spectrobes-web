#pragma once

#include "../game/battle/contacts.hpp"
#include <cassert>

namespace contact_test {
using namespace spectrobes::battle;

struct Host {
    MovementTables movementTables() { return {}; }
    int reject = -1, amount = -1;
    unsigned trace = 0;
    bool consume = false;
    bool contact(Contact event, Actor& actor, Unit&) {
        trace = trace * 11 + unsigned(event) + 1;
        if (consume && event == Contact::actorResponse) actor.radius = 0;
        return int(event) != reject;
    }
    void number(Unit&, Actor::Effect effect, int value) {
        amount = value;
        trace = trace * 11 + 6 + unsigned(effect);
    }
};

inline void testContacts() {
    Host host;
    Combat combat;
    Records records;
    std::vector<Actor> actors(1);
    std::vector<Unit> units(6);
    auto& actor = actors.front();
    actor.present = actor.reactOnContact = true;
    actor.flags = 2;
    actor.effect = Actor::Effect::damage;
    actor.power = 100;
    actor.radius = 4096;
    actor.affinity = 1;
    for (unsigned i = 3; i < 6; ++i) {
        auto& u = units[i];
        u.present = true;
        u.radius = 4096;
        u.side = 1;
        u.affinity = 2;
        u.flags = 16;
    }
    combat.teams[1].hp.fill(10);
    units[3].center.x = 8192;
    host.consume = true;
    resolveContacts(actors, units, combat, records, host);
    assert(actor.lastTarget == 4 && actor.pending == 0x207);
    assert(combat.teams[1].hp[1] == 0 && combat.teams[1].hp[2] == 10);
    assert(records.sides[1].damageTaken == 62 && host.amount == 62);
}

#ifdef REFERENCE_TEST
extern "C" void impactTest(int* p, const uint8_t* atan, const int32_t* sine) {
    Actor a;
    Unit u, owner;
    a.filter = Actor::Filter(p[0]);
    a.response = Actor::Response(p[1]);
    a.side = p[2];
    a.owner = p[3];
    a.force = p[4];
    a.delay = p[5];
    a.radius = 5000;
    a.center = {p[6], p[7]};
    a.direction = p[8];
    u.center = {p[9], p[10]};
    u.knockbackScale = p[11];
    u.timers[0] = p[12];
    u.timers[1] = p[13];
    u.action = p[14];
    u.flags = p[15];
    u.rotation[0].angle = u.rotation[1].angle = u.rotation[1].velocity = 87;
    owner.center = {4000, -18000};
    p[0] = accepts(a, u, 0);
    applyImpact(a, u, a.owner ? &owner : &u, {atan, sine}, a.response);
    p[1] = a.radius;
    p[2] = u.timers[0];
    p[3] = u.timers[1];
    p[4] = u.velocity.x;
    p[5] = u.velocity.y;
    p[6] = u.rotation[0].angle;
    p[7] = u.rotation[1].angle;
    p[8] = u.rotation[1].velocity;
}

extern "C" void contactReaction(int* p) {
    Unit unit;
    Actor actor;
    Records records;
    unit.identifier = 123;
    unit.reaction = p[0] ? Unit::Reaction::guard : Unit::Reaction::recordDefeat;
    unit.state = p[1];
    unit.flags = p[2];
    unit.action = p[3];
    unit.pending = p[4];
    actor.effect = Actor::Effect(p[5]);
    actor.impact = p[6];
    reactToDamage(actor, unit, p[7], records);
    p[0] = unit.state;
    p[1] = unit.pending;
    p[2] = records.sides[0].defeatedUnit;
}

extern "C" void contactTest(int* p) {
    Host host;
    Combat combat;
    Records records;
    std::vector<Actor> actors(1);
    std::vector<Unit> units(1);
    auto& a = actors[0];
    auto& u = units[0];
    a.present = u.present = true;
    a.side = 1;
    a.effect = Actor::Effect(p[0]);
    a.flags = p[1];
    a.power = p[2];
    a.recovery = p[3];
    a.multiplier = p[4];
    a.affinity = p[5];
    a.radius = p[6];
    a.reactOnContact = p[7];
    a.pending = p[8];
    u.flags = p[9];
    u.kind = p[10];
    u.affinity = p[11];
    u.defense = p[12];
    u.action = p[13];
    u.radius = p[14];
    u.center = {p[15], p[16]};
    u.maxHp = 500;
    u.timers = {0, 0, 3, 7};
    auto& hp = combat.teams[0].hp[0];
    hp = p[17];
    records.sides[1].attackStage = p[18];
    records.sides[0].defenseStage = p[19];
    host.reject = p[20];
    const int raw = damage(a, u, records);
    resolveContacts(actors, units, combat, records, host);
    const int result[] = {raw, hp, int(records.sides[0].damageTaken), a.pending, a.lastTarget,
                          u.timers[2], u.timers[3], host.amount, int(host.trace)};
    for (int v : result) *p++ = v;
}
#endif
} // namespace contact_test
