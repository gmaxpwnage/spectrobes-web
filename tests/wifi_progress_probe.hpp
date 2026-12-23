// The transfers of the Wi-Fi scene (overlay 11).
#pragma once

#include "../game/wifi/wifi_progress.hpp"
#include "wifi_scene_probe.hpp"

namespace wifi_progress_test {
using Progress = spectrobes::WifiProgress;
using spectrobes::WifiRecord;

struct Host : wifi_scene_test::Host {
    int code = 0, kindOfError = 0, size = 0, kind = 0;
    uint32_t sent = 0, all = 0;
    bool full = false;
    void heading(int text) { add({20, text}); }
    void libraryError(int32_t& to, uint32_t& toKind) { to = code, toKind = uint32_t(kindOfError); }
    int fileSize() { return size; }
    int fileKind() { return kind; }
    void uploaded(uint32_t& a, uint32_t& b) { a = sent, b = all; }
    void moveModel() { add({21}); }
    void drawModel(bool on) { add({22, on}); }
    void swapPalettes() { add({23}); }
    void blank() { add({24}); }
    void takeFile() { add({25}); }
    bool takeRecords() {
        add({26});
        return full;
    }
};

inline void testWifiProgress() {
    spectrobes::WifiScene scene;
    Progress progress{scene};
    Host host;
    int result = -1;
    scene.scripts.jump(0x020F4000);
    assert(progress.run(0x0209CC94, {}, host, result) && result == 2 && scene.sprites[49] && scene.sprites[58] && scene.sprites[61]);
    assert(progress.counter[6] == 0x340 && !progress.counter[5]);
    progress.count(1203, 45000);
    const std::array<uint16_t, 16> expected{0, 0, 0, 0x341, 0x342, 0x340, 0x343, 0x34A, 0x34B, 0x344, 0x345, 0x340, 0x340, 0x340, 0, 0};
    assert(progress.counter == expected);
    host.events.clear();
    progress.bar(47, 100, spectrobes::WifiScene::above, host);
    assert(host.events.size() == 66 && host.events[4] == 255 && host.events[28] == 132 && host.events[63] == 88 + 32 && host.events[65] == 0x020F46C8);
    // A lost connection
    progress.listFailed = 1, host.code = -20110, host.kindOfError = 2;
    assert(progress.run(0x0209ECEC, {}, host, result) && progress.message.value == 3 && scene.scripts.level == 8);
    std::array<uint8_t, 256> bytes{};
    bytes[21] = 3, bytes[38] = 0x12, bytes[39] = 0x34, bytes[230] = 9;
    const WifiRecord record = WifiRecord::read(bytes.data());
    assert(record.kind == 3 && record.title[0] == 0x1234 && record.title[16] == 0xFFFF && record.cost == 9);
}
} // namespace wifi_progress_test

#ifdef REFERENCE_TEST
extern "C" {
// `state`: failed, detail, step, kind, given, listFailed, transferred, received, size, outcome, own message and message.
// `in`: keys, whether the link runs, the library's code and kind, the file's size and kind, sent, all, and whether the album is full
int wifiProgress(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, const int* in, int* state, uint16_t* counter, int* events, int* result) {
    using namespace wifi_scene_test;
    Scene s;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) s.sprites[i] = get<uint32_t>(ram, at + 0x7BC8 + 4 * i);
    s.selection = get<uint16_t>(ram, at + 0x7DA0), s.pulse = get<uint32_t>(ram, at + 0x7DAC), s.language = get<uint32_t>(ram, save + 0x1C60);
    s.scripts = stack(ram, at + 0x4B4), s.link = stack(ram, at + 0x5D0);
    wifi_progress_test::Progress p{s};
    p.drawing = stack(ram, at + 0x53C);
    p.failed = state[0], p.detail = state[1], p.failedStep = uint8_t(state[2]), p.kind = uint32_t(state[3]), p.given = uint32_t(state[4]);
    p.listFailed = state[5], p.transferred = uint32_t(state[6]), p.received = uint32_t(state[7]), p.size = uint32_t(state[8]), p.outcome = state[9];
    p.message = {state[10] != 0, uint32_t(state[11])};
    std::copy_n(counter, 16, p.counter.begin());
    wifi_progress_test::Host host;
    host.linkRuns = in[1], host.code = in[2], host.kindOfError = in[3], host.size = in[4], host.kind = in[5];
    host.sent = uint32_t(in[6]), host.all = uint32_t(in[7]), host.full = in[8];
    if (!p.run(address, {uint16_t(in[0]), false, 0, 0}, host, *result)) return -1;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) put(ram, at + 0x7BC8 + 4 * i, s.sprites[i]);
    put(ram, at + 0x7DA0, s.selection), put(ram, at + 0x7DAC, s.pulse);
    put(ram, at + 0x4B4, s.scripts), put(ram, at + 0x5D0, s.link), put(ram, at + 0x53C, p.drawing);
    std::copy(p.counter.begin(), p.counter.end(), counter);
    state[0] = p.failed, state[1] = p.detail, state[3] = int(p.kind), state[4] = int(p.given), state[10] = p.message.own, state[11] = int(p.message.value);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
void wifiRecord(const uint8_t* from, uint8_t* to) {
    const auto r = spectrobes::WifiRecord::read(from);
    to[0] = r.number;
    std::copy(r.name.begin(), r.name.end(), to + 1);
    to[22] = r.kind;
    std::copy(r.from.begin(), r.from.end(), to + 23), std::copy(r.to.begin(), r.to.end(), to + 29), std::copy(r.extra.begin(), r.extra.end(), to + 36);
    std::memcpy(to + 40, r.title.data(), 34), std::memcpy(to + 106, r.text.data(), 162);
    to[268] = r.cost;
}
}
#endif
