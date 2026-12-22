#pragma once

#include "../game/battle/followups.hpp"
#include "../game/battle/actor_setup.hpp"
#include "../game/battle/controllers.hpp"
#include "../game/battle/hit_reactions.hpp"

#ifdef REFERENCE_TEST
namespace followup_test {
using namespace spectrobes::battle;

struct Events {
    MovementTables tables;
    int sound = 0, amount = 0, status = 0, order = 0;
    uint32_t child = 0;
    Spawn effect{};

    void childEffect(Actor&, uint32_t id, int distance) { child = id; effect.x = distance; }
    void audioControl(int, int id) { sound = -id; }
    MovementTables movementTables() { return tables; }
    void playSound(int, int id) { sound = id; order = 10*order + 1; }
    void number(Unit&, Actor::Effect, int value) { amount = value; order = 10*order + 2; }
    void statusEffect(unsigned, uint32_t definition) { status = definition; order = 10*order + 3; }
    void spawn(uint32_t definition, Spawn spawn) {
        child = definition;
        effect = spawn;
        order = 10*order + 4;
    }
};

struct ReactionEvents {
    Actor attached;
    bool linked = true;
    int stopped = 0;
    unsigned first = 0, second = 0;
    void audioControl(unsigned, unsigned id) { stopped = id; }
    Actor* attachment() { return linked ? &attached : nullptr; }
    void detach() { linked = false; }
    void spawn(const Launch& request) { (first ? second : first) = request.definition; }
};

extern "C" bool unitContact(const uint8_t* image, unsigned length, int* p) {
    const auto tag = controllerTag({image, length, 0x020957E0}, p[0]);
    Unit unit;
    unit.state = 7;
    unit.flags = p[1];
    unit.altitude = 51;
    unit.vertical = 52;
    unit.offset.y = 53;
    unit.rotation[1].angle = 54;
    unit.rotation[2] = {55, 0, 56, 0, 57};
    unit.velocity = {58, 59};
    Techniques move;
    move.healthPhase = p[2];
    move.returnEffectShown = p[3];
    uint16_t heldSelect = 60;
    ReactionEvents events;
    events.linked = p[4];
    if (!interruptTechnique(tag, unit, move, heldSelect, p[5], p[6], events)) return false;
    const int output[] = {
        unit.state, unit.flags, unit.altitude, unit.vertical, unit.offset.y, unit.rotation[1].angle,
        unit.rotation[2].acceleration, unit.rotation[2].velocity, unit.rotation[2].angle,
        unit.velocity.x, unit.velocity.y, unit.friction, heldSelect, move.returnEffectShown,
        events.linked, events.attached.retire, events.stopped, int(events.first), int(events.second)
    };
    std::copy_n(output, 19, p);
    return true;
}

extern "C" bool setupActor(const uint8_t* image, unsigned length, const uint8_t* atan,
                            const int32_t* sine, const int32_t* scales, int* p) {
    Events host{{atan, sine}};
    std::vector<Unit> units(2);
    auto& owner = units[0];
    owner.center = {100000, 200000};
    owner.altitude = 4096;
    owner.offset = {22, 33, 44};
    owner.radius = p[1];
    units[1].center = {23888, 456001};
    units[1].present = true;
    Combat combat;
    combat.teams[0].hp[1] = p[2];
    CameraRig camera(0);
    camera.orbit.pitch = p[3];
    camera.orbit.yaw = p[4];
    Actor actor;
    actor.aim = {1, 0, 45678};
    actor.direction = p[5];
    actor.center = {113355, 224466};
    actor.altitude = 7890;
    actor.offset = {21, 22, 23};
    actor.effect = Actor::Effect::damage;
    actor.effectValue = 35;
    actor.force = 555;
    actor.flags = 2;
    ActorSetup<Events> setup{host, actor, &owner, camera, {units, combat, host.tables},
                             scales, unsigned(p[6]), uint16_t(p[7]), uint16_t(p[8])};
    const auto tag = controllerTag({image, length, 0x020957E0}, p[0]);
    if (!setup.initialize(tag)) return false;
    const int output[] = {
        actor.direction, actor.vertical, actor.offset.x, actor.offset.z, actor.offset.y, actor.center.x,
        actor.center.y, actor.altitude, actor.rotation[0].angle, actor.rotation[1].angle, actor.scale.x,
        actor.scale.y, actor.scale.z, actor.radius, actor.force, int(actor.effectValue), actor.lifetime,
        actor.affinity, int(actor.effect), actor.flags, actor.power, host.sound, int(host.child), host.effect.x
    };
    std::copy_n(output, 24, p);
    return true;
}

extern "C" bool contactAction(unsigned tag, const uint8_t* atan, const int32_t* sine, int* p) {
    Events host{{atan, sine}};
    Unit target, owner;
    target.index = p[0];
    target.slot = target.index % 3;
    target.side = target.index / 3;
    target.center = {123456, 234567};
    target.altitude = 34789;
    target.velocity = {879, -456};
    target.rotation[0].angle = 789;
    target.rotation[1].angle = 111;
    target.rotation[1].velocity = 222;
    target.knockbackScale = 3072;
    target.flags = p[1];
    target.action = p[2];
    target.timers[1] = p[3];
    target.timers[2] = p[4];
    target.timers[3] = p[5];
    owner.rotation[0].angle = p[6];
    Actor actor;
    actor.owner = p[7];
    actor.side = actor.owner / 3;
    actor.flags = p[8];
    actor.direction = p[9];
    actor.rotation[0].angle = p[10];
    actor.center = {112233, 223344};
    actor.velocity = {234, 567};
    actor.altitude = 8300;
    actor.radius = 1234;
    actor.modelFlags = 123;
    actor.delay = 71;
    actor.force = 5678;
    actor.baseForce = 7654;
    actor.effectValue = p[14];
    int16_t hp = 567;
    const Unit* caster = actor.owner == target.index ? &target : &owner;
    if (!finishContact(tag, actor, target, caster, hp, p[11], Mode(p[12]), p[13], host)) return false;
    const auto& child = host.effect;
    const int out[] = {
        actor.velocity.x, actor.velocity.y, actor.altitude, actor.radius, actor.retire, actor.modelFlags,
        actor.force, int(actor.effectValue), hp, target.pending, target.timers[1], target.timers[2],
        target.timers[3], target.velocity.x, target.velocity.y, target.rotation[0].angle,
        target.rotation[1].angle, target.rotation[1].velocity, host.order, host.sound, host.amount, host.status,
        int(host.child), int(child.side), child.direction, child.x, child.z, child.height, child.owner
    };
    std::copy_n(out, 29, p);
    return true;
}

extern "C" int predicate(unsigned tag, unsigned caster, unsigned index, int timer) {
    Actor actor;
    Unit unit;
    actor.side = caster / 3;
    actor.owner = caster;
    unit.side = index / 3;
    unit.index = index;
    unit.timers[1] = timer;
    auto result = checkContact(tag, actor, unit);
    return result ? int(*result) : -1;
}
} // namespace followup_test
#endif
