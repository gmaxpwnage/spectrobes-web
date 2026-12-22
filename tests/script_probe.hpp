#pragma once

#include "../game/battle/unit_script.hpp"
#include "../game/battle/actor_script.hpp"
#include <cassert>

namespace script_test {
using namespace spectrobes::battle;

struct Services {
    Actor actor;
    bool linked = true;
    uint32_t spawned = 0, bank = 0, soundId = 0;
    Actor* attachment() { return linked ? &actor : nullptr; }
    void detach() { linked = false; }
    void sound(uint32_t group, uint32_t id) { bank = group; soundId = id; }
    std::vector<uint32_t> numbers{};
    size_t drawn = 0;
    uint32_t random() { return drawn < numbers.size() ? numbers[drawn++] : 0; }
    void heal(int value) { health = value; }
    uint32_t trace = 0;
    void record(uint32_t value) { trace = trace * 31 + value; }
    void audioControl(unsigned a, unsigned b) { record(a); record(b); }
    void spawn(uint32_t id, const Spawn& spawn) {
        record(id);
        record(spawn.argument);
        record(spawn.side);
        record(spawn.direction);
        record(spawn.x);
        record(spawn.z);
        record(spawn.height);
    }
    Launch request;
    void spawn(const Launch& launch) {
        request = launch;
        if (launch.source == Launch::Source::target) return;
        if (launch.source == Launch::Source::teammate && launch.teammate != 0) return;
        if (launch.attach) linked = true;
        spawned = launch.definition;
    }
    int leaderFriction(unsigned) { return 987; }
    std::vector<Unit> units;
    Combat combat;
    MovementTables tables{};
    int health = 1;
    void defeatPartners() {}
    void partnerFinished(unsigned) {}
    void restrictCommands(unsigned) {}
    int hp() { return health; }
    Targeting targeting() { return {units, combat, tables}; }
    void bindClip(int, int, Animation::Track& t) {
        t.finished = false;
        t.frame = 0;
    }
};

inline void testScript() {
    using Error = ScriptCursor::Error;
    Services host;
    Unit unit;
    const uint8_t program[] = {
        0x1C, 0xD9, 9, 2, 4, 0, 0, 0, // branch to itself
        0xFF, 0xFF, 0, 0,             // unknown handler
        3, 0, 0, 128                   // missing frame value
    };
    for (unsigned i = 0; i < 4; ++i) {
        UnitScript<Services> script({program, sizeof(program), 4}, 0, host);
        script.cursor = std::array<unsigned, 4>{4, 12, 16, 5}[i];
        unit.wait = 1;
        unit.runScript(script);
        const Error expected[] = {Error::runaway, Error::unknownCommand, Error::badAddress, Error::badAddress};
        assert(script.error == expected[i]);
    }
}

#ifdef REFERENCE_TEST
extern "C" int techniqueTest(unsigned tag, const uint8_t* atan, const int32_t* sine, int* data) {
    Services host;
    host.tables = {atan, sine};
    host.units.resize(6);
    for (int i = 0; i < 6; ++i) {
        auto& u = host.units[i];
        u.present = true;
        u.slot = i % 3;
        u.side = i / 3;
        u.center = {10000*i, 20000*i};
        host.combat.teams[u.side].hp[u.slot] = 1;
    }
    auto& u = host.units[data[0]];
    u.aim.bearing = data[1];
    u.direction = data[2];
    u.rotation[0].angle = data[3];
    u.rotation[1].angle = 7;
    u.rotation[1].velocity = 9;
    u.rotation[1].acceleration = 11;
    u.gravity = -192;
    u.vertical = 13;
    u.altitude = 15;
    u.offset.y = 17;
    u.velocity = {19, 21};
    u.thrust = 23;
    Techniques t{25, 27};
    if (!t.execute(tag, u, host, -512)) return 0;
    const int result[] = {
        u.direction, u.rotation[0].angle, u.rotation[1].angle, u.rotation[1].velocity,
        u.rotation[1].acceleration, u.gravity, u.vertical, u.altitude, u.offset.y, u.velocity.x,
        u.velocity.y, u.thrust, u.speed, u.state, t.savedFacing, t.returnFacing, t.special,
        int(host.bank), int(host.soundId), int(host.trace), u.aim.index, u.aim.bearing, u.aim.distance,
        u.rotation[0].acceleration, u.rotation[0].velocity, u.rotation[2].velocity, u.rotation[2].angle,
        u.friction, u.center.x, u.center.y, u.flags, u.parameter, t.ticks, t.previous, t.phase, t.stage
    };
    for (int v : result) *data++ = v;
    return 1;
}

extern "C" void createUnit(const uint8_t* image, unsigned length, const int32_t* scales, int* p) {
    Services host;
    UnitScript<Services> s({image, length, 0x020957E0}, unsigned(p[0]), host);
    Unit u;
    RosterEntry entry{unsigned(p[1]), uint16_t(p[2]), uint16_t(p[3]), uint16_t(p[4]),
                      int16_t(p[5]), int16_t(p[6]), uint16_t(p[7]), uint16_t(p[8]), {1, 3, 2}};
    int16_t hp = 0;
    bool ok = s.initialize(u, p[9], entry, hp, p[9]/3, p[10], {p[11], p[13], p[12]}, p[14], scales);
    const int result[] = {
        ok, int(u.identifier), int(s.primary), int(s.secondary), int(s.cursor),
        u.wait, u.hidden, u.kind, u.species, u.affinity, u.maxHp, u.attack, u.defense, hp,
        u.index, u.slot, int(u.side), s.phase, u.flags, u.effects, u.pending, u.direction,
        u.friction, u.limit, u.gravity, u.bounce, u.radius, u.knockbackScale, u.center.x,
        u.center.y, u.altitude, u.home.x, u.home.z, u.home.y, u.rotation[0].angle,
        s.animation.speed, u.scale, u.shadowScale, s.previousPhase, u.commandStyle,
        entry.home.x, entry.home.z, entry.home.y
    };
    for (int v : result) *p++ = v;
    for (const auto& axis : u.rotation) {
        *p++ = axis.damping;
        *p++ = axis.limit;
    }
}

extern "C" void replayAim(const uint8_t* image, const uint8_t* atan, const int32_t* sine, int* p) {
    Services host;
    host.tables = {atan, sine};
    host.units.resize(6);
    Unit& u = host.units[p[0]];
    u.side = p[0]/3;
    u.rotation[0].angle = p[1];
    u.radius = 5000;
    u.parameter = p[2];
    u.aim.center = {1, 2};
    u.aim.altitude = 3;
    host.health = p[3];
    const unsigned other = 1-u.side;
    for (int i = 0; i < 3; ++i) {
        auto& enemy = host.units[other*3+i];
        enemy.present = p[4+i*4];
        host.combat.teams[other].hp[i] = p[5+i*4];
        enemy.center = {p[6+i*4], p[7+i*4]};
        enemy.altitude = i+78;
        enemy.radius = 4096;
    }
    UnitScript<Services> script({image, 40, 4}, 0, host);
    script.cursor = 4;
    u.wait = 1;
    u.runScript(script);
    p[0] = u.aim.index;
    p[1] = u.aim.distance;
    p[2] = u.aim.bearing;
    p[3] = u.aim.center.x;
    p[4] = u.aim.center.y;
    p[5] = u.aim.altitude;
    p[6] = u.parameter;
    p[7] = u.wait;
    p[8] = u.velocity.x;
    p[9] = u.velocity.y;
    p[10] = script.cursor - 4;
}

extern "C" void replayLaunch(const uint8_t* image, unsigned length, const int32_t* sine, int* p) {
    Services host;
    std::vector<Unit> units(6);
    const int caster = p[0], target = p[1];
    for (int i = 0; i < 6; ++i) {
        auto& u = units[i];
        u.side = i / 3;
        u.present = i != p[2];
        u.affinity = i % 4;
        u.attack = 400 + i;
        u.action = 5 + i;
        u.center = {p[4]+41*i, p[5]-32*i};
        u.altitude = p[6]+i;
        u.offset = {31, 88, -22};
        for (int j = 0; j < 3; ++j) u.rotation[j].angle = p[7+j] + 131073*i;
    }
    ScriptImage data{image, length, 0x020957E0};
    UnitScript<Services> program(data, 0, host);
    program.cursor = p[10];
    auto& unit = units[caster];
    program.execute(unit, program.next());
    ActorScript<Services> script(data, host.request.definition, host);
    Actor actor;
    const bool created = script.launch(actor, host.request, caster, target, units,
                                       [&](int slot) { return slot != p[3]; }, {nullptr, sine});
    p[0] = program.cursor;
    p[1] = created;
    p[2] = host.request.attach;
    p[3] = actor.owner;
    p[4] = actor.center.x;
    p[5] = actor.center.y;
    p[6] = actor.altitude;
    p[7] = actor.direction;
    p[8] = actor.power;
    p[9] = actor.affinity;
    p[10] = script.ownerAction;
    p[11] = script.argument;
}

extern "C" void replayActor(const uint8_t* image, unsigned length, unsigned definition,
                            unsigned action, unsigned frames, int* p) {
    Services host;
    ActorScript<Services> s({image, length, 0x020957E0}, definition, host);
    Actor a;
    s.initialize(a, {1, -69, 51, -25, 12});
    auto& anim = s.animation;
    for (uint32_t value : std::initializer_list<uint32_t>{
             unsigned(s.error), s.cursor, s.update, a.wait, unsigned(a.hidden), a.side,
             unsigned(a.lifetime), unsigned(a.effect), a.flags, a.effects, a.pending,
             unsigned(a.direction), unsigned(a.friction), unsigned(a.limit), unsigned(a.gravity),
             unsigned(a.bounce), unsigned(a.radius), unsigned(a.center.x), unsigned(a.center.y),
             unsigned(a.altitude), unsigned(a.rotation[0].angle), unsigned(anim.speed),
             unsigned(a.scale.x), unsigned(a.scale.y), unsigned(a.scale.z), unsigned(a.power),
             a.recovery, unsigned(a.multiplier), s.model, a.impact, a.delay, unsigned(a.force),
             unsigned(a.reactOnContact)})
        *p++ = int(value);
    for (const auto& axis : a.rotation) {
        *p++ = axis.damping;
        *p++ = axis.limit;
    }
    a.pending = 256 + action;
    for (auto& track : anim.tracks) track.present = true;
    for (unsigned tick = 0; tick < frames; ++tick) {
        for (auto& t : anim.tracks) {
            if (t.playing) t.frame += 4096;
            if (t.frame >= 48 * 4096) t.finished = true;
        }
        a.runScript({}, s);
        a.pending = 0;
        for (uint32_t value : std::initializer_list<uint32_t>{
                 unsigned(s.error), s.cursor, s.update, a.wait, a.action, a.effects, a.frameValue,
                 unsigned(a.retire), host.bank, host.soundId, host.trace})
            *p++ = int(value);
        for (const auto& t : anim.tracks) {
            *p++ = t.frame;
            *p++ = t.speed;
            *p++ = t.playing | (t.loop << 1);
        }
        if (a.retire || !a.wait || !s.valid()) break;
    }
}

extern "C" void replayUnit(const uint8_t* image, unsigned length, unsigned definition,
                           unsigned entry, unsigned frames, int* p, const int32_t* sine, const uint8_t* atan) {
    Services host;
    host.tables = {atan, sine};
    UnitScript<Services> s({image, length, 0x020957E0}, definition, host);
    Unit u;
    host.units.resize(6);
    host.units[0].present = true;
    host.combat.teams[0].hp[0] = 1;
    u.reaction = s.reaction();
    u.wait = 1;
    u.radius = 4096;
    u.friction = 987;
    u.fallback = 8;
    s.cursor = entry;
    auto& anim = s.animation;
    anim.speed = 3584;
    for (unsigned i = 0; i < 4; ++i) anim.tracks[i].present = i != 2;
    for (unsigned tick = 0; tick < frames; ++tick) {
        for (auto& t : anim.tracks) {
            if (t.present && t.playing) t.frame += 4096;
            if (t.frame >= 40 * 4096) t.finished = true;
        }
        u.runScript(s);
        for (uint32_t value : std::initializer_list<uint32_t>{
                 unsigned(s.error), s.cursor, s.primary, s.secondary, u.action, u.effects,
                 u.wait, u.state, u.parameter, u.fallback, u.frameValue, unsigned(u.friction),
                 anim.index, anim.options, unsigned(host.linked), unsigned(host.actor.retire),
                 s.duration, s.firstEffect, s.secondEffect, host.bank, host.soundId, host.spawned,
                 unsigned(u.radius), s.phase, s.previousPhase, unsigned(u.reaction),
                 unsigned(u.velocity.x), unsigned(u.velocity.y), u.flags, s.repeats,
                 unsigned(u.offset.y), unsigned(u.rotation[1].angle), unsigned(u.rotation[2].angle), unsigned(u.rotation[0].angle), unsigned(u.direction),
                 unsigned(u.speed), unsigned(u.vertical), unsigned(u.altitude), unsigned(u.gravity), host.trace})
            *p++ = int(value);
        for (const auto& t : anim.tracks) {
            *p++ = t.frame;
            *p++ = t.speed;
            *p++ = t.playing | (t.loop << 1);
        }
        if (!u.wait || !s.valid()) break;
    }
}
#endif
} // namespace script_test
