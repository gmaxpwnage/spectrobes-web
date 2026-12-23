#pragma once

#include "../game/excavation/scratch.hpp"
#include "../game/excavation/tools.hpp"
#include "../game/graphics/camera.hpp"
#include <cassert>
#include <cstring>
#include <memory>
#include <vector>

namespace tool_test {
using namespace spectrobes;
namespace dig = excavation;

// Records sounds as track * 1000 + id, or -track when one stops.
struct SoundLog {
    std::vector<int> events;
    void play(int track, int sound) { events.push_back(track * 1000 + sound); }
    void stop(int track) { events.push_back(-track); }
};

struct Session {
    std::vector<uint8_t> mask = std::vector<uint8_t>(256 * 192), soil = std::vector<uint8_t>(224 * 192, 80);
    std::vector<uint16_t> texture = std::vector<uint16_t>(256 * 192, 0x7FFF);
    std::vector<dig::TextureWrite> writes = std::vector<dig::TextureWrite>(60000);
    Camera camera{};
    Random random{1, 2};
    dig::Excavation ground{{mask.data(), soil.data(), texture.data(), 0, 0}, {writes.data(), 0}, {}};
    std::array<dig::Tool, 3> brushes{};
    dig::PressureGauge pressure;
    dig::DamageGauge damage;
    dig::CleaningGauge cleaning;
    int16_t kits = 0;
    dig::Toolbox tools;
    SoundLog sounds;

