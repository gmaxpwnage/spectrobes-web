#pragma once

#include "../game/map/encounter.hpp"
#include "../game/map/archive.hpp"
#include "../game/map/actors.hpp"
#include "../game/map/scene.hpp"
#include <cassert>

namespace symbol_test {
using namespace spectrobes::map;
using spectrobes::Vector3;

struct Host {
    spectrobes::Bytes table;
    unsigned tick = 0, pitch = 0, state = 1;
    int depth = 0, music = 0;
    Vector3 stored{};
    unsigned random(unsigned limit) {
        state = state*1664525+1013904223;
        return (state >> 8) % limit;
    }
    unsigned frame() { return tick; }
    void spokeTo(Vector3) {}
    unsigned pitchDegrees() { return pitch; }
    int sine(unsigned angle) { return int16_t(table.half(angle*4)); }
    int cosine(unsigned angle) { return int16_t(table.half(angle*4+2)); }
    std::optional<int> floor(Vector3) { return depth >= 0 ? std::optional<int>(depth) : std::nullopt; }
    void offsets(Vector3, int& y, int& z) { y = 100; z = -200; }
    void remember(unsigned, Vector3 v) { stored = v; }
    void battleMusic(int n) { music = n; }
};

inline void testSymbol() {
    EncounterSymbol symbol;
    EncounterSymbol::Rules rules;
    Save save;
    Field field;
    Host host;
    assert(!symbol.choose(rules, save, host));
    struct Stalled { unsigned random(unsigned) { return 0; } } stalled;
    rules.choices[1] = 1;
    assert(!symbol.choose(rules,save,stalled));
    rules.choices.fill(100);
    rules.groups[0] = {7,8,9};
    rules.behavior = 1;
    save.location.flags = 0x2310;
    assert(symbol.tick(rules, save, field, host));
    assert(field.request == Exit::battle && save.encounter.group == 3);
    assert(save.encounter.slots == rules.groups[0] && host.music == 41);
    assert(prepareBattle(save, field) == Target::battle && save.location.scene == 4);
}

#ifdef REFERENCE_TEST
extern "C" bool runRoom(const uint8_t* file, unsigned size, unsigned entry,
                        const uint8_t* angles, const uint8_t* trig, int* out) {
    struct Services {
        Host symbolsHost;
        Host& symbols() { return symbolsHost; }
        Services& player() { return *this; }
        bool flag(unsigned id) { return id%3 == 1; }
        void bury(spectrobes::Bytes, spectrobes::map::Save&) {}
    } services;
    auto& host = services.symbols();
    host.table = {trig,16384};
    Scene scene;
    Save save;
    if (!scene.loadRoom({file,size},entry,{angles,258},save,services) || !scene.placeSymbols(save,host)) return false;
    out[0] = int(scene.player.actors->size());
    out[1] = int(scene.player.triggers.entries.size());
    out[2] = int(scene.encounters.spawns.size());
    out[3] = int(scene.symbols.size());
    for (host.tick = 0; host.tick < 60; ++host.tick)
        if (!scene.updateSymbols(save,host)) return false;
    return true;
}

extern "C" bool symbolHeights(const uint8_t* file, unsigned size, unsigned variant,
                              const uint8_t* angles, int* positions, unsigned count) {
    auto mesh = Ground::load({file,size},variant,{angles,258});
    if (!mesh) return false;
    for (unsigned i = 0; i < count; ++i, positions += 3) {
        EncounterSymbol s;
        s.initialize(i%16,{positions[0],positions[1],positions[2]},*mesh,Field{});
        positions[0] = s.position.y;
        positions[1] = s.distance;
        positions[2] = s.opacity;
    }
    return true;
}

extern "C" int placeSymbols(int* p) {
    Host host;
    RoomEncounters room;
    Save save;
    Field field;
    host.state = unsigned(p[0]);
    field.position = {p[1],p[2],p[3]};
    room.limit = p[4];
    save.transition = p[5];
    for (int i = 0; i < p[6]; ++i) {
        auto& s = room.spawns.emplace_back();
        s.x = p[7+i*3];
        s.z = p[8+i*3];
        s.rules.behavior = p[9+i*3];
    }
    for (int i = 0; i < 16; ++i)
        save.symbols[i] = {{1234+i,-321*i,4567-i},i};
    auto placed = room.place(save,field,host);
    if (!placed) return -1;
    auto out = p;
    *out++ = int(host.state);
    *out++ = save.transition;
    for (const auto& s : save.symbols) {
        *out++ = s.position.x;
        *out++ = s.position.y;
        *out++ = s.position.z;
        *out++ = s.index;
    }
    for (const auto& s : *placed) {
        *out++ = int(s.special);
        *out++ = s.slot;
        *out++ = s.position.x;
        *out++ = s.position.y;
        *out++ = s.position.z;
    }
    return int(out-p);
}

extern "C" int roomActors(const uint8_t* data, unsigned size, int* out) {
    auto room = RoomActors::load({data,size});
    if (!room) return -1;
    auto start = out;
    *out++ = int(room->resources.size());
    for (auto id : room->resources) *out++ = id;
    *out++ = int(room->definitions.size());
    for (unsigned i = 0; i < room->definitions.size(); ++i) {
        auto spawn = room->spawn(i);
        if (!spawn) return -1;
        const auto& d = room->definitions[i];
        const auto& a = spawn->actor;
        int values[] = {int(spawn->kind),spawn->model,a.position.x,a.position.y,a.position.z,
            a.id,a.target,int(d.heading),int(d.behavior),int(d.resource),int(d.arguments.size())};
        out = std::copy_n(values,11,out);
        for (auto arg : d.arguments) *out++ = int(arg);
    }
    return int(out-start);
}

extern "C" bool roomEncounters(const uint8_t* file, unsigned size, unsigned entry, int* out) {
    auto room = RoomEncounters::load({file, size}, entry);
    if (!room) return false;
    *out++ = room->groundVariant;
    *out++ = room->limit;
    *out++ = int(room->spawns.size());
    for (const auto& spawn : room->spawns) {
        auto& r = spawn.rules;
        *out++ = spawn.x;
        *out++ = spawn.z;
        *out++ = r.behavior;
        *out++ = r.pace;
        *out++ = r.roaming;
        *out++ = r.pursuit;
        for (auto id : r.choices) *out++ = id;
        for (auto group : r.groups)
            for (auto id : group) *out++ = id;
    }
    return true;
}

extern "C" int roomTriggers(const uint8_t* data, unsigned size, int* out) {
    struct Flags {
        bool flag(uint16_t id) { return id % 3 == 1; }
    } flags;
    auto triggers = Triggers::load({data,size}, flags);
    if (!triggers) return -1;
    for (const auto& t : triggers->entries) {
        int values[] = {t.start.x,t.start.y,t.start.z,t.end.x,t.end.y,t.end.z,
            t.impulse.x,t.impulse.y,t.impulse.z,t.event,int(t.flags),
            t.enableFlag,t.disableFlag,t.enabled};
        out = std::copy_n(values,14,out);
    }
    return int(triggers->entries.size());
}

extern "C" unsigned fieldRoom(unsigned flags, unsigned display, const uint8_t* progress) {
    Save save;
    save.display = display;
    auto room = selectRoom(flags, save, [&](unsigned id) { return progress[id] != 0; });
    return room.entry*256 + room.cue;
}

extern "C" bool fieldArchive(unsigned flags, unsigned display, unsigned* state, char* path) {
    Save save;
    save.display = display;
    save.location.flags = state[0];
    save.status = state[1];
    auto file = archiveName(flags, save);
    if (!file) return false;
    state[0] = save.location.flags;
    state[1] = save.status;
    std::copy_n(file->c_str(), file->size()+1, path);
    return true;
}

extern "C" bool fieldSymbol(int* p, const uint8_t* table) {
    EncounterSymbol s;
    EncounterSymbol::Rules rules;
    Save save;
    Field field;
    Host host;
    host.table = {table,16384};
    s.index = p[0];
    s.position = {p[1],p[2],p[3]};
    s.safe = {1000,2000,3000};
    field.position = {p[4],p[5],p[6]};
    s.height = p[7];
    s.opacity = p[8];
    s.visible = p[9];
    s.pursuing = p[10];
    s.speed = p[11];
    s.cooldown = p[12];
    rules.behavior = p[13];
    rules.pace = p[14];
    rules.roaming = p[15];
    rules.pursuit = p[16];
    host.tick = p[17];
    host.pitch = p[18];
    host.depth = p[19];
    host.state = p[20];
    field.scripted = p[21];
    save.location.flags = p[22];
    for (unsigned i = 0; i < 8; ++i) rules.choices[i] = p[23+i];
    for (unsigned i = 0; i < 16; ++i)
        rules.groups[i] = {uint16_t(i+1),uint16_t(i+2),uint16_t(i+3)};
    if (!s.tick(rules,save,field,host)) return false;
    auto& e = save.encounter;
    int out[] = {s.position.x,s.position.y,s.position.z,s.safe.x,s.safe.y,s.safe.z,
        s.waypoint.x,s.waypoint.z,int(s.goal),s.speed,s.pursuing,s.cooldown,s.distance,
        s.opacity,s.visible,s.drawn,s.previousVisible,s.model.x,s.model.y,s.model.z,s.pitch,
        s.ring.x,s.ring.y,s.ring.z,s.spin,int(field.request),int(host.state),host.music,
        e.slots[0],e.slots[1],e.slots[2],e.group,e.mode,host.stored.x,host.stored.y,host.stored.z,
        e.variant};
    std::copy_n(out, 37, p);
    return true;
}
#endif
} // namespace symbol_test
