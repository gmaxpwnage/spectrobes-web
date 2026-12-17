#pragma once

#include "../game/battle/actions.hpp"
#include "../game/battle/turns.hpp"
#include "../game/battle/collision.hpp"

namespace action_test {
using namespace spectrobes::battle;

struct Host {
    unsigned checks = 0, mask = 0, sounds = 0, effects = 0;
    int stop = 0;
    void select(int, int) {}
    void advance(int) {}
    unsigned check(int i) { return (checks >> (4*i)) & 15; }
    bool execute(int i, unsigned key) { mask |= key; return i == stop; }
    void notice(int, int) {}
    void sound(int id) { sounds = sounds * 100 + id; }
    void partnerEffect(int i) { effects |= 1 << i; }
    void effect(int id) { effects |= id << 2; }
};

#ifdef REFERENCE_TEST
extern "C" void battleCollisions(int* data, int count, const uint8_t* atan, const int32_t* sine) {
    std::vector<Body> bodies;
    for (int i = 0; i < count; ++i) {
        const auto* p = data + 8*i;
        bodies.push_back({bool(p[0]), bool(p[1]), uint16_t(p[2]), p[3], {p[4], p[5]}, {p[6], p[7]}});
    }
    separate(bodies, {atan, sine});
    for (auto& body : bodies) {
        *data++ = body.push.x;
        *data++ = body.push.y;
    }
}

extern "C" void teamTurns(int* data) {
    Team team;
    Turns turn;
    Host host;
    turn.phase = Turns::Phase(data[0]);
    turn.current = data[1];
    turn.granted = data[2];
    turn.remaining = data[3];
    uint16_t age = data[4];
    for (int i = 0; i < 3; ++i) {
        turn.slots[i] = {bool(data[5] & (1 << i)), uint16_t(17 + i), 8, 31, 32};
        team.hp[i] = (data[6] >> i) & 1;
    }
    turn.tick(team);
    const int slot = data[7];
    switch (data[8]) {
        case 1: turn.act(slot, age, host); break;
        case 2: turn.skip(slot, false); break;
        case 3: turn.skip(slot, true); break;
    }
    for (int v : {int(turn.phase), int(turn.current), int(turn.granted),
                  int(turn.remaining), int(age), int(host.effects >> 2)}) *data++ = v;
}

extern "C" void actionTest(int* data, unsigned* out) {
    Combat battle;
    battle.local = data[0];
    battle.mode = Mode(data[1]);
    battle.flags = 3;
    Host host;
    Actions actions[2];
    for (int side = 0; side < 2; ++side) {
        int* p = data + 3 + side * 20;
        auto& action = actions[side];
        action.charge = p[0];
        action.reserve = p[1];
        action.mode = p[2];
        action.bothPressed = p[3];
        action.heldSelect = p[4];
        action.age = p[5];
        action.lock = p[6];
        if (p[7] < 3) action.firstDelay[p[7]] = 1;
        if (p[7] >= 3 && p[7] < 6) action.secondDelay[p[7]-3] = 1;
        for (int j = 0; j < 2; ++j) {
            action.partners[j] = {uint16_t(p[8+j]), uint16_t(p[10+j]), bool(p[12+j])};
            battle.teams[side].hp[j+1] = p[14+j];
        }
        action.replenish(unsigned(side) == battle.local, host);
    }
    for (int side = 0; side < 2; ++side) {
        int* p = data + 3 + side * 20;
        auto& action = actions[side];
        host.checks = p[16];
        host.stop = p[17];
        host.mask = 0;
        action.tick(battle, side, p[18], p[19], data[2], host);
        for (int value : {action.charge, action.reserve, int(action.mode), int(action.bothPressed),
                          int(action.heldSelect), int(action.age), int(battle.teams[side].status),
                          int(action.available), int(host.mask)}) *out++ = value;
    }
    *out++ = battle.flags;
    *out++ = battle.comboSide;
    *out++ = battle.combo;
    *out++ = host.sounds;
    *out++ = host.effects;
}
#endif
} // namespace action_test