    dig::DigSite site() {
        return {ground, random, camera, brushes, pressure, damage, cleaning, kits};
    }
};

inline void testMeters() {
    SoundLog sounds;
    Random random{1, 2};
    dig::PressureGauge pressure;
    pressure.value = 12000;
    assert(!pressure.update(false, 0, random, sounds) && pressure.alarm && pressure.shown == 12000);
    assert(pressure.segment() == 6 && pressure.face() == 3);
    const auto filled = pressure.segments();
    assert(filled[0] == 4 && filled[5] == 7 && filled[6] == 12000 / 256 - 39 && filled[7] == 0);
    pressure.value = 0;
    pressure.update(false, 0, random, sounds);
    assert(pressure.shown == 12000 - 512 && !pressure.alarm);
    assert((sounds.events == std::vector<int>{4135, -4}));
    // A crack releases the pressure. At the top it is nearly certain.
    bool cracked = false;
    for (int tick = 0; tick < 40 && !cracked; ++tick) {
        pressure.value = 0x3F00;
        cracked = pressure.update(true, 0, random, sounds);
    }
    assert(cracked && pressure.value == 0 && pressure.shown == 0 && sounds.events.back() == 4136);

    dig::DamageGauge damage;
    damage.damage = 2;
    for (int i = 0; i < 20; ++i) damage.update();
    assert(damage.shown == 10 && damage.cells()[0] == 8 && damage.cells()[1] == 2);
    damage.repaired = true;
    damage.update();
    assert(damage.damage == 1 && damage.shown == 9);

    dig::CleaningGauge cleaning;
    cleaning.percent = 95;
    assert(cleaning.update(sounds) && !cleaning.update(sounds) && cleaning.rank() == 3);
    assert((dig::Rating{0, 0, 9, 0, 100, 0, 0}.experience() == 37));
    assert((dig::Rating{15, 0, 9, 0, 100, 0, 0}.experience() == 1));
    assert((dig::Rating{0, 0, 9, 0, 100, 3, 0}.experience() == 0));
    assert(dig::Rating::add(59990, 37) == 60000);
    assert(dig::excavationLevel(1499) == 0 && dig::excavationLevel(60000) == 5);

    dig::Scanner scanner;
    for (int i = 0; i < 16; ++i) assert(scanner.update(true, sounds) == 31);
    scanner.updatePrompt();
    assert(scanner.promptVisible && scanner.update(true, sounds) == 24 && scanner.ticksUsed == 1);
    scanner.update(false, sounds);
    scanner.updatePrompt();
    assert(!scanner.promptVisible && scanner.fade == 0);
}

inline void testSlabs() {
    Random random{1, 2};
    const int16_t arc[129]{};
    std::vector<int16_t> pairs(8192);
    for (unsigned i = 1; i < pairs.size(); i += 2) pairs[i] = 4096;
    dig::RockSlabs rock;
    assert(rock.cleared());
    rock.build(2, random);
    assert(!rock.cleared() && rock.slabs[0].remaining == 40 && !rock.slabs[2].remaining);
    assert(rock.slabs[0].depth == 0x88000 && rock.slabs[1].depth == 0x80000);
    // The triangles cover the slab without gaps.
    int64_t area = 0;
    for (const auto& shard : rock.slabs[0].shards) {
        const auto& t = shard.texture;
        area += std::abs(int64_t(t[1].x - t[0].x) * (t[2].y - t[0].y) - int64_t(t[2].x - t[0].x) * (t[1].y - t[0].y));
    }
    assert(area == int64_t(2) * (10 * 91750) * (10 * 78643));
    // With a flat angle table every shard flies to one side.
    const AngleTables angles{arc, pairs.data()};
    assert(rock.smash({-60000, 0}, angles, random) && rock.smash({-60000, 0}, angles, random));
    assert(!rock.smash({0, 0}, angles, random));
    for (int i = 0; i < 80 && !rock.cleared(); ++i) rock.advance();
    assert(rock.cleared());

    dig::BreathDetector breath;
    std::array<uint8_t, 64> samples{};
    samples[63] = 137;
    for (int i = 0; i < 4; ++i) assert(!breath.update(samples, dig::BreathDetector::blowerLevel));
    assert(breath.update(samples, dig::BreathDetector::blowerLevel));
    assert(!breath.update(samples, dig::BreathDetector::gustLevel));
}

inline void testTools() {
    testMeters();
    testSlabs();
    auto session = std::make_unique<Session>();
    auto& s = *session;
    auto site = s.site();
    const dig::ToolTouch tap{true, true, {100, 100}, {}}, idle{};
    auto tick = [&](unsigned tool, const dig::ToolTouch& touch) {
        return s.tools.update(tool, touch, site, s.sounds);
    };
    // A tap with the solvent wets 64 cells. What is left dries up 120 ticks
    // after the touch.
    s.tools.solvent.update(s.tools.use, tap, s.ground.field, s.ground.uploads, s.random,
                           s.pressure.value, s.sounds, [](Point) {});
    const auto& drops = s.tools.solvent.drops;
    assert(drops[100 * 224 + 98] == 3 && !drops[100 * 224 + 102]);
    for (int i = 0; i < 120; ++i)
        s.tools.solvent.update(s.tools.use, idle, s.ground.field, s.ground.uploads, s.random,
                               s.pressure.value, s.sounds, [](Point) {});
    assert(!s.tools.busy(4) && s.soil[100 * 224 + 100] == 68 && s.pressure.value == 0);
    // The sound stops when the drops are used up, and again at the time limit.
    assert((s.sounds.events == std::vector<int>{1128, -1, -1}));

    // Repairs take 128 ticks and one kit.
    s.kits = 1;
    s.damage.damage = 3;
    assert(tick(8, tap).used && s.tools.busy(8));
    s.tools.repair.shine = 128;
    assert(tick(8, idle).kitSpent && s.kits == 0);
    s.damage.update();
    assert(s.damage.damage == 2 && !tick(8, tap).used && !s.tools.busy(8));

    // A charge on a sturdy find always succeeds.
    site.sturdy = true;
    for (int i = 0; i < 400 && s.cleaning.percent != 100; ++i) assert(!tick(5, tap).findBroke);
    assert(s.cleaning.percent == 100 && s.damage.damage == 13 && !s.tools.charge.rockVisible);

    // The sweep clears one column at a time.
    s.ground.uploads.count = 0;
    assert(tick(3, tap).used);
    site.sweepColumn = 2;
    assert(!tick(3, idle).findBroke && s.ground.uploads.count == 384);
    site.sweepColumn = 113;
    site.sweepDone = true;
    s.ground.uploads.count = 0;
    assert(!tick(3, idle).findBroke && s.tools.sweeper.success);
    s.cleaning.percent = 0;
    tick(3, idle);
    assert(s.cleaning.percent == 100);
    s.tools.prepare(3);
    assert(!s.tools.busy(3));
}

#ifdef REFERENCE_TEST
extern "C" Session* openTools(const void* arc, const void* pairs, const void* matrices) {
    auto* s = new Session;
    s->ground.angles = {static_cast<const int16_t*>(arc), static_cast<const int16_t*>(pairs)};
    std::memcpy(&s->camera, matrices, sizeof s->camera);
    return s;
}
extern "C" void closeTools(Session* s) { delete s; }
extern "C" void setToolField(Session* s, const void* mask, const void* soil, const void* texture,
                             unsigned handle, unsigned mode, const void* debris) {
    std::memcpy(s->mask.data(), mask, s->mask.size());
    std::memcpy(s->soil.data(), soil, s->soil.size());
    std::memcpy(s->texture.data(), texture, 2 * s->texture.size());
    std::memcpy(&s->ground.debris, debris, sizeof s->ground.debris);
    s->ground.field.handle = handle;
    s->ground.field.mode = mode;
}

// in: held, tapped, x, y, previous x, previous y, column or breath or shine, sweep done,
// certain (1 sturdy, 2 known mineral), uploads, brush strength, contact
extern "C" int tickTool(Session* s, unsigned tool, const int* in, const uint8_t* weights,
                        uint16_t* seeds, int* out) {
    const dig::ToolTouch touch{bool(in[0]), bool(in[1]), {in[2], in[3]}, {in[4], in[5]}};
    s->random = {seeds[0], seeds[1]};
    s->ground.uploads.count = in[9];
    s->sounds.events.clear();
    if (tool < 3) s->brushes[tool] = {weights, unsigned(in[10]), unsigned(in[11])};
    if (s->tools.repair.working) s->tools.repair.shine = uint16_t(in[6]);
    auto site = s->site();
    site.sturdy = in[8] == 1;
    site.knownMineral = in[8] == 2;
    site.blowing = in[6];
    site.sweepColumn = int16_t(in[6]);
    site.sweepDone = in[7];
    const auto result = s->tools.update(tool, touch, site, s->sounds);
    seeds[0] = s->random.seed;
    seeds[1] = s->random.mix;
    *out++ = result.used + 2 * result.findBroke + 4 * result.kitSpent;
    *out++ = int(s->ground.uploads.count);
    *out++ = int(s->sounds.events.size());
    for (int event : s->sounds.events) *out++ = event;
    return s->tools.busy(tool);
}

extern "C" void setGauges(Session* s, const int* v) {
    s->pressure.value = int16_t(v[0]);
    s->damage.set(0);
    s->damage.damage = uint16_t(v[1]);
    s->damage.shown = uint16_t(v[2]);
    s->cleaning.percent = uint16_t(v[3]);
    s->kits = int16_t(v[4]);
}

extern "C" void readTool(Session* s, unsigned tool, int* out) {
    for (int v : {int(s->pressure.value), int(s->damage.damage), int(s->damage.shown), int(s->cleaning.percent),
                  int(s->kits), int(s->damage.repaired), int(s->tools.use.armed), int(s->ground.shadedSinceLaunch)}) *out++ = v;
    auto put = [&](std::initializer_list<int> values) { for (int v : values) *out++ = v; };
    if (tool < 3) put({s->tools.use.sounding});
    if (tool == 3) put({int(s->tools.sweeper.phase), s->tools.sweeper.cleared, s->tools.sweeper.success});
    if (tool == 4) {
        put({s->tools.solvent.wet, s->tools.solvent.timeLeft, s->tools.use.sounding, s->tools.bubbles.cells, s->tools.bubbles.next});
        for (auto& b : s->tools.bubbles.pool) put({b.frame, b.x, b.y});
    }
    if (tool == 5) {
        put({int(s->tools.charge.phase), int(s->tools.charge.ticks), int(s->tools.charge.angle), int(s->tools.charge.brightness),
             s->tools.charge.rockVisible, s->tools.charge.success});
        for (auto& f : s->tools.charge.fragments) put({f.frame, f.x, f.y, f.speed});
    }
    if (tool == 6) put({s->tools.vacuum.heldTicks, s->tools.vacuum.angle, s->tools.use.sounding, s->tools.vacuum.center.x, s->tools.vacuum.center.y});
    if (tool == 7) {
        put({s->tools.blower.active, s->tools.blower.cooldown, s->tools.blower.next, s->tools.blower.loosened});
        for (int r : s->tools.blower.radius) put({r});
    }
    if (tool == 8) put({s->tools.repair.working, s->tools.repair.shine});
}

extern "C" const uint8_t* toolSoil(Session* s) { return s->soil.data(); }
extern "C" const uint8_t* toolDrops(Session* s) { return s->tools.solvent.drops.data(); }
extern "C" const void* toolDebris(Session* s) { return &s->ground.debris; }
extern "C" void toolUploads(Session* s, unsigned* offsets, uint16_t* colors) {
    for (unsigned i = 0; i < s->ground.uploads.count; ++i) {
        offsets[i] = s->writes[i].offset;
        colors[i] = s->writes[i].color;
    }
}

// state: value, shown, alarm, ticks, segment, canCrack, level
extern "C" int tickPressure(int* v, uint16_t* seeds, int* out) {
    dig::PressureGauge gauge;
    gauge.value = int16_t(v[0]);
    gauge.shown = int16_t(v[1]);
    gauge.alarm = v[2];
    gauge.ticks = uint16_t(v[3]);
    SoundLog sounds;
    Random random{seeds[0], seeds[1]};
    const bool cracked = gauge.update(v[5], v[6], random, sounds);
    seeds[0] = random.seed;
    seeds[1] = random.mix;
    v[0] = gauge.value;
    v[1] = gauge.shown;
    v[2] = gauge.alarm;
    v[3] = gauge.ticks;
    v[4] = gauge.segment();
    *out++ = cracked;
    *out++ = gauge.face();
    for (int n : gauge.segments()) *out++ = n;
    for (int n : sounds.events) *out++ = n;
    return int(sounds.events.size());
}
extern "C" void tickDamage(int* v, int* cells) {
    dig::DamageGauge gauge{uint16_t(v[0]), uint16_t(v[1]), bool(v[2])};
    gauge.update();
    v[0] = gauge.damage;
    v[1] = gauge.shown;
    v[2] = gauge.repaired;
    for (int n : gauge.cells()) *cells++ = n;
}
extern "C" int tickCleaning(int percent, int canFinish, int* out) {
    dig::CleaningGauge gauge{uint16_t(percent), bool(canFinish)};
    SoundLog sounds;
    const bool appeared = gauge.update(sounds);
    for (int n : gauge.digits()) *out++ = n;
    *out++ = gauge.rank();
    *out++ = gauge.canFinish;
    return appeared;
}
extern "C" unsigned tickScanner(int* v, int held, int* events, int* count) {
    dig::Scanner scanner{uint16_t(v[0]), unsigned(v[1]), dig::Scanner::Prompt(v[2]), bool(v[3])};
    SoundLog sounds;
    const unsigned opacity = scanner.update(held, sounds);
    v[0] = scanner.fade;
    v[1] = int(scanner.ticksUsed);
    v[2] = int(scanner.prompt);
    *count = int(sounds.events.size());
    for (int n : sounds.events) *events++ = n;
    return opacity;
}
extern "C" void tickPrompt(int* v) {
    dig::Scanner scanner{0, 0, dig::Scanner::Prompt(v[0]), bool(v[1])};
    scanner.updatePrompt();
    v[0] = int(scanner.prompt);
    v[1] = scanner.promptVisible;
}
extern "C" unsigned rateExcavation(const unsigned* v) {
    return dig::Rating{v[0], v[1], v[2], v[3], v[4], v[5], v[6]}.experience();
}
// The shards in the original's order of arrays.
extern "C" void readSlabs(const dig::RockSlabs* rock, int16_t* corners, int* texture, int16_t* centers,
                          int* motion, int* state) {
    for (const auto& slab : rock->slabs) {
        *state++ = slab.remaining;
        *state++ = slab.depth;
        for (const auto& shard : slab.shards) {
            for (int i = 0; i < 3; ++i) {
                for (int v : {shard.corners[i].x, shard.corners[i].y, shard.corners[i].z}) *corners++ = int16_t(v);
                *texture++ = shard.texture[i].x;
                *texture++ = shard.texture[i].y;
            }
            for (int v : {shard.center.x, shard.center.y, shard.center.z}) *centers++ = int16_t(v);
            for (Vector3 v : {shard.position, shard.velocity}) {
                *motion++ = v.x;
                *motion++ = v.y;
                *motion++ = v.z;
            }
            for (dig::Angles a : {shard.spin, shard.rotation})
                for (int v : {a.x, a.y, a.z}) *motion++ = v;
            *motion++ = int(shard.state);
        }
    }
    *state++ = rock->smashed;
}
extern "C" dig::RockSlabs* openSlabs(unsigned count, uint16_t* seeds) {
    Random random{seeds[0], seeds[1]};
    auto* rock = new dig::RockSlabs;
    rock->build(count, random);
    seeds[0] = random.seed;
    seeds[1] = random.mix;
    return rock;
}
extern "C" unsigned shardState(int x, int y) {
    dig::RockSlabs rock;
    auto& shard = rock.slabs[0].shards[0];
    shard.state = dig::Shard::State::flying;
    shard.position = {x, y, 0};
    rock.advance();
    return unsigned(shard.state);
}
extern "C" void closeSlabs(dig::RockSlabs* rock) { delete rock; }
extern "C" unsigned slabCount(uint16_t* seeds) {
    Random random{seeds[0], seeds[1]};
    return dig::RockSlabs::randomCount(random);
}
extern "C" int tickSlabs(dig::RockSlabs* rock, int tapped, int x, int y, uint16_t* seeds,
                         const void* arc, const void* pairs, const void* matrices) {
    Random random{seeds[0], seeds[1]};
    Camera camera;
    std::memcpy(&camera, matrices, sizeof camera);
    auto scene = std::make_unique<dig::ScratchState>();
    scene->rock = *rock;
    auto session = std::make_unique<Session>();
    session->ground.angles = {static_cast<const int16_t*>(arc), static_cast<const int16_t*>(pairs)};
    session->camera = camera;
    session->random = random;
    auto site = session->site();
    scene->breakRock({bool(tapped), bool(tapped), {x, y}, {}}, site, session->sounds);
    *rock = scene->rock;
    seeds[0] = session->random.seed;
    seeds[1] = session->random.mix;
    return scene->ui.clock.running + 2 * (session->sounds.events == std::vector<int>{1132}) + 4 * rock->cleared();
}
extern "C" void blowDebris(dig::Debris* pool) { dig::gust(*pool); }
extern "C" int hearBreath(unsigned* loud, const uint8_t* samples, int blower) {
    dig::BreathDetector detector{*loud};
    std::array<uint8_t, 64> buffer;
    std::memcpy(buffer.data(), samples, buffer.size());
    const bool heard = detector.update(buffer, blower ? dig::BreathDetector::blowerLevel
                                                      : dig::BreathDetector::gustLevel);
    *loud = detector.loudTicks;
    return heard;
}
extern "C" int extractionOdds(unsigned percent, const uint16_t* seeds) {
    Random random{seeds[0], seeds[1]};
    return dig::extractionSucceeds(percent, random);
}
extern "C" void numberRow(unsigned value, int* out) {
    const dig::NumberRow row{uint16_t(value)};
    for (int i = 0; i < 5; ++i) {
        out[i] = row.digits[i];
        out[5 + i] = row.positions[i];
    }
    out[10] = row.plusSign;
}
// v: entry event, count, flag 167, broken damage, item, mineral, cube, part of the evolved form,
// part present, part index, quality, then milestone 1 and flag 615.
extern "C" void storeFindTest(int* v, uint32_t* minerals, uint8_t* counts, uint8_t* fossils) {
    map::Save save;
    save.mapId = v[0], save.fossilsFound = v[1];
    save.setFlag(167, v[2]);
    std::memcpy(save.mineralsFound.data(), minerals, 8);
    std::memcpy(save.itemCounts.data(), counts, save.itemCounts.size());
    std::memcpy(save.fossils.data(), fossils, sizeof save.fossils);
    dig::storeFind(save, {uint16_t(v[4]), bool(v[5]), bool(v[6]), bool(v[7]), {bool(v[8]), v[9], v[10]}}, v[3]);
    v[0] = save.mapId, v[1] = save.fossilsFound;
    v[11] = save.milestones[1], v[12] = save.flag(0x267);
    std::memcpy(minerals, save.mineralsFound.data(), 8);
    std::memcpy(counts, save.itemCounts.data(), save.itemCounts.size());
    std::memcpy(fossils, save.fossils.data(), sizeof save.fossils);
}
extern "C" unsigned openFind(unsigned code, int* v) {
    const auto parts = FindCode::unpack(uint16_t(code));
    const auto find = dig::Find::from(parts);
    v[0] = find.item, v[1] = find.mineral, v[2] = find.fossil.hasPart;
    v[3] = find.evolvedPart, v[4] = find.fossil.partIndex, v[5] = parts.sturdy;
    return parts.pack();
}
extern "C" unsigned levelFor(unsigned experience) { return dig::excavationLevel(uint16_t(experience)); }
extern "C" void gradeFossil(int* v, unsigned damage, unsigned last, unsigned active) {
    dig::FossilQuality fossil{bool(v[0]), v[1], v[2]};
    fossil.grade(damage, last, active);
    v[0] = fossil.hasPart;
    v[1] = fossil.partIndex;
    v[2] = fossil.quality;
}
#endif

} // namespace tool_test
