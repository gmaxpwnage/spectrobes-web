// The screens of the Wi-Fi scene (overlay 11).
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/wifi/wifi_scene.hpp"

namespace wifi_scene_test {
using Scene = spectrobes::WifiScene;
using spectrobes::ScriptStack;

struct Host {
    std::vector<int> events;
    std::array<int, 2> end{};
    bool linkRuns = false;
    uint32_t next = 0x100;
    void add(std::initializer_list<int> values) { events.insert(events.end(), values); }
    void file(int number, int layer) { add({1, number, layer}); }
    uint32_t addSprite(int screen, int x, int y, uint32_t look) {
        add({2, screen, x, y, int(look)});
        return next++;
    }
    void removeSprite(uint32_t sprite) { add({3, int(sprite)}); }
    void drawSprite(uint32_t sprite, int screen, int x, int y, uint32_t look) { add({4, int(sprite), screen, x, y, int(look)}); }
    void text(int screen, int text, bool subject) { add({5, screen, text, subject}); }
    void answers(int screen, int line) { add({6, screen, line}); }
    void clearText(int screen) { add({7, screen}); }
    std::array<int, 2> textEnd(int text) {
        add({8, text});
        return end;
    }
    void sound(int number) { add({9, number}); }
    bool runLink() {
        add({10});
        return linkRuns;
    }
    void clearRow() { add({11}); }
    void clearError() { add({12}); }
    void shownCode(int code) { add({13, code}); }
};

inline void testWifiScene() {
    Scene scene;
    Host host;
    int result = 0;
    scene.scripts.jump(0x020F411C);
    assert(scene.run(0x0209958C, {}, host, result) && scene.selection == 1 && scene.sprites[Scene::cursor] && scene.scripts.levels[0].step == 1);
    Scene::Input input;
    input.touched = true, input.x = 150, input.y = 80;
    assert(scene.run(0x020991D0, input, host, result) && result == 0 && !scene.selection);
    assert(scene.run(0x020991D0, input, host, result) && result == 2 && !scene.sprites[Scene::cursor]);
    // No: the text is put away after this script.
    assert(scene.scripts.level == 1 && scene.scripts.levels[0].script == 0x020F4A7C && scene.scripts.levels[1].step == 2);
    assert(!scene.run(0x02000000, input, host, result));
    spectrobes::WifiWatch watch;
    watch.report(-20108, 2, scene.scripts, host);
    assert(watch.failed && watch.message == 2 && scene.scripts.level == 10 && scene.scripts.levels[4].script == spectrobes::WifiWatch::menuScript);
}
} // namespace wifi_scene_test

#ifdef REFERENCE_TEST
namespace wifi_scene_test {
template<class T> T get(const uint8_t* ram, uint32_t at) { T value; std::memcpy(&value, ram + (at - 0x02000000), sizeof value); return value; }
template<class T> void put(uint8_t* ram, uint32_t at, T value) { std::memcpy(ram + (at - 0x02000000), &value, sizeof value); }
inline ScriptStack stack(const uint8_t* ram, uint32_t at) {
    ScriptStack s;
    for (auto& level : s.levels) level = {get<uint32_t>(ram, at), get<uint16_t>(ram, at + 4)}, at += 8;
    s.level = get<uint16_t>(ram, at), s.shownLevel = get<uint16_t>(ram, at + 2), s.shownStep = get<uint16_t>(ram, at + 4);
    s.moved = get<uint32_t>(ram, at + 12);
    return s;
}
inline void put(uint8_t* ram, uint32_t at, const ScriptStack& s) {
    for (const auto& level : s.levels) put(ram, at, level.script), put(ram, at + 4, level.step), at += 8;
    put(ram, at, s.level), put(ram, at + 2, s.shownLevel), put(ram, at + 4, s.shownStep), put(ram, at + 12, uint32_t(s.moved));
}
}
extern "C" {
// Runs a callback on the memory of the original. `in`: keys, touched, x, y, the text's end (2) and whether the link runs
int wifiScene(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, const int* in, int* events, int* result) {
    using namespace wifi_scene_test;
    Scene s;
    const uint32_t bss = 0x02089C10;
    s.display.control = {get<uint32_t>(ram, bss), get<uint32_t>(ram, bss + 0x70)};
    s.display.brightness = {get<uint16_t>(ram, bss + 0x6C), get<uint16_t>(ram, bss + 0xDC)};
    s.display.blend = get<uint16_t>(ram, bss + 0x50), s.display.blendLevels = get<uint16_t>(ram, bss + 0x52), s.display.lowestLayer = get<uint16_t>(ram, bss + 8);
    for (unsigned i = 0; i < Scene::spriteCount; ++i) s.sprites[i] = get<uint32_t>(ram, at + 0x7BC8 + 4 * i);
    s.selection = get<uint16_t>(ram, at + 0x7DA0), s.pulse = get<uint32_t>(ram, at + 0x7DAC), s.fade = get<int16_t>(ram, at + 0x7DC4);
    s.busy = get<int>(ram, at + 0x5CC), s.row = get<uint16_t>(ram, at + 0x6E3C), s.startMode = get<int>(ram, 0x02089BC8);
    s.language = get<uint32_t>(ram, save + 0x1C60), s.strength = get<uint32_t>(ram, at + 0x680);
    s.scripts = stack(ram, at + 0x4B4), s.link = stack(ram, at + 0x5D0);
    Host host;
    host.end = {in[4], in[5]}, host.linkRuns = in[6];
    if (!s.run(address, {uint16_t(in[0]), in[1] != 0, in[2], in[3]}, host, *result)) return -1;
    for (int i = 0; i < 2; ++i) put(ram, bss + 0x70 * i, s.display.control[i]), put(ram, bss + 0x6C + 0x70 * i, s.display.brightness[i]);
    put(ram, bss + 0x50, s.display.blend), put(ram, bss + 0x52, s.display.blendLevels), put(ram, bss + 8, s.display.lowestLayer);
    for (unsigned i = 0; i < Scene::spriteCount; ++i) put(ram, at + 0x7BC8 + 4 * i, s.sprites[i]);
    put(ram, at + 0x7DA0, s.selection), put(ram, at + 0x7DAC, s.pulse), put(ram, at + 0x7DC4, s.fade), put(ram, at + 0x5CC, s.busy), put(ram, at + 0x6E3C, s.row);
    put(ram, at + 0x4B4, s.scripts), put(ram, at + 0x5D0, s.link);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
int wifiReport(int code, uint32_t kind, uint8_t* ram, uint32_t at, int* events, int* out) {
    using namespace wifi_scene_test;
    ScriptStack scripts = stack(ram, at + 0x4B4);
    spectrobes::WifiWatch watch;
    Host host;
    watch.report(code, kind, scripts, host);
    put(ram, at + 0x4B4, scripts);
    out[0] = watch.failed, out[1] = watch.detail, out[2] = int(watch.kind), out[3] = int(watch.message), out[4] = scripts.overflow;
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
int wifiReports(int state, int error) { return spectrobes::WifiWatch::reports(state, error != 0); }
int wifiSignal(unsigned above, unsigned below, unsigned strength, unsigned now, unsigned language, int* events) {
    using namespace wifi_scene_test;
    Scene s;
    s.sprites[Scene::signal] = above, s.sprites[Scene::signalBelow] = below, s.strength = strength, s.language = language;
    Host host;
    s.watchSignal(now, host);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
}
#endif
