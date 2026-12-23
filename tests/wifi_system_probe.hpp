// The setup, the frames and the film player of the Wi-Fi scene (overlay 11).
#pragma once

#include "../game/wifi/wifi_system.hpp"
#include "wifi_scene_probe.hpp"

namespace wifi_system_test {
using spectrobes::WifiMovie;
using spectrobes::WifiSystem;

struct Host : wifi_scene_test::Host {
    unsigned frame = 0;
    WifiSystem::Storage storage = WifiSystem::Storage::busy;
    std::function<void()> clear = [] {};
    uint32_t root = 0;
    void load(unsigned file, unsigned block) { add({1, int(file), int(block)}); }
    void newTexts() { add({30}); }
    void resetScreens() { add({31}); }
    void clearDisplay() { clear(); }
    void stopFrames() { add({32}); }
    void clearWork() { add({33}); }
    void linkRoot(uint32_t script) { root = script; }
    void sprites() { add({34}); }
    void models() { add({35}); }
    unsigned frameCount() { return frame; }
    void freeBackup() { add({36}); }
    void openBackup(int count) { add({37, count}); }
    void freeStored() { add({38}); }
    void closeBackup() { add({39}); }
    void freeFile() { add({40}); }
    void leave() { add({41}); }
    void freeTexts() { add({42}); }
    WifiSystem::Storage save() { return storage; }
    WifiSystem::Storage load() { return storage; }
};
struct Player {
    std::vector<int> events;
    int blocks = 0;
    uint32_t used = 0;
    bool packet = true;
    void add(std::initializer_list<int> e) { events.insert(events.end(), e); }
    bool available() { return packet; }
    void decode() { add({1}); }
    int audioBlocks() { return blocks; }
    uint64_t consumed() { return used; }
    void waitForSpace() { ++used; }
    void readAudio(unsigned channel, unsigned sample) { add({2, int(channel), int(sample)}); }
    void flushAudio(unsigned channel, unsigned sample) { add({3, int(channel), int(sample)}); }
    void startAudio(unsigned) { add({4}); }
    void skipVideo() { add({5}); }
    void waitForFrame() {}
    void present(uint32_t bank) { add({6, int(bank)}); }
};

inline void testWifiSystem() {
    spectrobes::WifiScene scene;
    WifiSystem system{scene, scene.scripts};
    Host host;
    int result = 0;
    scene.scripts.jump(0x020F4860);
    system.run(0x020A7F94, host, result);
    for (int i = 0; i < 16; ++i) assert(scene.scripts.levels[0].step == 1 && system.run(0x020A7F40, host, result));
    assert(scene.scripts.levels[0].step == 2 && scene.display.brightness[1] == 0x4010);
    host.storage = WifiSystem::Storage::lost;
    assert(system.run(0x020A7CC8, host, result) && result == 1);

    WifiMovie film;
    Player player;
    film.begin(1, 48000, 24 << 16, true);
    player.blocks = 15;
    for (int i = 0; i < 4; ++i) assert(!film.step(true, player));
    assert(film.stream.playing && film.stream.written == 60 && player.events.back() == 0x06820000);
    assert(film.blank() == 6 && !film.blank() && film.still() == 2);
    const auto frames = film.stream.frames;
    assert(!film.step(false, player) && film.stream.frames == frames + 1);
    player.packet = false;
    assert(film.step(true, player) && !film.step(true, player));
    assert(WifiMovie::period(24 << 16) == 21818 && film.audio(48000).pan[0] == 64);
}
} // namespace wifi_system_test

#ifdef REFERENCE_TEST
extern "C" {
// `in`: the frame counter and the storage's answer
int wifiSystem(uint32_t address, uint8_t* ram, uint32_t at, const int* in, int* events, int* result) {
    using namespace wifi_scene_test;
    Scene s;
    const uint32_t bss = 0x02089C10;
    s.scripts = stack(ram, at + 0x4B4), s.link = stack(ram, at + 0x5D0), s.busy = get<int>(ram, at + 0x5CC);
    wifi_system_test::WifiSystem w{s, s.scripts};
    s.display.blend = get<uint16_t>(ram, bss + 0x50);
    const auto each = [&](auto&& visit) {
        for (unsigned i = 0; i < 2; ++i) {
            const uint32_t engine = bss + 0x70 * i;
            visit(engine, s.display.control[i]), visit(engine + 0x6C, s.display.brightness[i]), visit(engine + 0x1E, w.scroll[i]);
            for (unsigned j = 0; j < 4; ++j) visit(engine + 8 + 2 * j, w.layers[i][j]);
        }
        visit(at + 0x7F24, w.dark), visit(bss + 0x50, s.display.blend);
    };
    const auto read = [&](uint32_t from, auto& value) { value = get<std::decay_t<decltype(value)>>(ram, from); };
    each(read);
    wifi_system_test::Host host;
    host.frame = unsigned(in[0]), host.storage = wifi_system_test::WifiSystem::Storage(in[1]);
    host.clear = [&] {  // 0201FCA4: no layers, the affine ones at their own size
        for (unsigned i = 0; i < 2; ++i) {
            const uint32_t engine = bss + 0x70 * i;
            for (unsigned j = 0; j < 0x56; j += 2)
                if (j != 4 && j != 6 && j != 0x4E) put(ram, engine + j, uint16_t(j == 0x20 || j == 0x26 || j == 0x30 || j == 0x36 ? 256 : 0));
            put(ram, engine + 0x6C, uint16_t(0));
        }
        each(read);
    };
    if (!w.run(address, host, *result)) return -1;
    each([&](uint32_t to, auto value) { put(ram, to, value); });
    put(ram, at + 0x4B4, s.scripts), put(ram, at + 0x5D0, s.link), put(ram, at + 0x5CC, s.busy);
    if (host.root) put(ram, at + 0x650, host.root);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}

inline wifi_system_test::WifiMovie wifiFilm;
void filmBegin(int channels, unsigned sampleRate, unsigned videoRate, int on, unsigned* out) {
    wifiFilm.begin(unsigned(channels), sampleRate, videoRate, on != 0);
    const auto audio = wifiFilm.audio(sampleRate);
    const unsigned values[]{unsigned(wifiFilm.period(videoRate)), audio.timer, audio.words, audio.alarm, audio.pan[0], audio.pan[1]};
    std::copy(values, values + 6, out);
}
// `what`: 0 a frame, 1 and 2 the vertical blanks, 3 to 6 the fades, 7 before the film; `out` starts with the answer
int filmStep(int what, int on, int packet, int blocks, unsigned consumed, int* out, int* events) {
    auto& f = wifiFilm;
    wifi_system_test::Player player;
    player.packet = packet, player.blocks = blocks, player.used = consumed;
    int answer = 0;
    if (what == 0) answer = f.step(on != 0, player);
    if (what == 1) answer = f.blank();
    if (what == 2) answer = f.still();
    if (what == 3 || what == 4) f.darken(what == 3);
    if (what == 5 || what == 6) answer = f.lighten(what == 6);
    if (what == 7) f.enter();
    const auto& s = f.stream;
    const int values[]{answer, int(s.frames), int(s.blocksPerFrame), int(s.written), int(s.writeSample), int(s.capacity), s.playing, s.skipped, s.ended,
        f.displayOn, f.level, f.back, f.shown, f.brightness[0], f.brightness[1]};
    for (int value : values) *out++ = value;
    std::copy(player.events.begin(), player.events.end(), events);
    return int(player.events.size());
}
}
#endif
