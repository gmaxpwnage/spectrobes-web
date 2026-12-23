// The lists and menus of the Wi-Fi scene (overlay 11).
#pragma once

#include "../game/wifi/wifi_lists.hpp"
#include "wifi_scene_probe.hpp"

namespace wifi_lists_test {
using Lists = spectrobes::WifiLists;
using spectrobes::WifiBonus;

struct Host : wifi_scene_test::Host {
    void begin() { add({32, 0}); }
    void end() { add({33, 0}); }
    void printRow(unsigned i, bool open) { add({34, open ? 2 : 8, 31, 0, int(0x6E68 + 0x110 * i), 0, int(20 * i + 1)}); }
    void printChosen(unsigned i) { add({32, 1, 31, 1, int(0x6EAA + 0x110 * i), 0, 0, 31, 1, int(0x6E68 + 0x110 * i), 1, 65, 33, 1}); }
    void printCourse(unsigned course, int line) { add({31, 0, int(1000000 + course), 1, 40 * line + 20}); }
    void heading(int text) { add({20, text}); }
    void codeHeading(int text) { add({35, text}); }
    void power() { add({36}); }
};

inline void testWifiLists() {
    spectrobes::WifiScene scene;
    Lists lists{scene};
    Host host;
    int result = 0;
    scene.scripts.jump(0x020F4000);
    lists.count = 3, lists.points = 20;
    lists.records[1].cost = 20, lists.records[2].cost = 25;
    assert(lists.run(0x0209D79C, {}, false, host, result) && result == 2 && scene.sprites[Lists::rowCursor] && !scene.sprites[Lists::prices + 1]);
    spectrobes::WifiScene::Input input;
    input.touched = true, input.x = 100, input.y = 80;
    lists.run(0x0209D2D8, input, false, host, result);
    assert(scene.row == 2 && scene.scripts.level == 0);
    lists.run(0x0209D2D8, input, false, host, result);  // Too dear
    assert(scene.sprites[Lists::rowCursor] && scene.scripts.level == 0);
    input = {0x40, false, 0, 0};
    lists.run(0x0209D2D8, input, false, host, result);
    input.keys = 1;
    lists.run(0x0209D2D8, input, false, host, result);
    assert(scene.row == 1 && !scene.sprites[Lists::rowCursor] && scene.scripts.level == 1);
    lists.paid = 1;
    lists.run(0x0209BA30, {}, false, host, result);
    assert(!lists.points);

    const auto code = Lists::playerCode("ABCDE0123456789");
    assert(code[0] == 33 && code[5] == 13 && code[6] == 16 && code[11] == 13 && code[16] == 25 && code[17] == 0xFFFF);
    const auto friday = WifiBonus::lastFriday({8, 3, 1, 6});
    assert(friday.month == 2 && friday.day == 29 && friday.weekday == 5);
    WifiBonus bonus;
    bonus.points = 85, bonus.extra = 1;
    bonus.visit({9, 1, 1, 4}, scene.scripts);
    assert(bonus.last.year == 8 && bonus.last.day == 26);
    bonus.award();
    assert(bonus.points == 99 && bonus.shownGain == 14 && !bonus.extra);
}
} // namespace wifi_lists_test

#ifdef REFERENCE_TEST
extern "C" {
// `in`: keys, touched, x, y, held
int wifiLists(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, const int* in, int* events, int* result) {
    using namespace wifi_scene_test;
    Scene s;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) s.sprites[i] = get<uint32_t>(ram, at + 0x7BC8 + 4 * i);
    s.selection = get<uint16_t>(ram, at + 0x7DA0), s.language = get<uint32_t>(ram, save + 0x1C60), s.row = get<uint16_t>(ram, at + 0x6E3C);
    s.scripts = stack(ram, at + 0x4B4);
    wifi_lists_test::Lists l{s};
    l.count = get<uint16_t>(ram, at + 0x6E3E), l.points = get<uint16_t>(ram, save + 0x1C04), l.chosen = get<int>(ram, save + 0x1C1C);
    l.wanted = get<uint16_t>(ram, at + 0x7DA2), l.idle = get<uint16_t>(ram, at + 0x7DA4), l.shownPicture = get<uint16_t>(ram, at + 0x7DA6);
    l.paid = get<int>(ram, at + 0x7BC4);
    for (unsigned i = 0; i < l.records.size(); ++i) {
        l.records[i].kind = get<uint8_t>(ram, at + 0x6E56 + 0x110 * i), l.records[i].cost = get<uint8_t>(ram, at + 0x6F4C + 0x110 * i);
    }
    for (unsigned i = 0; i < 7; ++i) l.levels[i] = get<uint8_t>(ram, save + 0x1B7D + i), l.scores[i] = get<uint32_t>(ram, save + 0x1B84 + 4 * i);
    wifi_lists_test::Host host;
    if (!l.run(address, {uint16_t(in[0]), in[1] != 0, in[2], in[3]}, in[4], host, *result)) return -1;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) put(ram, at + 0x7BC8 + 4 * i, s.sprites[i]);
    put(ram, at + 0x7DA0, s.selection), put(ram, at + 0x7DA2, l.wanted), put(ram, at + 0x7DA4, l.idle), put(ram, at + 0x7DA6, l.shownPicture);
    put(ram, at + 0x6E3C, s.row), put(ram, save + 0x1C04, l.points), put(ram, save + 0x1C1C, l.chosen), put(ram, at + 0x4B4, s.scripts);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
void wifiCode(const char* characters, uint16_t* out) {
    const auto code = spectrobes::WifiLists::playerCode(characters);
    std::copy(code.begin(), code.end(), out);
}
// `state`: the last date (4), extra, points, and the shown numbers
void wifiBonus(const uint32_t* today, uint32_t* state, uint8_t* ram, uint32_t at, int award) {
    using namespace wifi_scene_test;
    spectrobes::WifiBonus b;
    b.last = {state[0], state[1], state[2], state[3]}, b.extra = state[4], b.points = uint16_t(state[5]);
    ScriptStack scripts = stack(ram, at + 0x4B4);
    if (award) b.award(), scripts.next();
    else b.visit({today[0], today[1], today[2], today[3]}, scripts);
    put(ram, at + 0x4B4, scripts);
    state[0] = b.last.year, state[1] = b.last.month, state[2] = b.last.day, state[3] = b.last.weekday, state[4] = b.extra, state[5] = b.points;
    state[6] = b.shownGain, state[7] = b.shownPoints;
}
}
#endif
