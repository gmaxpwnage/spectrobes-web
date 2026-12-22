// The controls on the lower screen of a battle (overlay 4).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/battle/controls.hpp"

namespace controls_test {
using spectrobes::battle::ControlDisplay;

inline void testControls() {
    ControlDisplay c;
    const auto word = [](uint32_t at) { return at; };
    const auto level = [] { return 2; };
    ControlDisplay::Sprite s;
    c.available = ControlDisplay::shows(2), c.flags = 1;
    c.run(0x020A91D8, s, word, level);
    assert(s.x == 0 && !s.script);
    c.mode = 1;
    c.run(0x020A91D8, s, word, level);
    assert(s.x == ControlDisplay::aside && s.script == 0x020C443C);
    c.weapon = 3;
    c.run(0x020A94E4, s, word, level);
    assert(s.words[0] == 3 && s.script == ControlDisplay::weapons + 12);
    ControlDisplay::Window w;
    w.size = 64, c.icons[1] = 5, c.available = 0x30;
    assert(c.run(0x020A858C, w) && w.cell == 11 * 64);
    c.charge = 7 << 16;
    c.run(0x020A8734, w);
    assert(w.cell == 7 * 64);
    ControlDisplay::Digits digits{};
    s = {};
    ControlDisplay::raise(s, digits, 0x100, 7);
    assert(digits[3] == 0xFFFF && digits[6] == 0xFFFF && digits[9] == 7 && s.x == -8 * 65536);
    ControlDisplay::rise(s);
    assert(s.y == -2 * 65536 && int32_t(s.field20) == -122880);
}
} // namespace controls_test

#ifdef REFERENCE_TEST
extern "C" {
int controlLayout(int* out) {
    using C = controls_test::ControlDisplay;
    int* p = out;
    const auto add = [&](const C::Placement& w) { *p++ = 0, *p++ = int(w.what), *p++ = w.x, *p++ = w.y; };
    for (const auto& w : C::layout) add(w);
    add(C::escape), add(C::signal);
    for (const auto& w : C::strips) *p++ = 1, *p++ = int(w.what), *p++ = w.file, *p++ = w.row;
    return int(p - out);
}
// The object at `at` in a copy of the original's memory. Whether the address is known
int controlDisplay(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, uint32_t scene, uint32_t units, int signal) {
    using C = controls_test::ControlDisplay;
    const auto read = [&](uint32_t from, auto& value) { std::memcpy(&value, ram + (from - 0x02000000), sizeof value); };
    const auto word = [&](uint32_t from) { uint32_t v; read(from, v); return v; };
    C c;
    uint16_t own = 0;
    read(save + 0x10CC, own);
    const uint32_t side = save + 0x990 + 888 * own;
    c.side = uint8_t(own);
    read(side + 0x318, c.charge), read(side + 0x31C, c.reserve), read(side + 0x324, c.available), read(side + 0x32A, c.lock), read(side + 0x32C, c.mode);
    read(side + 0x332, c.weapon), read(side + 0x364, c.heldSelect), read(scene + 0x11C8C, c.flags), read(save + 0x10DE, c.combo), read(save + 0x10A8, c.course);
    read(save + 0x1B71, c.layer);
    for (unsigned i = 0; i < 6; ++i) read(word(side + 0x33C) + 16 * i + 2, c.icons[i]);
    for (unsigned i = 0; i < 3; ++i) {
        const uint32_t unit = units + 0x46C * (3 * own + i), definition = word(unit + 8);
        read(unit + 0x64, c.fighters[i].health), read(unit + 0x80, c.fighters[i].ailments);
        if ((c.fighters[i].present = definition != 0)) read(word(definition + 4) + 15, c.fighters[i].price);
    }
    C::Window w;
    C::Sprite s;
    static_assert(sizeof w == 0x44 && sizeof s == 0x4C);
    read(at, w);
    const auto put = [&](const auto& value) { std::memcpy(ram + (at - 0x02000000), &value, sizeof value); };
    if (c.run(address, w)) return put(w), 1;
    read(at, s);
    if (c.run(address, s, word, [&] { return signal; })) return put(s), 1;
    if (address == 0x020A8798 || address == 0x020A8928) return C::rise(s), put(s), 1;
    if (address == 0x020A87EC || address == 0x020A897C) {
        C::Digits digits;
        read(C::digitPictures[address == 0x020A897C], digits);
        C::raise(s, digits, at + 0x38, s.data);
        put(s);
        std::memcpy(ram + (at + 0x38 - 0x02000000), digits.data(), sizeof digits);
        return 1;
    }
    return 0;
}
}
#endif
