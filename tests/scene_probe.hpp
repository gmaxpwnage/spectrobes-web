#pragma once

#include "../game/battle/scene.hpp"
#include "../game/map/scene.hpp"
#include "action_probe.hpp"
#include "combat_probe.hpp"
#include "map_probe.hpp"
#include "message_probe.hpp"
#include "unit_probe.hpp"
#include "contact_probe.hpp"
#include "player_probe.hpp"
#include "symbol_probe.hpp"
#include <cassert>

namespace scene_test {
using namespace spectrobes;

struct MapHost {
    int event = 0, volume = 0;
    void setVolume(int, int v) { volume = v; }
    int entryEvent() { return event; }
};

struct BattleHost {
    int bits = 0;
    uint32_t trace = 0;
    void mark(unsigned event) { trace = trace * 37 + event; }
    void endLink() { mark(1); }
    void storeState() { mark(2); }
    void finish() { mark(3); }
    void change(battle::Target target) { mark(4 + int(target)); }
    void cleanup() { mark(9); }
    void prepare() { mark(10); }
    bool disconnected() { return bits & 2; }
    bool ready() { return bits & 4; }
    void fadeSound(int duration) { assert(duration == 20); mark(11); }
    void readPlayer(unsigned i, battle::Input&) { mark(12 + i); }
    void input(battle::Input&) { mark(16); }
    void upload() { mark(17); }
    void update() { mark(18); }
    void run(battle::Pass pass) { mark(20 + int(pass)); }
    unsigned scanline() { return 177; }
    void refreshDisplay() { mark(60); }
    void swapBuffers(int mode) { assert(mode == 3); }
    void sample(battle::Input& local) {
        local.keys = battle::Controls::pressed(0x00fa, 0x1000);
        mark(61);
    }
};

struct View {
    int16_t table[8192]{};
    int submissions = 0;
    View() { table[1] = 4096; }
    AngleTables angles() const { return {nullptr, table}; }
    template<class T> void submit(const T&) { ++submissions; }
};

struct FieldHost : map_test::Host, MapHost, View {
    player_test::Host input;
    symbol_test::Host symbolHost;
    auto& symbols() { return symbolHost; }
    message_test::Host messages;
    auto& player() { return input; }
    auto& dialogue() { return messages; }
    void drawObject(map::Scene::Actor) {}
    void companions() {}
    void moveWeather() {}
    void bury(Bytes, spectrobes::map::Save&) {}
    void releaseObject(map::Scene::Actor) {}
    Vector3 up() { return {0, 4096, 0}; }
    int farZ() { return 256 * 4096; }
    void finishFrame() {}
    void updateOverlay() {}
};

struct Arena : BattleHost, combat_test::Host, View, contact_test::Host {
    unsigned step = 0, cleanups = 0, banners = 0;
    battle::Target destination = battle::Target::none;
    action_test::Host pads[2];
    int32_t sine[1024]{};
    uint8_t atan[512]{};
    unit_test::Script scripts[6];
    battle::MovementTables movementTables() { return {atan, sine}; }
    auto& script(unsigned i) { return scripts[i]; }
    void control(unsigned, battle::Unit&) {}
    void control(unsigned, battle::Actor&) {}
    unsigned releases = 0;
    void releaseActor(battle::Actor&) { ++releases; }
    unit_test::Script actorProgram;
    auto& actorScript(unsigned) { return actorProgram; }
    Party saved;
    Party& party() { return saved; }
    int argument() { return 0; }
    void initialize(battle::Scene& s) {
        s.arena.radius = 64 * 4096;
        for (auto& u : s.units) {
            u.present = true;
            u.center = {256*4096, 256*4096};
        }
        s.units[0].push = {123, -456};
        s.combat.linked = s.combat.mode == battle::Mode::linked;
        for (auto& team : s.combat.teams) team.hp.fill(20);
    }
    void nextStep() { ++step; }
    void exchange() {}
    int syncStatus() { return 1; }
    int waitStatus() { return 2; }
    void introSprite(int, int, int) { ++banners; }
    void startMusic() {}
    void fadeSound(int duration) { fade = duration; }
    void change(battle::Target t) { destination = t; }
    void cleanup() { ++cleanups; }
    int held(unsigned side) { return side ? 0 : battle::Actions::shoulders; }
    int released(unsigned side) { return held(side); }
    auto& commands(unsigned side) { return pads[side]; }
};

inline void testHandoff() {
    map::Scene field;
    map::Save save;
    FieldHost host;
    host.event = 0xfffe;
    field.objects.insert(map::Scene::Actor::player);
    field.transition.music = -4;
    field.rig.distance = 40;
    for (int i = 0; i < 17; ++i) assert(field.tick(save, host) == map::Target::none);
    field.field.request = map::Exit::battle;
    field.rig.approachTicks = 96;
    auto next = map::Target::none;
    for (int i = 0; i < 128 && next == map::Target::none; ++i) next = field.tick(save, host);
    assert(next == map::Target::battle && host.submissions > 96);

    battle::Scene scene;
    Arena arena;
    auto step = [&] { scene.dispatch(battle::Mode::normal, arena.step, arena); };
    step();
    assert(arena.step == 1 && scene.combat.won == 0xffff);
    scene.bottom = 1;
    step();
    step();
    assert(arena.banners == 1);
    assert(scene.camera.focus.x == 123 && scene.camera.focus.z == -456);
    scene.signals[1] = 1;
    auto& pad = scene.actions[0];
    pad.mode = 1;
    pad.charge = pad.reserve = pad.full;
    for (auto& partner : pad.partners) partner = {1, 1, true};
    step();
    assert(scene.combat.combo == 0x200 && pad.charge == 0 && arena.submissions == 3);
    step();
    assert(scene.combat.phase == battle::Phase::combo);
    for (int i = 0; i < 20; ++i) step();
    assert(arena.fade == 20 && scene.combat.phase == battle::Phase::fade);
    for (int i = 0; i < 32; ++i) step();
    assert(arena.step == 2);
    step();
    assert(arena.destination == battle::Target::ultimate && arena.cleanups == 2);
    assert(!scene.allocated);
}

inline void testFieldMessage() {
    map::Save save;
    map::Scene scene;
    FieldHost host;
    uint8_t patterns[192]{};
    host.messages.times = patterns;
    host.event = 510;
    save.location.scene = 2;
    scene.tasks.top = scene.tasks.bottom = 0;
    scene.objects.insert(map::Scene::Actor::player);
    scene.tick(save, host);
    assert(scene.field.scripted && scene.tasks.pendingEvent == 510);
    scene.tick(save, host);
    assert(save.location.scene == 5 && scene.message.event == 510);
    for (int i = 0; i < 120 && scene.field.scripted; ++i) scene.tick(save, host);
    assert(!scene.field.scripted && save.location.scene == 2);
    assert(scene.message.returned == false && scene.tasks.pendingEvent == 0xffff);
}

inline void testBattleRoutes() {
    using namespace battle;
    Scene solo;
    scene_test::Arena host;
    auto step = [&] { solo.dispatch(Mode::normal, host.step, host); };
    step();
    solo.intro = Scene::Intro::done;
    solo.combat.teams[0].hp = {20, 42, 19};
    solo.combat.flags = 2;
    auto& leader = solo.units[0];
    leader.radius = 4096;
    leader.flags = 16;
    leader.identifier = 81;
    leader.reaction = Unit::Reaction::recordDefeat;
    assert(solo.freeActor() == 0);
    auto& attack = solo.actors[0];
    attack.present = true;
    attack.side = 1;
    attack.flags = 2;
    attack.center = leader.center;
    attack.radius = 4096;
    attack.power = 100;
    attack.lifetime = 1;
    attack.filter = Actor::Filter::enemy;
    attack.effect = Actor::Effect::damage;
    attack.response = Actor::Response::consume;
    assert(solo.freeActor() == 1);

    // Contacts precede script selection and release. The combat outcome
    // is decided at the beginning of the following frame.
    step();
    assert(solo.combat.teams[0].hp[0] == 0 && solo.combat.phase == Phase::active);
    assert(leader.action == 2 && leader.wait == 3);
    assert(solo.records.sides[0].defeatedUnit == 81);
    assert(host.releases == 1 && solo.freeActor() == 0);
    step();
    assert(solo.combat.phase == Phase::loss);
    for (int i = 0; i < 30; ++i) step();
    assert(solo.resultsView && solo.camera.orbit.radius < 60*4096);
    for (int i = 0; i < 120+32; ++i) step();
    step();
    assert(host.destination == Target::map && host.cleanups == 1);
    assert(host.saved.hp == 0 && host.saved.members[1] == 42 && host.saved.members[2] == 19);

    Scene link;
    scene_test::Arena remote;
    link.dispatch(Mode::linked, 0, remote);
    link.dispatch(Mode::linked, remote.step, remote);
    assert(remote.step == 2 && link.combat.linked);
    link.dispatch(Mode::linked, 3, remote);
    assert(!link.allocated && remote.destination == Target::interrupted && remote.cleanups == 1);
}

inline void testScenes() {
    testHandoff();
    testFieldMessage();
    testBattleRoutes();
    map::Tasks tasks;
    map::Field field;
    map::Save save;
    map::Transition transition;
    MapHost events;
    bool layers = true;
    events.event = 0xfffe;
    auto step = [&] { tasks.tick(field, save, transition, layers, events); };
    for (int i = 0; i < 17; ++i) step();
    assert(tasks.ready && transition.musicDelay == 90);
    field.request = map::Exit::battle;
    step();
    assert(transition.delay == 96);
    for (int i = 0; i < 17; ++i) step();
    assert(tasks.phase == map::Tasks::Phase::done);
    assert(battle::route(battle::Mode::linked, 2) == battle::Handler::update);
    assert(battle::route(battle::Mode::normal, shutdownStep) == battle::Handler::idle);
    battle::Scene scene;
    BattleHost host;
    scene.combat.linked = true;
    host.bits = 2;
    scene.frame(host, [&] { host.update(); }, [&](battle::Pass p) { host.run(p); });
    assert(scene.interrupted && !scene.scanline);
    host.bits = 4;
    for (int i = 0; i < 32; ++i) scene.frame(host, [&] { host.update(); }, [&](battle::Pass p) { host.run(p); });
    assert(scene.scanline == 177 && scene.top == 31);
}

#ifdef REFERENCE_TEST
extern "C" void mapTask(int* p) {
    map::Tasks t;
    map::Save save;
    map::Field field;
    map::Transition transition;
    MapHost host;
    t.phase = map::Tasks::Phase(p[0]);
    t.top = p[1];
    t.bottom = p[2];
    t.entryDelay = t.exitDelay = p[3];
    host.event = p[4];
    save.location.previous = p[5];
    save.location.scene = 9;
    field.request = map::Exit(p[6]);
    field.scripted = p[7];
    t.pendingEvent = p[8];
    field.bossEvent = p[9];
    bool show = true;
    transition.music = -4;
    const auto started = t.tick(field, save, transition, show, host);
    const int result[] = {int(t.phase), t.top, t.bottom, t.entryDelay, t.exitDelay,
        t.pendingEvent, field.scripted, t.ready, t.fieldActive, show, t.savedMusic,
        transition.pendingMusic, transition.musicDelay, int(transition.delay),
        save.location.scene, save.location.previous, save.encounter.origin,
        started == 0xffff ? -1 : int(started), host.volume};
    for (auto v : result) *p++ = v;
}

extern "C" void battleRecords(int* p) {
    battle::Scene scene;
    Party party;
    party.hp = 900;
    party.members.fill(800);
    party.selectedItem = p[4];
    const unsigned index = party.selectedItem - 47;
    party.inventory[index] = p[5];
    auto& combat = scene.combat;
    combat.mode = battle::Mode(p[0]);
    combat.local = p[1];
    scene.records.sides[combat.local].battleFlags = p[2];
    for (unsigned i = 0; i < 3; ++i)
        scene.turns[combat.local].slots[i].present = p[3] & (1 << i);
    for (int side = 0; side < 2; ++side) {
        scene.records.sides[side].damageTaken = 123 + side;
        for (int i = 0; i < 3; ++i) combat.teams[side].hp[i] = p[6 + side*3 + i];
    }
    scene.records.store(party, combat, scene.turns[combat.local]);
    scene.records.finish(combat);
    for (int v : {int(party.hp), int(party.members[1]), int(party.members[2]),
                  int(party.selectedItem), int(party.inventory[index])}) *p++ = v;
    for (auto& side : scene.records.sides) {
        for (int v : side.hp) *p++ = v;
        *p++ = side.damageDealt;
    }
}

extern "C" void battleOpening(int* p) {
    battle::Scene scene;
    Arena host;
    scene.combat.combo = 0x204;
    scene.combat.timer.minutes = 5;
    scene.combat.elapsed.seconds = 9;
    scene.actions[0].charge = 17;
    scene.actions[0].reserve = 22;
    scene.begin(battle::Mode(p[0]), p[1]);
    scene.top = p[2];
    scene.bottom = p[3];
    scene.combat.linked = p[4];
    scene.intro = battle::Scene::Intro(p[5]);
    scene.signals = {uint16_t(p[6]), uint16_t(p[7])};
    scene.update(host);
    const int out[] = {scene.previousCombo, scene.combat.combo, scene.combat.won, scene.combat.winner,
        scene.combat.timer.minutes, scene.combat.elapsed.seconds, scene.actions[0].charge,
        scene.actions[0].reserve, scene.top, scene.bottom, int(scene.intro), int(host.banners),
        int(scene.combat.flags), host.asset};
    for (int v : out) *p++ = v;
}

extern "C" unsigned battleClose(int mode, int count, int status, int result) {
    battle::Exit exit{battle::Mode(mode), true, uint16_t(count), uint16_t(status), unsigned(result)};
    BattleHost host;
    exit.close(host, [&] { host.storeState(); }, [&] { host.finish(); });
    return host.trace;
}

extern "C" unsigned battleFrame(int bits, int count, int* out) {
    BattleHost host{bits};
    battle::Scene scene;
    scene.combat.linked = bits & 1;
    scene.combat.flags = (bits >> 3) & 3;
    scene.secondField = bits & 32;
    scene.top = scene.bottom = bits & 64 ? 31 : 10;
    scene.controls.players.resize(count);
    scene.frame(host, [&] { host.update(); }, [&](battle::Pass p) { host.run(p); });
    out[0] = scene.scanline;
    out[1] = scene.controls.local.keys;
    out[2] = scene.combat.flags;
    out[3] = scene.top;
    return host.trace;
}
#endif
} // namespace scene_test
