// The updates of single species in a battle (overlay 4).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/battle/species.hpp"

namespace species_test {
using namespace spectrobes::battle;

struct Host {
    std::vector<Unit>& units;
    Combat& combat;
    std::array<Techniques, 6> works{};
    std::vector<Actor> effects = std::vector<Actor>(4);
    unsigned side = 0, launched = 0;
    int carried = -1;
    bool fights = true, idled = false;
    uint32_t place = 0, frames = 0;
    uint16_t flags = 0, values[3]{};
    std::vector<uint32_t> numbers{};
    size_t drawn = 0;
    std::vector<int> events{};

    int16_t& hp(unsigned slot) { return combat.teams[side].hp[slot]; }
    Unit& member(unsigned slot) { return units[3 * side + slot]; }
    Techniques& work(unsigned slot) { return works[3 * side + slot]; }
    bool fighting() const { return fights; }
    uint32_t random() { return drawn < numbers.size() ? numbers[drawn++] : 0; }
    uint32_t clock() const { return frames; }
    uint16_t opponentFlags() const { return flags; }
    Actor* attachment() { return carried < 0 ? nullptr : &effects[carried]; }
    void detach() { carried = -1; }
    Actor* launch(const Launch& l, bool attach) {
        events.insert(events.end(), {int(l.definition), l.angles.x, l.angles.y, l.angles.z, l.distance, l.facing});
        if (attach) carried = launched;
        return &effects[launched++];
    }
    void script(uint32_t address) { place = address; }
    void idle() { idled = true; }
    uint16_t duration() const { return values[0]; }
    uint16_t firstEffect() const { return values[1]; }
    uint16_t secondEffect() const { return values[2]; }
};

inline void testSpecies() {
    std::vector<int32_t> sine(1024);
    std::vector<uint8_t> atan(512);
    std::vector<Unit> units(6);
    Combat combat;
    Turns turns;
    for (unsigned i = 0; i < 6; ++i) units[i].index = i, units[i].slot = i % 3, units[i].side = i / 3, units[i].present = true;
    Host host{units, combat};
    Unit& boss = units[0];
    SpeciesControl<Host> control{boss, host.works[0], {units, combat, {atan.data(), sine.data()}}, {}, turns, host};
    combat.teams[0].hp = {10, 20, 30};
    boss.maxHp = 40, boss.candidate.distance = 0x40000;
    host.works[0].healthPhase = 2;
    assert(control.run(0x020BDA4C) && boss.pending == 0x213);
    boss.pending = 0, boss.maxHp = 20;
    assert(control.run(0x020BDA4C) && boss.pending == 0x212);
    assert(control.run(0x020BE5D8) && !combat.teams[0].hp[2] && units[2].pending == 0xF02 && combat.teams[0].hp[0] == 10);
    host.carried = 1;
    host.works[0].stage = 1;
    assert(control.run(0x020B6F78) && host.carried < 0 && host.effects[1].retire && host.works[0].ticks == 1 && host.works[0].stage == 60);
    for (int i = 1; i < 9; ++i) assert(!host.place && control.run(0x020BEAA4));
    assert(host.place == 0x020E65B8);
    assert(control.run(0x020BD8B0) && host.launched == 3 && host.idled && host.effects[2].direction == 0x1000000);
    assert(!control.run(0x020BDB20));
}
} // namespace species_test

