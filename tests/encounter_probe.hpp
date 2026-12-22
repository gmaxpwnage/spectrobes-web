#pragma once

#include "scene_probe.hpp"
#include <cstring>
#include "../game/battle/resources.hpp"
#include "../game/battle/programs.hpp"

namespace encounter_test {
using namespace spectrobes::battle;

struct Services : scene_test::Arena, BattleModels {
    void notice(int, int) {}
    void playSound(unsigned, unsigned) {}
    void audioControl(unsigned, unsigned) {}
    void unitCallback(uint32_t, unsigned, Unit&) { assert(false && "unhandled unit controller"); }
    void actorCallback(uint32_t, unsigned, Actor&) { assert(false && "unhandled actor controller"); }
    bool onContact(uint32_t, Actor&, Unit&) {
        assert(false && "unhandled contact callback");
        return false;
    }
};

inline void testFormation() {
    assert(!Stage::decode({}, {}, 41, 0));
    assert(!Stage::decode({}, {}, 0, 0));
    uint8_t record[888]{};
    assert(!Lineup::decode({record, sizeof(record)-1}, 1));
    const auto team = Lineup::decode({record, sizeof(record)}, 1);
    assert(team && team->members[2].identifier == 225);

    Scene scene;
    Stage stage;
    stage.arena.width = 256;
    stage.arena.depth = 320;
    stage.formations[2][0] = {24, 37};
    auto first = stage.position(0, 2, 0);
    auto second = stage.position(1, 2, 0);
    assert(first.x == 280 && first.y == 293);
    assert(second.x == 487 && second.y == 538);
    scene.combat.comboSide = 0;
    scene.begin(Mode::normal, 2);
    assert(stage.formation(scene, 32, 0, 2) == 2);
    assert(stage.formation(scene, 32, 1, 2) == 0);
    assert(stage.formation(scene, 33, 1, 2) == 2);
    scene.begin(Mode::variant, 2);
    assert(stage.formation(scene, 33, 1, 2) == 0);

    Programs<Services> host(scene, {nullptr, 0, 0x020957E0});
    std::array<Lineup, 2> lineups{};
    lineups[0].formation = 5;
    assert(!host.deployTeams(stage, 33, lineups));
    lineups[0].formation = 0;
    lineups[0].members[0].kind = 1;
    assert(!host.deployTeams(stage, 33, lineups));
    assert(!scene.units[0].present);
}

inline void testPrograms() {
    testFormation();
    Scene scene;
    scene.begin(Mode::normal, 0);
    // Synthetic definitions with no model resources or callbacks.
    const uint8_t image[512]{};
    Programs<Services> host(scene, {image, sizeof(image), 0x1000});
    RosterEntry entry{1, 2, 0, 1, 100, 200, 100, 10};
    assert(host.load(0, 0x1000, entry, 0, {296, 0, 290}));
    assert(host.load(3, 0x1000, entry, 0, {296, 0, 300}));
    assert(!host.load(0, 0x1000, entry, 0, {}));
    auto& leader = scene.units[0];
    auto& opponent = scene.units[3];
    auto& script = host.script(0);
    auto& turns = scene.turns[0];
    script.secondary = 0x0209EB10;
    script.duration = 90;
    script.firstEffect = 0x210;
    script.secondEffect = 0x211;
    scene.actions[0].age = 360;
    turns.granted = 1;
    host.control(0, leader);
    assert(!turns.granted && turns.remaining == 90);
    assert(leader.pending == 0x211 && !scene.actions[0].age);

    const Targeting targeting{scene.units, scene.combat, host.movementTables()};
    targeting.select(leader, 0);
    assert(leader.aim.index == 3 && leader.aim.distance == 10*4096);
    assert(!targeting.inReach(leader, 100, 9));
    opponent.center.y -= 4096;
    assert(targeting.inReach(leader, 100, 9));
    assert(leader.aim.center.y == opponent.center.y + 4096);

    // An interrupted jump can clear the airborne state, offset and
    // upward speed while leaving unrelated flags untouched.
    leader.flags = 49;
    leader.state = 257;
    leader.vertical = leader.offset.y = leader.altitude = 123;
    auto& heldSelect = scene.actions[0].heldSelect;
    assert(interruptTechnique(0x020AA630, leader, script.techniques, heldSelect, 0, 0, script.host));
    assert(leader.state == 256 && leader.flags == 48);
    assert(!leader.vertical && !leader.offset.y && !leader.altitude);

    Launch launch;
    launch.definition = 0x1120;
    launch.source = Launch::Source::target;
    for (unsigned i = 0; i < Scene::actorCount; ++i) {
        assert(host.launch(0, launch) == int(i));
        const auto& actor = scene.actors[i];
        assert(actor.center.y == opponent.center.y && actor.aim.center.y == leader.aim.center.y);
        assert(actor.owner == 0 && actor.power == entry.attack && actor.hidden);
    }
    scene.actors[7].retire = true;
    assert(host.launch(0, launch) == -1);
    scene.updateActors(Pass::finishActors, host);
    assert(host.launch(0, launch) == 7 && host.releases == 1);

    // Both invalid offsets would still lie inside the borrowed image.
    // Reject them before reading from the following record.
    script.restart(32);
    host.actorScript(7).restart(8);
    assert(!script.valid() && !host.actorScript(7).valid());
}

#ifdef REFERENCE_TEST
extern "C" void enemyRing(const int32_t* scales, int* p) {
    Actor ring;
    ring.retire = p[3];
    updateEnemyRing(ring, p[0], p[1], p[2], scales);
    p[0] = ring.scale.x;
    p[1] = ring.scale.y;
    p[2] = ring.modelFlags;
    p[3] = ring.retire;
}

extern "C" bool actorEffect(const uint8_t* image, unsigned length, const int32_t* sine, int* p) {
    Actor actor;
    CameraRig camera(0);
    camera.orbit.yaw = p[1];
    camera.orbit.pitch = p[2];
    actor.direction = p[3];
    actor.altitude = 42;
    const auto tag = controllerTag({image, length, 0x020957E0}, p[0]);
    if (!updateEffect(tag, actor, camera, {nullptr, sine})) return false;
    p[0] = actor.velocity.x;
    p[1] = actor.velocity.y;
    p[2] = actor.altitude;
    p[3] = actor.rotation[0].angle;
    p[4] = actor.rotation[1].angle;
    return true;
}

extern "C" void leaderInput(int* p) {
    std::vector<Unit> units(6);
    Combat combat;
    const int side = p[0];
    combat.flags = p[1];
    for (int i = 0; i < 3; ++i) {
        auto& unit = units[side*3+i];
        unit.side = side;
        unit.present = p[4+i*4];
        combat.teams[side].hp[i] = p[5+i*4];
        unit.action = p[6+i*4];
        unit.pending = p[7+i*4];
        unit.direction = 100+i;
        unit.thrust = 200+i;
        unit.rotation[0].angle = 300+i;
    }
    controlLeader(units, combat, side, p[2], p[3], 2210);
    for (int i = 0; i < 3; ++i) {
        const auto& unit = units[side*3+i];
        *p++ = unit.pending;
        *p++ = unit.direction;
        *p++ = unit.thrust;
        *p++ = unit.rotation[0].angle;
    }
}

extern "C" int controlUnit(const uint8_t* image, unsigned length, const uint8_t* atan,
                           const int32_t* sine, int* data) {
    Scene scene;
    for (int i = 0; i < 6; ++i) {
        auto& u = scene.units[i];
        u.index = i;
        u.slot = i % 3;
        u.side = i / 3;
        u.present = true;
        u.center = {i*20000, i*15000};
        u.radius = 18000;
        scene.combat.teams[u.side].hp[i%3] = i+1;
    }
    auto& unit = scene.units[data[1]];
    auto& leader = scene.units[unit.side*3];
    leader.thrust = 101;
    leader.action = data[2];
    leader.direction = 4021;
    leader.rotation[0].angle = 2049;
    unit.center = {data[3], data[4]};
    unit.parameter = data[5];
    unit.direction = data[6];
    unit.rotation[0].angle = data[7];
    unit.aim.index = data[8];
    unit.velocity = {3, -9};
    unit.state = data[9];
    unit.pending = data[10];
    UnitController controller{unit, {scene.units, scene.combat, {atan, sine}}};
    Techniques t;
    t.arcTicks = data[11];
    auto tag = controllerTag({image, length, 0x020957E0}, data[0]);
    if (!controller.update(tag, t, 2048)) return 0;
    const int result[] = {
        unit.center.x, unit.center.y, unit.parameter, unit.direction, unit.rotation[0].angle,
        unit.aim.index, unit.aim.distance, unit.aim.bearing, unit.velocity.x, unit.velocity.y,
        unit.pending, unit.thrust, unit.rotation[0].velocity, unit.rotation[1].velocity, unit.lift,
        unit.vertical, unit.offset.y, int(t.arcTicks)
    };
    std::copy_n(result, 18, data);
    return 1;
}

extern "C" void battleRandom(const uint8_t* image, unsigned length, unsigned* data) {
    Scene scene;
    scene.begin(Mode::normal, 0);
    for (int i = 0; i < 6; ++i) {
        scene.units[i].center = {20000*i, -35000*i};
        scene.combat.teams[i/3].hp[i%3] = 23+i;
    }
    ScriptImage overlay{image, length, 0x020957E0};
    for (int i = 0; i < 512; ++i) {
        uint32_t word = 0;
        if (!overlay.word(0x020C0FBC + scene.randomWord*4, word)) return;
        data[i] = scene.random(word);
    }
}

extern "C" bool launchChild(const uint8_t* image, unsigned length, const int32_t* sine, int* p) {
    Scene scene;
    Programs<Services> host(scene, {image, length, 0x020957E0});
    std::copy_n(sine, 1024, host.sine);
    auto& parent = scene.actors[0];
    parent.present = true;
    parent.side = 1;
    parent.owner = 4;
    parent.action = 5;
    parent.power = 346;
    parent.affinity = 3;
    parent.lastTarget = 2;
    parent.aim = {1, 345, 6789, {11, 12}, 13};
    parent.offset = {123, 234, 345};
    parent.center = {p[0], p[1]};
    parent.altitude = p[2];
    for (int i = 0; i < 3; ++i) parent.rotation[i].angle = p[3+i];
    Launch launch{0x020FA9F8};
    launch.angles = {p[6], p[7], p[8]};
    launch.facing = p[9];
    launch.distance = p[10] * 4096;
    launch.argument = p[11];
    if (host.launchChild(0, launch) != 1) return false;
    const auto& child = scene.actors[1];
    const auto& script = host.actorScript(1);
    const int values[] = {
        child.center.x, child.center.y, child.altitude, child.direction, child.parent, child.owner,
        child.lastTarget, child.aim.index, child.aim.distance, child.aim.bearing, child.aim.center.x,
        child.aim.center.y, child.aim.altitude, child.power, child.affinity, script.ownerAction, int(script.argument)
    };
    std::copy_n(values, 17, p);
    return true;
}

extern "C" bool prepareStage(const uint8_t* main, unsigned size, const uint8_t* image, unsigned length,
                             const uint8_t* records, const int32_t* sine, const int32_t* scales, int* p) {
    const unsigned encounter = p[0], local = p[1];
    const auto stage = Stage::decode({main, size}, {image, length}, encounter, local);
    if (!stage) return false;
    Scene scene;
    scene.begin(Mode(p[2]), p[3]);
    scene.combat.comboSide = p[4];
    scene.combat.local = local;
    scene.arena.shadowScales = scales;
    Programs<Services> host(scene, {image, length, 0x020957E0});
    host.resources = {{main, size}, {image, length}, {}};
    std::copy_n(sine, 1024, host.sine);
    std::array<Lineup, 2> teams;
    for (unsigned side = 0; side < 2; ++side)
        teams[side] = *Lineup::decode({records + 888*side, 888}, 0x02130990 + 888*side);
    if (!host.deployTeams(*stage, encounter, teams)) return false;
    const auto& field = scene.arena;
    for (int v : {int(stage->update), field.origin.x, field.origin.z, field.origin.y, field.width,
                  field.depth, field.radius, field.stiffness}) *p++ = v;
    for (auto& layer : {stage->floor, stage->backdrop}) {
        *p++ = layer.model;
        *p++ = layer.texture;
        *p++ = layer.yaw;
        *p++ = layer.model ? layer.scale : 0;
    }
    for (unsigned i = 0; i < scene.units.size(); ++i) {
        const auto& u = scene.units[i];
        *p++ = u.present ? int(host.script(i).definition) : 0;
        *p++ = u.identifier;
        *p++ = u.center.x;
        *p++ = u.center.y;
        *p++ = u.rotation[0].angle;
        *p++ = u.home.x;
        *p++ = u.home.z;
        *p++ = u.home.y;
    }
    return true;
}

extern "C" bool deployUnit(const uint8_t* image, unsigned length, const int32_t* sine,
                           const int32_t* scales, int* p) {
    Scene scene;
    scene.combat.combo = p[7];
    scene.begin(Mode::normal, p[7] ? 2 : 0);
    scene.arena.shadowScales = scales;
    const unsigned index = p[0], side = index / 3;
    scene.units[side*3].center = {37490, -27360};
    auto& own = scene.records.sides[side];
    auto& other = scene.records.sides[1-side];
    own.speedStage = p[4];
    other.battleFlags = p[5];
    Programs<Services> host(scene, {image, length, 0x020957E0});
    host.resources.overlay = {image, length};
    std::copy_n(sine, 1024, host.sine);
    RosterEntry entry{1, uint16_t(p[1]), uint16_t(p[2]), 1, int16_t(p[3]), 200, 100, 10};
    if (!host.deploy(index, entry, 42, {300, 301}, p[6])) return false;
    const auto& s = host.script(index);
    const auto& u = scene.units[index];
    const auto& t = s.techniques;
    const auto& shadow = scene.actors[0];
    const int values[] = {
        int(s.definition), int(s.primary), int(s.secondary), u.flags, u.pending, u.action, u.fallback,
        u.effects, u.radius, s.phase, s.previousPhase, u.center.x, u.center.y, u.offset.y, u.friction,
        own.formationThrust, other.battleFlags, t.ticks, t.previous, t.phase, t.stage, t.healthPhase,
        shadow.present ? int(host.actorScript(0).definition) : 0
    };
    std::copy_n(values, 23, p);
    return true;
}

extern "C" void encounter(const uint8_t* image, unsigned length, const uint8_t* atan,
                          const int32_t* sine, const int32_t* scales, const uint8_t* main, unsigned size,
                          const uint8_t* pack, unsigned packSize, unsigned frames, int* result) {
    Scene scene;
    scene.begin(Mode::normal, 0);
    scene.intro = Scene::Intro::done;
    scene.combat.flags = 2;
    // The test uses a creature in the leader slot with no human victory pose.
    scene.combat.teams[0].variant = 4;
    scene.arena = {80, 80, 64*4096, 0, {}, scales};
    Programs<Services> host(scene, {image, length, 0x020957E0});
    host.resources = {{main, size}, {image, length}, {pack, packSize}};
    std::memcpy(host.table, main + 0x6F47C, sizeof(host.table));
    std::copy_n(atan, 512, host.atan);
    std::copy_n(sine, 1024, host.sine);
    RosterEntry player{1, 3, 7, 1, 100, 200, 100, 10};
    RosterEntry opponent{2, 1, 0, 1, 25, 100, 25, 10};
    if (!host.deploy(0, player, 0, {296, 290}, 33) ||
        !host.deploy(3, opponent, 32768, {296, 303}, 33)) return;
    scene.units[0].pending = 0x210;
    for (unsigned frame = 0; frame < frames; ++frame) {
        scene.tick(host);
        for (int i : {0, 3}) {
            const auto& u = scene.units[i];
            const auto& s = host.script(i);
            const int values[] = {int(s.cursor), u.action, u.wait, u.state, u.center.x, u.center.y,
                                  u.velocity.x, u.velocity.y, u.rotation[0].angle, s.animation.tracks[0].frame};
            for (int v : values) *result++ = v;
        }
        const auto& actor = scene.actors[0];
        *result++ = scene.combat.teams[1].hp[0];
        *result++ = int(scene.records.sides[1].damageTaken);
        *result++ = actor.present;
        *result++ = actor.present ? actor.radius : 0;
        *result++ = actor.present ? actor.center.y : 0;
        const auto& effect = scene.actors[1];
        *result++ = effect.present;
        *result++ = effect.center.x;
        *result++ = effect.center.y;
        *result++ = effect.altitude;
        *result++ = effect.rotation[0].angle;
        *result++ = effect.rotation[1].angle;
        for (unsigned i : {0, 1}) {
            const auto& a = scene.actors[i];
            *result++ = a.present ? host.actorScript(i).animation.tracks[0].frame : 0;
            *result++ = a.present && host.actorScript(i).animation.tracks[0].finished;
        }
        *result++ = host.releases;
        *result++ = int(scene.combat.phase);
        *result++ = scene.combat.frames;
        *result++ = scene.combat.flags;
        *result++ = scene.combat.result;
        *result++ = scene.combat.cue;
        *result++ = scene.camera.orbit.pitch;
        *result++ = scene.camera.orbit.radius;
        *result++ = scene.camera.eye.x;
        *result++ = scene.camera.eye.y;
        *result++ = scene.camera.eye.z;
        *result++ = scene.units[0].effects;
    }
}
#endif
} // namespace encounter_test
