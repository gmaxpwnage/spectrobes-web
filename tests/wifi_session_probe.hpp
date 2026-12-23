// The connection's scripts and downloads in the Wi-Fi scene (overlay 11).
#pragma once

#include "../game/wifi/wifi_session.hpp"
#include "wifi_scene_probe.hpp"

namespace wifi_session_test {
using spectrobes::WifiDownload;
using spectrobes::WifiSession;

struct Host : wifi_scene_test::Host {
    void heading(int text) { add({20, text}); }
    void freeFile() { add({70}); }
    void libraryError() { add({71}); }
    void clearCounter() { add({72}); }
    void showModel(bool on) { add({22, on}); }
    void quiet() { add({73}); }
    void music(int number) { add({59, number}); }
};
struct LinkHost {
    std::vector<int> events;
    std::vector<int> fits;  // The records with the wanted name
    int answer = 1, code = 0, left = 0, total = 0;
    void next() { events.push_back(1); }
    int error() { return code; }
    bool is(int entry) { return std::find(fits.begin(), fits.end(), entry) != fits.end(); }
    void take(int entry) { events.insert(events.end(), {2, entry}); }
    void allocate(uint32_t bytes) { events.insert(events.end(), {3, int(bytes)}); }
    bool get(uint32_t room, uint32_t size) {
        events.insert(events.end(), {4, int(room), int(size)});
        return answer;
    }
    bool getList() {
        events.push_back(5);
        return answer;
    }
    bool end() {
        events.push_back(6);
        return answer;
    }
    void progress(uint32_t& a, uint32_t& b) { a = uint32_t(left), b = uint32_t(total); }
};

inline void testWifiSession() {
    spectrobes::WifiScene scene;
    spectrobes::ScriptStack drawing;
    WifiSession session{scene, scene.scripts, drawing};
    Host host;
    int result = 0;
    scene.scripts.jump(0x020F4C3C);
    session.listOpen = 1;
    assert(session.run(0x0209F024, {}, host, result) && !result && scene.link.level == 2 && scene.link.levels[2].script == 0x020F4224);
    assert(session.run(0x0209F0B4, {}, host, result) && result == 1 && !session.listOpen);
    session.message = {0x100, 0xFFFFFFFF};
    session.run(0x020A2098, {}, host, result);
    assert(scene.selection == 1 && scene.scripts.level == 1);
    session.run(0x020A21F8, {}, host, result);
    assert(scene.sprites[spectrobes::WifiScene::prompt]);

    WifiDownload download;
    LinkHost link;
    download.count = 3, link.fits = {2}, download.size = 100;
    assert(download.run(WifiDownload::Step::choose, link) == 2 && download.entry == 2 && !download.failed);
    download.run(WifiDownload::Step::start, link);
    assert(link.events == (std::vector<int>{2, 2, 1, 3, 256, 4, 256, 100, 1}));
    link.fits.clear();
    assert(download.run(WifiDownload::Step::choose, link) == 1 && download.failed && download.entry == 3);
}
} // namespace wifi_session_test

#ifdef REFERENCE_TEST
extern "C" {
// `in`: keys, touched, the text's end (2), whether the link runs
int wifiSession(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, const int* in, int* events, int* result) {
    using namespace wifi_scene_test;
    Scene s;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) s.sprites[i] = get<uint32_t>(ram, at + 0x7BC8 + 4 * i);
    const uint32_t bss = 0x02089C10;
    s.display.control[0] = get<uint32_t>(ram, bss);
    s.language = get<uint32_t>(ram, save + 0x1C60), s.selection = get<uint16_t>(ram, at + 0x7DA0);
    s.scripts = stack(ram, at + 0x4B4), s.link = stack(ram, at + 0x5D0);
    ScriptStack drawing = stack(ram, at + 0x53C);
    wifi_session_test::WifiSession w{s, s.scripts, drawing};
    w.account = get<int>(ram, at + 0x69C), w.listOpen = get<int>(ram, at + 0x63D8), w.paid = get<int>(ram, at + 0x7BC4);
    for (unsigned i = 0; i < 4; ++i) w.layers[i] = get<uint16_t>(ram, bss + 8 + 2 * i);
    for (uint32_t line = get<uint32_t>(ram, at + 0x6E34);; line += 4) {
        w.message.push_back(get<uint32_t>(ram, line));
        if (w.message.back() == 0xFFFFFFFF) break;
    }
    wifi_session_test::Host host;
    host.end = {in[2], in[3]}, host.linkRuns = in[4];
    if (!w.run(address, {uint16_t(in[0]), in[1] != 0, 0, 0}, host, *result)) return -1;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) put(ram, at + 0x7BC8 + 4 * i, s.sprites[i]);
    put(ram, bss, s.display.control[0]), put(ram, at + 0x7DA0, s.selection), put(ram, at + 0x4B4, s.scripts), put(ram, at + 0x5D0, s.link);
    put(ram, at + 0x53C, drawing), put(ram, at + 0x69C, w.account), put(ram, at + 0x63D8, w.listOpen), put(ram, at + 0x7BC4, w.paid);
    for (unsigned i = 0; i < 4; ++i) put(ram, bss + 8 + 2 * i, w.layers[i]);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
// `state`: entry, count, failed, done, listSize, size, loaded, all; `in`: the record that fits, the answer, the error, and the progress
int wifiDownload(uint32_t step, int* state, const int* in, int* events, int* result) {
    wifi_session_test::WifiDownload d;
    d.entry = state[0], d.count = state[1], d.failed = state[2], d.done = state[3];
    d.listSize = uint32_t(state[4]), d.size = uint32_t(state[5]), d.loaded = uint32_t(state[6]), d.all = uint32_t(state[7]);
    wifi_session_test::LinkHost host;
    host.fits = {in[0]}, host.answer = in[1], host.code = in[2], host.left = in[3], host.total = in[4];
    *result = d.run(wifi_session_test::WifiDownload::Step(step), host);
    const int out[]{d.entry, d.count, d.failed, d.done, int(d.listSize), int(d.size), int(d.loaded), int(d.all)};
    std::copy(out, out + 8, state);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
}
#endif