#ifdef REFERENCE_TEST
namespace species_test {
// The original's six fighters of 1132 bytes and four effects of 788, read before the update and written after it
struct Memory {
    bool store;
    uint32_t units;
    template<class T, class V> void at(uint8_t* bytes, unsigned offset, V& value) {
        T raw;
        if (store) raw = T(value), std::memcpy(bytes + offset, &raw, sizeof raw);
        else std::memcpy(&raw, bytes + offset, sizeof raw), value = V(raw);
    }
    void aim(uint8_t* b, unsigned o, Aim& a) {
        uint32_t pointer = a.index < 0 ? 0 : units + 1132 * a.index;
        at<uint32_t>(b, o, pointer);
        if (!store) a.index = pointer ? int(pointer - units) / 1132 : -1;
        at<int>(b, o + 4, a.distance), at<int>(b, o + 8, a.bearing), at<int>(b, o + 12, a.center.x), at<int>(b, o + 16, a.center.y);
        at<int>(b, o + 20, a.altitude);
    }
    void unit(uint8_t* b, Unit& u, Techniques& w, int16_t& hp, uint16_t (&values)[3]) {
        if (!store) u.present = b[8] | b[9] | b[10] | b[11];
        aim(b, 0x24, u.candidate), aim(b, 0x3C, u.aim);
        at<uint16_t>(b, 0x54, u.wait), at<uint16_t>(b, 0x5E, u.maxHp), at<int16_t>(b, 0x64, hp), at<uint8_t>(b, 0x67, u.slot);
        at<uint16_t>(b, 0x68, u.side), at<uint16_t>(b, 0x70, u.parameter), at<uint16_t>(b, 0x76, u.pending);
        at<uint16_t>(b, 0x78, u.action);
        int* const words[] = {&u.direction, &u.thrust, &u.friction, &u.velocity.x, &u.velocity.y, &u.limit, &u.speed};
        for (unsigned i = 0; i < 7; ++i) at<int>(b, 0x84 + 4 * i, *words[i]);
        int* const places[] = {&u.offset.x, &u.offset.z, &u.offset.y, &u.center.x, &u.center.y, &u.altitude, &u.home.x, &u.home.z, &u.home.y};
        for (unsigned i = 0; i < 9; ++i) at<int>(b, 0xC4 + 4 * i, *places[i]);
        for (unsigned i = 0; i < 3; ++i) {
            auto& r = u.rotation[i];
            at<int>(b, 0xE8 + 16 * i, r.acceleration), at<int>(b, 0xF0 + 16 * i, r.velocity), at<int>(b, 0x118 + 4 * i, r.angle);
        }
        for (unsigned i = 0; i < 3; ++i) at<uint16_t>(b, 0x33C + 2 * i, values[i]);
        at<int>(b, 0x454, w.savedFacing), at<int>(b, 0x458, w.returnFacing), at<uint16_t>(b, 0x45C, w.ticks);
        at<uint16_t>(b, 0x45E, w.previous), at<uint16_t>(b, 0x460, w.phase), at<uint16_t>(b, 0x462, w.stage);
        at<uint8_t>(b, 0x464, w.repetitions), at<uint8_t>(b, 0x468, w.returnEffectShown), at<uint8_t>(b, 0x469, w.rounds);
        at<uint8_t>(b, 0x46A, w.steps), at<uint8_t>(b, 0x46B, w.healthPhase);
    }
    void effect(uint8_t* b, Actor& a) {
        at<int>(b, 0x48, a.direction), at<int>(b, 0x54, a.velocity.x), at<int>(b, 0x58, a.velocity.y);
        at<int>(b, 0x84, a.center.x), at<int>(b, 0x88, a.center.y), at<int>(b, 0x8C, a.altitude);
        if (store) b[0x2E] = a.retire ? 2 : 0;
        else a.retire = b[0x2E] & 2;
    }
};
} // namespace species_test

// p: fights, frames, opponents' flags, width, depth, the turns' slot, whether it may act and the wait. Returns the events' count.
extern "C" int speciesUpdate(uint32_t tag, unsigned index, uint8_t* units, uint8_t* effects, uint32_t unitBase, uint32_t effectBase,
                             int* p, const uint32_t* numbers, const uint8_t* atan, const int32_t* sine, int* events) {
    using namespace species_test;
    std::vector<Unit> all(6);
    Combat combat;
    Host host{all, combat};
    uint16_t values[6][3];
    Memory memory{false, unitBase};
    for (unsigned i = 0; i < 6; ++i) memory.unit(units + 1132 * i, all[i], host.works[i], combat.teams[i / 3].hp[i % 3], values[i]);
    for (unsigned i = 0; i < 4; ++i) memory.effect(effects + 788 * i, host.effects[i]);
    uint8_t* own = units + 1132 * index;
    uint32_t carried;
    std::memcpy(&carried, own + 0x330, 4);
    host.side = index / 3, host.carried = carried ? int(carried - effectBase) / 788 : -1, host.launched = 0;
    host.fights = p[0], host.frames = p[1], host.flags = p[2];
    std::copy_n(values[index], 3, host.values);
    host.numbers.assign(numbers, numbers + 4);
    Arena arena;
    arena.width = p[3], arena.depth = p[4];
    Turns turns;
    turns.current = p[5], turns.granted = p[6], turns.remaining = p[7];
    SpeciesControl<Host> control{all[index], host.works[index], {all, combat, {atan, sine}}, arena, turns, host};
    if (!control.run(tag)) return -1;
    memory.store = true;
    for (unsigned i = 0; i < 6; ++i) memory.unit(units + 1132 * i, all[i], host.works[i], combat.teams[i / 3].hp[i % 3], values[i]);
    for (unsigned i = 0; i < 4; ++i) memory.effect(effects + 788 * i, host.effects[i]);
    carried = host.carried < 0 ? 0 : effectBase + 788 * host.carried;
    std::memcpy(own + 0x330, &carried, 4);
    if (host.place) std::memcpy(own + 0x18, &host.place, 4);
    if (host.idled) *reinterpret_cast<uint32_t*>(own + 0x10) = 0x0209BC00;
    p[5] = turns.current, p[6] = turns.granted, p[7] = turns.remaining;
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
#endif
