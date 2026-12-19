#pragma once

#include "../game/map/scene.hpp"
#include "symbol_probe.hpp"
#include <cassert>

namespace player_test {
using namespace spectrobes;
using namespace spectrobes::map;

struct Host {
    unsigned down = 0, edge = 0;
    int effects = 0;
    unsigned held() { return down; }
    unsigned pressed() { return edge; }
    unsigned flags = 0;
    bool flag(int id) {
        if (id == 159) return true;
        assert(id == 228 || id == 220 || id == 253);
        return flags & (id == 228 ? 1 : id == 220 ? 2 : 4);
    }
    int event = 0xfffe;
    int entryEvent() { return event; }
    int soundId = 0;
    void sound(int id) {
        soundId = id;
        effects |= id == 35 ? 1 : id == 24 ? 2 : id == 21 ? 8 : id == 19 ? 1024 : 256;
    }
    void interact() { effects |= 4; }
    bool animationTick() { return true; }
    void clip(int, bool restart) { effects |= restart ? 16 : 512; }
    void clearPause() {}
    void finishPlayer() { effects |= 32; }
    void resolveGround() { effects |= 64; }
};

inline void testPlayer() {
    Save save;
    Scene scene;
    Host host;
    scene.tasks.fieldActive = true;
    host.down = 0x50;
    scene.updatePlayer(save, host);
    assert(scene.field.position.x == 59 && scene.field.position.z == -59);
    scene.player.triggersEnabled = true;
    scene.player.triggers.entries.push_back({{4096, 0, 0}, 510, 9,
                                             {-5000, 0, -500}, {5000, 0, -500}});
    scene.updatePlayer(save, host);
    assert(scene.tasks.pendingEvent == 510 && scene.field.scripted);
    scene.tasks.queue(scene.field, 511);
    assert(scene.tasks.pendingEvent == 510);
    scene.player.walk.start(save, scene.field, {300, -501, 93}, 2, false, 4);
    scene.updatePlayer(save, host);
    scene.updatePlayer(save, host);
    assert(scene.player.walk.active && scene.field.position.y == -501);
    scene.updatePlayer(save, host);
    assert(!scene.player.walk.active && scene.field.heading == 6*eighthTurn);
}

#ifdef REFERENCE_TEST
extern "C" void moveFieldActor(int* p, const uint8_t* table) {
    InteractionActor a;
    symbol_test::Host host;
    host.table = {table,16384};
    host.state = p[0];
    host.tick = p[1];
    host.depth = p[2];
    if (p[3]) a.modelHeight = p[3];
    a.position = {p[4],p[5],p[6]};
    a.safe = {111,222,333};
    a.destination = {p[7],p[8],p[9]};
    a.facing = p[10];
    a.timer = p[11];
    a.remaining = p[12];
    a.finalFacing = p[13];
    a.scripted = p[14] == 1;
    auto floor = [&](Vector3 pos) { return host.floor(pos); };
    if (p[14] == 2) {
        a.clip = 0;
        a.wanderSpecial(host,floor);
    } else if (a.scripted) a.walk(floor);
    else a.wander(p[15],{},p[16],host,floor);
    int out[] = {int(host.state),a.position.x,a.position.y,a.position.z,
        a.safe.x,a.safe.y,a.safe.z,a.speed,a.timer,a.scripted,a.heading,
        a.clip,a.facing,a.remaining};
    std::copy_n(out,14,p);
}

extern "C" void actorDialogue(int* p) {
    Scene scene;
    auto& actor = scene.player.actors.emplace().emplace_back();
    scene.room.resources.push_back(p[0] ? 29 : 1);
    auto& def = scene.room.definitions.emplace_back();
    def.heading = p[1];
    def.arguments = {45,291,633};
    actor.position = {p[2],p[3],p[4]};
    scene.field.position = {p[5],p[6],p[7]};
    actor.requested = p[8];
    actor.pending = true;
    actor.argument = p[9];
    scene.field.scripted = p[10];
    scene.rig.alternate = p[11];
    scene.showLayers = true;
    scene.layers = 31;
    symbol_test::Host host;
    scene.updateInteractions(host);
    auto v = scene.field.shopFocus;
    int out[] = {actor.facing,actor.clip,actor.requested,actor.pending,scene.tasks.pendingEvent,
        scene.field.scripted,scene.rig.alternate,scene.showLayers,int(scene.layers),v.x,v.y,v.z};
    std::copy_n(out,12,p);
}

extern "C" void fieldInteract(int* p, int count) {
    Player player;
    Field field;
    auto& actors = player.actors.emplace();
    player.position = {p[0],p[1],p[2]};
    player.heading = p[3];
    field.position.y = p[4];
    for (int i = 0; i < count; ++i) {
        auto a = p+5+i*6;
        actors.push_back({{a[0],a[1],a[2]},uint16_t(a[3]),uint16_t(a[4]),bool(a[5])});
    }
    player.interact(field);
    for (auto& a : actors) {
        *p++ = a.requested;
        *p++ = a.pending;
    }
}

extern "C" void exitSurface(int* p) {
    Player player;
    Save save;
    Field field;
    Tasks tasks;
    Host host;
    save.location.flags = p[0];
    Ground::Material portal{1, 1, uint16_t(p[1]), uint32_t(p[2]), 65};
    save.surfaceFlag = p[3];
    host.flags = p[4];
    host.event = p[5];
    auto& walk = player.walk;
    walk.ignoreGround = p[6];
    field.position = {p[7], p[8], p[9]};
    save.counters.fill(99);
    player.transfer(portal, save, field, tasks, host);
    const auto& loc = save.location;
    const int values[] = {loc.flags, portal.argument, int(save.status), save.display, save.transferDelay,
                          save.mapId, loc.heading, loc.position.x, loc.position.y, loc.position.z,
                          int(field.request), field.exitSound, host.soundId, int(save.counters[0]),
                          walk.active, walk.run, walk.target.x, walk.target.y, walk.target.z,
                          walk.remaining, walk.facing, walk.ignoreGround, tasks.exitDelay};
    std::copy_n(values, 23, p);
}

extern "C" bool mapGround(const uint8_t* file, unsigned length, unsigned variant,
                          const uint8_t* angles, int* points, unsigned count) {
    auto mesh = Ground::load({file,length}, variant, {angles,258});
    if (!mesh) return false;
    for (unsigned i = 0; i < count; ++i, points += 10) {
        auto hit = mesh->probe({points[0],points[1],points[2]});
        if (!hit) {
            std::fill_n(points, 10, 0);
            continue;
        }
        const auto& c = hit->contact;
        const auto& v = hit->coordinates;
        const auto& normal = hit->normal;
        const int values[] = {1,c.face,c.region,c.material,v.x,v.y,v.z,normal.x,normal.y,normal.z};
        std::copy_n(values, 10, points);
    }
    return true;
}

extern "C" void groundPlayer(int* p, const uint8_t* angles) {
    Ground ground;
    ground.angles = {angles, 258};
    ground.regions.push_back({-16384,-16384,16384,16384,{}});
    auto vector = [&](int i) { return Vector3{p[i],p[i+1],p[i+2]}; };
    for (int j = 0; j < p[0]; ++j) {
        int i = 1 + 9*j;
        ground.regions[0].faces.push_back({vector(i),vector(i+3),vector(i+6),uint16_t(j)});
        ground.materials.push_back({uint32_t(j), uint16_t(p[19]), uint16_t(p[20]), uint32_t(p[21])});
    }
    Player player;
    Save save;
    Field field;
    Tasks tasks;
    Host host;
    player.ground = &ground;
    player.position = vector(22);
    player.lastPosition = vector(25);
    player.heading = p[28];
    player.speed = p[29];
    player.height = p[30];
    player.slide = p[31];
    field.scripted = p[32];
    player.resolveGround(save, field, tasks, host);
    const auto& last = player.lastContact;
    const auto a = player.position, b = player.lastPosition, c = player.correction;
    const int values[] = {a.x,a.y,a.z,b.x,b.y,b.z,c.x,c.y,c.z,last.face,last.region,last.material,
                          player.slide,player.roll,player.hazard,save.surfaceFlag,field.scripted,
                          tasks.pendingEvent,host.effects};
    std::copy_n(values, 19, p);
}

extern "C" void walkPlayer(int* p) {
    Scene scene;
    Save save;
    Host host;
    auto& player = scene.player;
    auto& walk = player.walk;
    auto& field = scene.field;
    field.position = player.position = {p[0], p[1], p[2]};
    walk.start(save, field, {p[3], p[4], p[5]}, p[6], p[7], p[8]);
    walk.ignoreGround = p[9];
    player.height = p[10];
    player.trailDelay = p[11];
    player.trailIndex = p[12];
    player.resume = p[13];
    host.event = p[14];
    save.location.scene = p[15];
    const auto initial = save.location.heading;
    const auto slot = player.trailIndex;
    scene.updatePlayer(save, host);
    const auto& sample = player.trail[slot];
    const int out[] = {initial, walk.active, walk.run, walk.target.x, walk.target.y, walk.target.z,
        walk.remaining, walk.facing, field.position.x, field.position.y, field.position.z,
        field.heading, save.location.heading, player.speed, player.gait, player.animation,
        player.model.y, player.shadow.y, player.shadow.z, player.trailDelay, int(player.trailIndex),
        player.valid[slot], sample.x, sample.y, sample.z, player.resume, host.effects};
    std::copy_n(out, 27, p);
}

extern "C" void fieldPlayer(int* p) {
    Save save;
    Scene scene;
    auto& player = scene.player;
    auto& tasks = scene.tasks;
    auto& field = scene.field;
    Host host;
    host.down = p[0];
    host.edge = p[1];
    save.mapId = p[2];
    save.location.flags = p[3];
    save.location.scene = p[4];
    player.position = {p[5], p[6], p[7]};
    player.correction = {p[8], p[9], p[10]};
    player.speed = p[11];
    player.heading = p[12];
    player.height = p[13];
    player.hazardTimer = p[14];
    player.flash = p[15];
    player.locked = p[16];
    player.frameTick = 1;
    player.frame = p[39];
    player.pitchDegrees = p[40];
    player.automatic = p[41];
    player.reverse = p[42];
    player.slide = p[17];
    player.slideHeading = p[18];
    player.triggersEnabled = p[19];
    auto& contact = player.triggers.entries.emplace_back();
    contact.impulse = {-2896, 0, 2896};
    contact.event = p[20];
    contact.flags = p[21];
    contact.start = {p[43], 0, p[44]};
    contact.end = {p[45], 0, p[46]};
    player.minX = player.minZ = -30000;
    player.maxX = player.maxZ = 30000;
    player.resume = p[22];
    tasks.ready = tasks.fieldActive = true;
    scene.showLayers = true;
    scene.layers = 15;
    save.party.equipment = p[23];
    save.party.hp = p[24];
    for (int j = 0; j < 7; ++j) {
        save.party.members[j] = p[25+j];
        player.partySlots[j] = p[32+j];
    }
    scene.updatePlayer(save, host);
    if (!contact.enabled) host.effects |= 128;
    const int state[] = {int(field.request), field.scripted, field.heading, field.position.x,
        field.position.y, field.position.z, player.speed, player.heading, player.running,
        player.trailDelay, int(player.trailIndex), player.hazard, player.hazardTimer,
        player.flash, player.slideHeading, player.automatic, player.resume, tasks.pendingEvent,
        tasks.top, tasks.bottom, int(scene.layers), scene.showLayers, player.model.y,
        player.shadow.y, player.shadow.z, host.effects, save.party.hp};
    for (int v : state) *p++ = v;
    for (int v : save.party.members) *p++ = v;
    for (int v : {int(player.gait), int(player.animation), int(player.modelPitch),
                  int(player.locked), int(player.reverse)}) *p++ = v;
}
#endif
} // namespace player_test
