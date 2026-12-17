#pragma once

#include "../game/map/scene.hpp"
#include <cassert>

namespace player_test {
using namespace spectrobes;
using namespace spectrobes::map;

struct Host {
    unsigned down = 0, edge = 0;
    int effects = 0;
    unsigned held() { return down; }
    unsigned pressed() { return edge; }
    bool flag(int id) { assert(id == 159); return true; }
    int entryEvent() { return 0xfffe; }
    void sound(int id) { effects |= id == 35 ? 1 : id == 24 ? 2 : id == 21 ? 8 : 256; }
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
}

#ifdef REFERENCE_TEST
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
