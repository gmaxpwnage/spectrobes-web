#pragma once

#include <cassert>
#include <cstring>

#include "../game/map/boss_figure.hpp"
#include "../game/map/rolling_floor.hpp"

namespace boss_test {

using namespace spectrobes;
using namespace spectrobes::map;

inline void testBoss() {
    static constexpr auto record = [] {
        std::array<uint8_t, 200> bytes{};
        bytes[0] = 9, bytes[2] = 8, bytes[16] = 7, bytes[48] = 2;
        return bytes;
    }();
    const BossFigure::Files files{[](uint16_t) { return Bytes{record.data(), record.size()}; },
                                  [](uint16_t, int16_t) { return std::optional<uint16_t>(40); },
                                  [](uint16_t) { return uint16_t(3 | 2 << 5); }};
    auto noStory = [](unsigned) { return false; };
    Save save;
    Field field;
    InteractionActor actor;
    save.mapId = 206;
    save.location.scene = 16;
    returnFromBattle(save, field, true);
    assert(save.flag(606) && field.bossEvent);

    // Black on the third step, which is also the first of 31 to clear. Steps
    // take two ticks, and the tick after the last one ends the event.
    auto boss = BossFigure::place(actor, 36, 0, save, field, files, noStory);
    assert(BossFigure::enemy(36) == 201 && boss.clipNumber == 2 && boss.clip.loop);
    assert(boss.tick(actor, {}, save, field, files) == BossFigure::Sound::vanish);
    int ticks = 1;
    while (field.bossEvent) boss.tick(actor, {}, save, field, files), ++ticks;
    assert(boss.gone && !boss.alpha && ticks == 66);

    RollingFloor floor;
    floor.length = 12, floor.tilt = 910, floor.strips = 6;
    floor.update(-13 * 4096);
    assert(floor.stripAfter(-13 * 4096) == 2 && floor.angles[2] == 0);
    assert(floor.angles[3] == uint16_t(-834) && floor.angles[4] == uint16_t(-910));
}

#ifdef REFERENCE_TEST
struct BossState {
    BossFigure boss;
    BossFigure::Files files;
    InteractionActor actor;
    Save save;
    Field field;
};
// p: model, behavior, boss event, map event, flag 609, hidden, player z, position, record, colors.
extern "C" BossState* bossCreate(const int* p, const uint8_t* record, int (*color)(int), int (*length)(int, int)) {
    auto* s = new BossState;
    s->files = {[=](uint16_t) { return Bytes{record, 200}; },
                [=](uint16_t file, int16_t clip) { return std::optional(uint16_t(length(file, clip))); },
                [=](uint16_t model) { return uint16_t(color(model)); }};
    s->field.bossEvent = p[2], s->save.mapId = uint16_t(p[3]), s->actor.hidden = p[5], s->field.position.z = p[6];
    s->actor.position = {p[7], p[8], p[9]};
    const bool husk = p[4];
    s->boss = BossFigure::place(s->actor, uint16_t(p[0]), uint32_t(p[1]), s->save, s->field, s->files,
                                [=](unsigned flag) { return flag == 609 && husk; });
    return s;
}
extern "C" void bossDestroy(BossState* s) { delete s; }
extern "C" void bossWalk(BossState* s, const int* destination, int remaining) {
    s->actor.destination = {destination[0], destination[1], destination[2]};
    s->actor.remaining = uint16_t(remaining), s->actor.scripted = true;
}
extern "C" int bossTick(BossState* s, int playerZ, int offsetY, int offsetZ) {
    s->field.position.z = playerZ;
    return int(s->boss.tick(s->actor, {0, offsetY, offsetZ}, s->save, s->field, s->files));
}
extern "C" void bossSet(BossState* s, int event) { s->field.bossEvent = event; }
extern "C" void bossAdvance(BossState* s) { s->boss.clip.advance(); }
extern "C" int bossRead(const BossState* s, int* out) {
    const auto& b = s->boss;
    const int values[] = {int(b.action), b.model, b.texture, b.clipFile, b.clipNumber, b.clip.frame, b.clip.playing, b.clip.loop,
                          b.diffuse, b.alpha, b.opacity, b.ticks, b.drawn, b.gone, s->field.bossEvent, s->actor.scripted,
                          s->actor.remaining, s->actor.position.x, s->actor.position.y, s->actor.position.z};
    std::memcpy(out, values, sizeof values);
    return int(std::size(values));
}
extern "C" void bossDisplayed(const BossState* s, int* out) { std::memcpy(out, &s->boss.displayed, 12); }
// p: event, scene, previous scene, won, hp, full hp.
extern "C" void battleReturn(const int* p, int* out) {
    Save save;
    Field field;
    field.bossEvent = true;
    save.mapId = uint16_t(p[0]);
    save.location.flags = 0x2308, save.location.heading = 7, save.location.position = {1, 2, 3};
    save.location.scene = uint16_t(p[1]), save.location.previous = uint16_t(p[2]);
    save.party.hp = uint16_t(p[4]), save.maxHp = uint16_t(p[5]);
    returnFromBattle(save, field, p[3]);
    int flag = 0;
    for (unsigned i = 1; i < 640; ++i)
        if (save.flag(i)) flag = int(i);
    const auto& l = save.location;
    const int values[] = {flag, field.bossEvent, save.mapId, l.flags, l.scene, l.previous, l.heading,
                          l.position.x, l.position.y, l.position.z, save.party.hp};
    std::memcpy(out, values, sizeof values);
}
extern "C" void rollFloor(const int* p, const int* joints, uint16_t* angles, int* out) {
    RollingFloor floor;
    floor.length = int16_t(p[0]), floor.tilt = uint16_t(p[1]), floor.strips = uint16_t(p[2]);
    std::memcpy(floor.angles.data(), angles, sizeof floor.angles);
    floor.update(p[3]);
    std::memcpy(angles, floor.angles.data(), sizeof floor.angles);
    std::vector<RollingFloor::Matrix> matrices(unsigned(p[2]) + 1);
    std::memcpy(matrices.data(), joints, matrices.size() * sizeof(RollingFloor::Matrix));
    const auto offset = floor.offset(p[4], matrices);
    out[0] = floor.stripAfter(p[3]), out[1] = offset.y, out[2] = offset.z, out[3] = offset.angle;
}
#endif

} // namespace boss_test
