#pragma once

#include "../game/battle/combat.hpp"
#include "../game/battle/camera.hpp"
#include <cassert>

namespace combat_test {
using namespace spectrobes::battle;
struct Host {
    int limit = 0, fade = -1, sound = 0, animation = 0, asset = 0, sprites = 0;
    int timeLimit() { return limit; }
    void fadeSound(int value) { fade = value; }
    void play(int value) { sound = value; }
    void effect(int id) { animation = id; }
    void loadBanner(int id) { asset = id; }
    void banner(Phase, int x, int y) { assert(x == 128); sprites = y; }
    void highlight(int x, int y) { assert(x == 128); sprites += y; }
    void fadeScreens() {}
};

inline void testCombat() {
    Combat battle;
    Host host;
    battle.tick(host);
    assert(battle.phase == Phase::win && battle.teams[0].hp[0] == 1);
    for (int i = 0; i < 150; ++i) battle.tick(host);
    assert(battle.phase == Phase::fade && host.fade == 20 && host.sound == 1);
    assert(host.animation == 536 && host.asset == 0x629);
    Clock clock;
    for (int i = 0; i < 1800; ++i) clock.tick(false);
    assert(clock.minutes == 1 && clock.seconds == 0 && clock.hundredths == 0);
    for (int i = 0; i < 1800; ++i) clock.tick(true);
    assert(clock.expired());
}

#ifdef REFERENCE_TEST
extern "C" void battleView(int* p, const int16_t* table) {
    CameraRig rig(p[0]);
    Leader leader{{p[1], p[2], p[3]}, 5678, bool(p[4])};
    rig.orbit.pitch = p[5];
    rig.orbit.yaw = p[6];
    rig.orbit.roll = p[7];
    rig.orbit.radius = p[8];
    if (p[9]) rig.approachResults(p[0], leader);
    rig.update(leader, {nullptr, table});
    for (int v : {int(rig.orbit.pitch), int(rig.orbit.yaw), int(rig.orbit.roll), rig.orbit.radius, leader.facing}) *p++ = v;
    for (auto point : {rig.eye, rig.focus, rig.up}) {
        *p++ = point.x;
        *p++ = point.y;
        *p++ = point.z;
    }
}

extern "C" void combatTest(int* p) {
    Combat battle;
    Host host;
    battle.phase = Phase(p[0]);
    battle.frames = p[1];
    battle.flags = p[2];
    battle.result = p[3];
    battle.cue = p[4];
    battle.mode = Mode(p[5]);
    battle.linked = p[6];
    battle.local = p[7];
    battle.combo = p[8];
    host.limit = p[9];
    for (int i = 0; i < 2; ++i) {
        auto& team = battle.teams[i];
        for (int j = 0; j < 3; ++j) team.hp[j] = p[10 + 3*i + j];
        team.status = p[16+i];
        team.variant = p[18+i];
    }
    auto clock = [](const int* input) {
        return Clock{uint8_t(input[0]), uint8_t(input[1]), uint8_t(input[2]), uint8_t(input[3])};
    };
    battle.timer = clock(p+20);
    battle.elapsed = clock(p+24);
    battle.tick(host);
    *p++ = int(battle.phase);
    *p++ = battle.frames;
    *p++ = battle.flags;
    *p++ = battle.result;
    *p++ = battle.cue;
    *p++ = battle.won;
    *p++ = battle.winner;
    for (auto& team : battle.teams) *p++ = team.hp[0];
    for (auto& t : {battle.timer, battle.elapsed}) {
        *p++ = t.frame;
        *p++ = t.hundredths;
        *p++ = t.seconds;
        *p++ = t.minutes;
    }
    for (auto& team : battle.teams) *p++ = team.effects;
    for (int v : {host.fade, host.sound, host.animation, host.asset, host.sprites}) *p++ = v;
}
#endif
} // namespace combat_test
