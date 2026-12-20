#pragma once

#include "../game/map/commands.hpp"
#include "message_probe.hpp"
#include <cassert>

namespace dialogue_test {
using namespace spectrobes::map;

struct Host : message_test::Host {
    bool pressed = false;
    std::vector<int> glyphs;
    bool confirm() { return pressed; }
    void drawGlyph(unsigned code, int x, int y) { glyphs.insert(glyphs.end(), {int(code), x, y}); }
};

// Types two glyphs around a line break in a mode 3 window, then waits for A.
inline void testTypewriter() {
    uint8_t widths[16]{}, offsets[16]{};
    widths[10] = 5;
    offsets[10] = 1;
    widths[11] = 3;
    const uint16_t codes[] = {10, 0xFFFE, 11, 0xFFFF};
    const uint8_t script[8] = {0, 0, 0, 0, 0, 0, 0, 0};

    FieldCommands vm;
    vm.data.assign(script, script + 8);
    vm.font.first = {widths, 16};
    vm.font.firstOffsets = {offsets, 16};
    vm.window.set(3, 0x01020000, true);
    vm.text.x = int(vm.window.textX);
    vm.dialogue = EventScripts::Line{0, {reinterpret_cast<const uint8_t*>(codes), 6},
                                     {reinterpret_cast<const uint8_t*>(codes), 8}};
    vm.phase = 4;
    Save save;
    Field field;
    Player player;
    CameraRig camera;
    Host host;
    auto tick = [&] { return vm.tick(save, field, player, camera, host); };
    const int left = int(vm.window.textX);

    assert(tick() == FieldCommands::Result::waiting && vm.phase == 10);
    assert((host.glyphs == std::vector<int>{10, left + 1, 0}) && vm.text.x == left + 7);
    assert(vm.remaining == 2 && vm.text.delay == 2);
    tick();
    tick();
    // The break waits six frames longer than a glyph.
    tick();
    assert(vm.text.x == left && vm.text.y == 16 && vm.text.delay == 7 && vm.remaining == 4);
    for (int i = 0; i < 8; ++i) tick();
    assert(host.glyphs.size() == 6 && host.glyphs[5] == 16 && vm.text.x == left + 4);
    for (int i = 0; i < 3; ++i) tick();
    assert(vm.phase == 11 && vm.text.ended && vm.dialogue.has_value());
    // Release the text and count down for 26 frames before waiting for A.
    tick();
    assert(vm.phase == 13 && !vm.dialogue && vm.remaining == 24);
    for (int i = 0; i < 25; ++i) tick();
    assert(vm.phase == 14);
    tick();
    assert(vm.phase == 15);
    tick();
    assert(vm.phase == 15);
    host.pressed = true;
    tick();
    assert(vm.phase == 16 && !vm.text.ended);
    tick();
    assert(vm.phase == 19);
    host.pressed = false;
    assert(tick() == FieldCommands::Result::invalid && vm.word == 2 && vm.phase == 0);
}

// Two slots, filled in order and freed by command 26. Fades blend with white.
inline void testPortraits() {
    assert(fadeColor(0x7FFF, 0) == 0x7FFF && fadeColor(0x8000, 255) == 0);
    assert(fadeColor(0x001F, 136) == (31 | 14 << 5 | 14 << 10));
    assert(fadeColor(0x1234, 255) == 0x1234);

    Portraits portraits;
    message_test::Host host;
    assert(portraits.vacant() == 0);
    assert(portraits.assign(3, 2, true, true, host));
    assert(!portraits.assign(3, 0, false, false, host));
    assert(portraits.assign(5, 0, false, false, host));
    assert(portraits.find(3) == 0 && portraits.find(5) == 1 && portraits.vacant() < 0);
    const auto& first = portraits.slots[0];
    assert(first.flipped && first.expression == 2 && first.x == -64 * 4096 && first.y == 128 * 4096);
    portraits.slots[1].talk = 2;
    portraits.setTalking(1, true);
    portraits.setTalking(0, true);
    assert(!portraits.slots[1].talking && first.talking);
    portraits.release(0, host);
    assert(portraits.vacant() == 0 && !first.image && !first.sprite && !first.talking);
}

// The fossil list fills from the front and refuses a 100th record.
inline void testFossils() {
    for (unsigned filled : {0u, 1u, 6u, 7u, 50u, 97u, 98u}) {
        Save save;
        for (unsigned i = 0; i < filled; ++i) save.fossils[i] = {uint16_t(i + 1), 0, 0};
        assert(save.addFossil({500, 0, 5}));
        assert(save.fossils[filled].id == 500 && save.fossils[filled].flags == 5);
        for (unsigned i = filled + 1; i < 99; ++i) assert(save.fossils[i].blank());
    }
    Save full;
    for (auto& fossil : full.fossils) fossil = {1, 0, 0};
    assert(!full.addFossil({2, 0, 0}));
}

// Command 46 places the player at a fixed arrival, or keeps the current
// position and heading for arrivals without one, and reloads the field.
inline void testWarp() {
    const auto run = [](uint32_t operand, Save& save, Field& field) {
        const uint8_t script[8] = {46, 0, 9, 0, uint8_t(operand), uint8_t(operand >> 8),
                                   uint8_t(operand >> 16), uint8_t(operand >> 24)};
        FieldCommands vm;
        vm.data.assign(script, script + 8);
        Player player;
        CameraRig camera;
        Host host;
        assert(vm.tick(save, field, player, camera, host) == FieldCommands::Result::exit);
    };
    Save save;
    Field field;
    field.position = {1, 2, 3};
    field.heading = 77;
    run(0x01F40000, save, field);
    assert(field.request == Exit::reload && save.mapId == 500 && save.transferDelay == 9);
    assert(save.location.flags == 256 && save.location.heading == keypadHeading(2));
    assert(save.location.position.x == 74137 && save.location.position.z == -226099);
    save.mapId = 3;
    run(0xFFFF000A, save, field);
    assert(save.mapId == 3 && save.location.flags == 13312 && save.location.heading == 77);
    assert(save.location.position.x == 1 && save.location.position.z == 3);
    assert(keypadHeading(8) == 0x7FF8 && keypadHeading(6) == 0x3FFC && keypadHeading(10) == 0);
}

} // namespace dialogue_test
