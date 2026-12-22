// The models that fighters wear in battle (overlay 4).
#pragma once

#include <cassert>
#include <cstring>
#include <functional>
#include <vector>

#include "../game/battle/gear.hpp"

namespace gear_test {
using spectrobes::battle::Gear;

struct Host {
    std::vector<int> events;
    std::function<uint32_t(uint32_t)> read;
    std::array<unsigned, 4> levels{};
    void add(std::initializer_list<int> e) { events.insert(events.end(), e); }
    uint32_t word(uint32_t at) { return read(at); }
    unsigned level(unsigned slot) { return levels[slot]; }
    void bind(unsigned part, unsigned clip) { add({1, int(part), int(clip)}); }
    void sound(uint32_t bank, uint32_t number) { add({2, int(bank), int(number)}); }
    void aim(uint16_t cone, int32_t distance) { add({3, cone, distance}); }
    void forget() { add({4}); }
    void launch(const Gear::Launch& l) {
        add({5, int(l.row), int(l.first), int(l.second), int(l.argument), l.offset[0], l.offset[1], l.offset[2], l.place});
    }
    bool command(uint32_t, Gear&, bool&) { return false; }
};

inline void testGear() {
    // Action 1 plays clip 3 once and waits for its end, then stays with a picture.
    const std::vector<uint32_t> memory{0, 0, 0, 0, 0, 0, 0, 0x120, 0x020A2F34, 0x00010003, 0x020A2F04, 0x80000005, 0x999, 0x020A2D28};
    Host host;
    host.read = [&](uint32_t at) { return memory[at < 0x120 ? (at - 0x100) / 4 : 8 + (at - 0x120) / 4]; };
    Gear gear;
    Gear::Wearer wearer;
    wearer.at = {5, 6, 7};
    gear.begin(0x100, wearer, 0, 1, 1, 2048);
    gear.clips[0].loaded = true;
    gear.step(&wearer, host);
    assert(gear.action == 0);  // Still in its first frame
    gear.settle();
    gear.step(&wearer, host);
    assert(gear.action == 1 && gear.clip == 3 && gear.clips[0].once && gear.clips[0].running && gear.wait == 1);
    const auto pose = gear.follow(wearer, true, {});
    assert(pose.look == 1 && !gear.wanted && pose.at[2] == 7 * 4096 && pose.at[0] == 5 * 4096 + 2048 - Gear::middle);
    gear.clips[0].over = true;
    gear.step(&wearer, host);
    assert(gear.picture == 0x999 && gear.wait == 5);
    gear.life = Gear::leaving;
    gear.settle();
    assert(!gear.scripts);
}
} // namespace gear_test

#ifdef REFERENCE_TEST
extern "C" {
int gearFollowing(uint32_t setup) { return gear_test::Gear::following(setup); }
// `what`: 0 a frame's scripts, 1 the place, 2 the end of the frame, 3 a new one. `rom` reads as in memory. Events as in Host.
int battleGear(int what, uint8_t* ram, uint32_t at, uint32_t unit, uint32_t arena, const unsigned* levels, const uint32_t* start, int* events) {
    using gear_test::Gear;
    const auto ptr = [&](uint32_t from) { return ram + (from - 0x02000000); };
    const auto read = [&](uint32_t from, auto& value) { std::memcpy(&value, ptr(from), sizeof value); };
    const auto word = [&](uint32_t from) { uint32_t v; read(from, v); return v; };
    Gear g;
    Gear::Wearer w;
    const auto clips = [&](uint32_t from, std::array<Gear::Clip, 4>& all) {
        for (unsigned i = 0; i < 4; ++i, from += 28) {
            const uint32_t file = word(from + 8), flags = word(from + 16);
            all[i] = {file != 0, file ? word(file) : 0, (word(from + 12) & 2) != 0, (flags & 1) != 0, (flags & 2) != 0, word(from + 24)};
        }
    };
    const bool worn = unit != 0;
    if (worn) {
        read(unit + 0x5A, w.species), read(unit + 0x64, w.health), read(unit + 0x6C, w.state), read(unit + 0x78, w.action), read(unit + 0x6A, w.reaction);
        read(unit + 0x338, w.ending), read(unit + 0xB4, w.left), read(unit + 0xC4, w.offset), read(unit + 0xD0, w.at), read(unit + 0x118, w.angles);
        read(unit + 0x344, w.clip), read(unit + 0x346, w.clipMode), clips(unit + 0x2AC, w.clips);
    }
    const auto fields = [&](auto&& visit) {
        visit(at, g.scripts), visit(at + 4, g.update), visit(at + 8, g.script), visit(at + 0xC, g.back), visit(at + 0x10, g.picture), visit(at + 0x14, g.wait);
        visit(at + 0x16, g.life), visit(at + 0x1C, g.side), visit(at + 0x1E, g.look), visit(at + 0x20, g.state), visit(at + 0x22, g.flags), visit(at + 0x24, g.lock);
        visit(at + 0x26, g.wanted), visit(at + 0x28, g.action), visit(at + 0x3C, g.shift), visit(at + 0x48, g.at), visit(at + 0x54, g.angles);
        visit(at + 0x60, g.clip), visit(at + 0x62, g.clipMode), visit(at + 0x64, g.speed);
    };
    fields([&](uint32_t from, auto& value) { read(from, value); });
    clips(at + 0x1EC, g.clips);
    gear_test::Host host;
    host.read = word;
    std::copy(levels, levels + 4, host.levels.begin());
    if (what == 0) g.step(worn ? &w : nullptr, host);
    if (what == 1 && g.active()) {
        std::array<int32_t, 3> stand;
        read(arena + 0x14, stand);
        const auto pose = g.follow(w, worn, stand);
        const auto put = [&](uint32_t to, auto value) { std::memcpy(ptr(to), &value, sizeof value); };
        put(at + 0xB0, pose.at[0]), put(at + 0xB8, pose.at[1]), put(at + 0xB4, pose.at[2]);
        put(at + 0x7C, pose.angles[0]), put(at + 0x7A, pose.angles[1]), put(at + 0x7E, pose.angles[2]), put(at + 0x70, pose.look);
        for (unsigned i = 0; i < 3; ++i) put(at + 0x80 + 4 * i, word(at + 0x68));
    }
    if (what == 2) g.settle();
    if (what == 3) g.begin(start[0], w, uint16_t(start[1]), uint16_t(start[2]), uint16_t(start[3]), start[4]);
    fields([&](uint32_t to, auto& value) { std::memcpy(ptr(to), &value, sizeof value); });
    if (what < 2)
        for (unsigned i = 0; i < 4; ++i) {
            const uint32_t to = at + 0x1EC + 28 * i, file = word(to + 8);
            const auto& c = g.clips[i];
            if (file) std::memcpy(ptr(file), &c.frame, 4);
            const uint32_t flags = (word(to + 16) & ~3u) | unsigned(c.running) | unsigned(c.once) << 1;
            std::memcpy(ptr(to + 16), &flags, 4), std::memcpy(ptr(to + 24), &c.speed, 4);
        }
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
}
#endif
