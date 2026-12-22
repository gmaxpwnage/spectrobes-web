#pragma once

#include <array>
#include <cassert>
#include <cstdint>
#include <vector>
#include "../game/battle/team_list.hpp"

namespace team_list_test {
using namespace spectrobes::team_list;

inline void testTeamList() {
    std::array<Record, 7> pool{};
    for (unsigned i = 0; i < 7; ++i) pool[i][28] = uint8_t(10 + i), pool[i][0] = uint8_t(i);
    List list;
    for (unsigned i = 0; i < 7; ++i) list.entries[i] = i;
    Sprite sprite;
    sprite.field30 = 77;
    std::vector<int> events;
    Host host{[&](unsigned sound) { events.push_back(int(sound)); },
              [&](int32_t, uint16_t a, uint16_t, uint32_t) { events.push_back(100 + a); },
              [&](unsigned frame) { events.push_back(300 + int(frame)); },
              [&](int page) { events.push_back(400 + page); },
              [&] { events.push_back(500); }};
    // The box of place 0 runs from (8, 9) to (40, 41), edges included.
    assert(placeAt(8, 9, 0) == 0 && placeAt(40, 41, 0) == 0 && placeAt(41, 41, 0) == -1);
    assert(placeAt(60, 30, 1) == 6 && placeAt(10, 10, 1) == -1);
    // A tap on place 1 picks it and shows its record.
    frame(list, sprite, {4, 50, 20}, pool, host);
    assert(list.flags == 1 && list.picked == 1 && list.shown == 1 && sprite.field10 == 77);
    assert((events == std::vector<int>{1, 101}) && sprite.shownNumber == 11);
    // Dragged over place 3, then let go: the records swap.
    frame(list, sprite, {0, 130, 40}, pool, host);
    assert(list.flags == 3 && list.over == 3 && list.overMark == 1 && sprite.x == 130 << 16);
    frame(list, sprite, {8, 130, 40}, pool, host);
    assert(list.flags == 0 && pool[1][28] == 13 && pool[3][28] == 11 && events.back() == 101 + 2);
    // The second page hands the sprite over.
    list.page = 2;
    frame(list, sprite, {4, 50, 20}, pool, host);
    assert(sprite.callback == 0x020D432C && sprite.field10 == 0);
    // The button hands over to the fade, which builds page 1 after 20 frames and brightens it.
    Switch toggle;
    button(list, toggle, 0, host);
    assert(toggle.callback == 0x020D4524);
    uint16_t brightness = 0;
    startSwitch(list, toggle);
    list.fade = 0;
    for (int i = 0; i < 19; ++i) fadeOut(list, toggle, brightness, host);
    assert(brightness == uint16_t((19u * 0xCCCCC) >> 16) && toggle.page == 0);
    fadeOut(list, toggle, brightness, host);
    assert(toggle.page == 1 && list.next == 1 && list.cursor == 6 && brightness == 256 && events.back() == 401);
    for (int i = 0; i < 20; ++i) fadeIn(list, toggle, brightness, host);
    assert(brightness == 0 && list.page == 1 && toggle.callback == 0x020D440C);
}
} // namespace team_list_test

#ifdef REFERENCE_TEST
namespace team_list_test {
// The list as 26 values: flags, page, touch x and y, picked, its mark, the
// place under the pen (x, y, index, mark), the cursor twice, the seven
// entries, the record on show, the icons' value, then +4, +6, +28, +40 and
// the fade at +0x34.
constexpr unsigned listCount = 26;

inline std::array<int16_t*, 16> listHalves(List& list) {
    return {&list.flags, &list.page, &list.touchX, &list.touchY, &list.picked, &list.pickedMark, &list.overX,
            &list.overY, &list.over, &list.overMark, &list.cursor, &list.cursorShown, &list.next, &list.field6,
            &list.field28, &list.field40};
}

inline void readList(List& list, const int* v) {
    auto halves = listHalves(list);
    for (unsigned i = 0; i < 12; ++i) *halves[i] = int16_t(v[i]);
    for (unsigned i = 0; i < 7; ++i) list.entries[i] = unsigned(v[12 + i]);
    list.shown = unsigned(v[19]), list.icons = uint32_t(v[20]);
    for (unsigned i = 0; i < 4; ++i) *halves[12 + i] = int16_t(v[21 + i]);
    list.fade = v[25];
}

inline void writeList(List& list, int* v) {
    auto halves = listHalves(list);
    for (unsigned i = 0; i < 12; ++i) v[i] = *halves[i];
    for (unsigned i = 0; i < 7; ++i) v[12 + i] = int(list.entries[i]);
    v[19] = int(list.shown), v[20] = int(list.icons);
    for (unsigned i = 0; i < 4; ++i) v[21 + i] = *halves[12 + i];
    v[25] = list.fade;
}

// Events: sounds, 200 and the icon's four arguments, 210 to 213 and a page
// for 020D49D4, 020D4A80, 020D4B6C and 020D46F4, 220 the window.
inline Host recordingHost(int* events, int& count) {
    return Host{[events, &count](unsigned sound) { events[count++] = int(sound); },
                [events, &count](int32_t sprite30, uint16_t a, uint16_t b, uint32_t icons) {
                    events[count++] = 200, events[count++] = sprite30, events[count++] = a, events[count++] = b;
                    events[count++] = int(icons);
                },
                [events, &count](unsigned frame) { events[count++] = 211, events[count++] = int(frame); },
                [events, &count](int page) {
                    for (int code = 210; code <= 213; ++code) events[count++] = code, events[count++] = page;
                },
                [events, &count] { events[count++] = 220; }};
}
} // namespace team_list_test

// One frame of the list (020D40DC); the sprite as 6 values: callback,
// +0x10, x, y, +0x30 and the number on show.
extern "C" int teamListRun(int* listValues, int* spriteValues, int penFlags, int penX, int penY, uint8_t* pool,
                           int* events) {
    using namespace spectrobes::team_list;
    List list;
    team_list_test::readList(list, listValues);
    Sprite sprite;
    sprite.callback = uint32_t(spriteValues[0]), sprite.field10 = spriteValues[1];
    sprite.x = spriteValues[2], sprite.y = spriteValues[3], sprite.field30 = spriteValues[4];
    sprite.shownNumber = uint16_t(spriteValues[5]);
    std::array<Record, 7> records{};
    for (unsigned i = 0; i < 7; ++i)
        for (unsigned b = 0; b < 64; ++b) records[i][b] = pool[64 * i + b];
    int count = 0;
    const Host host = team_list_test::recordingHost(events, count);
    frame(list, sprite, {uint16_t(penFlags), int16_t(penX), int16_t(penY)}, records, host);
    team_list_test::writeList(list, listValues);
    const int values[6] = {int(sprite.callback), sprite.field10, sprite.x, sprite.y, sprite.field30, sprite.shownNumber};
    for (unsigned i = 0; i < 6; ++i) spriteValues[i] = values[i];
    for (unsigned i = 0; i < 7; ++i)
        for (unsigned b = 0; b < 64; ++b) pool[64 * i + b] = records[i][b];
    return count;
}

// The page switch: operation 0 the button of page 0 (020D4498), 1 that of
// page 1 (020D440C), 2 the fade out (020D4524), 3 the fade in (020D45EC),
// 4 the start (020D46BC). The switch as callback, counter and page.
extern "C" int teamSwitchRun(int* listValues, int* switchValues, int operation, int* brightness, int* events) {
    using namespace spectrobes::team_list;
    List list;
    team_list_test::readList(list, listValues);
    Switch sprite;
    sprite.callback = uint32_t(switchValues[0]), sprite.counter = uint8_t(switchValues[1]);
    sprite.page = uint8_t(switchValues[2]);
    uint16_t shade = uint16_t(*brightness);
    int count = 0;
    const Host host = team_list_test::recordingHost(events, count);
    switch (operation) {
    case 0: button(list, sprite, 0, host); break;
    case 1: button(list, sprite, 1, host); break;
    case 2: fadeOut(list, sprite, shade, host); break;
    case 3: fadeIn(list, sprite, shade, host); break;
    default: startSwitch(list, sprite); break;
    }
    team_list_test::writeList(list, listValues);
    switchValues[0] = int(sprite.callback), switchValues[1] = sprite.counter, switchValues[2] = sprite.page;
    *brightness = shade;
    return count;
}
#endif
