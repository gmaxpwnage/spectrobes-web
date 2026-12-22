#pragma once

#include <cassert>
#include <cstring>
#include "../game/battle/status_windows.hpp"
#include "team_list_probe.hpp"

namespace status_windows_test {
using namespace spectrobes::team_list;
inline void testWindows() {
    assert(formatStatus(-5)[2] == 0xA002 && formatStatus(1000)[0] == 0xA00B);
    assert(formatStatus(10)[0] == 0xA00C && formatStatus(10)[1] == 0xA003);
    using spectrobes::firstPart;
    assert(firstPart(101) == 0 && firstPart(201) == 3 && firstPart(223) == 132);
    List list;
    list.flags = 1;
    list.shown = 0;
    Records pool(1);
    StatusHost host;
    spectrobes::sprites::Window w;
    w.field2C = 55;
    bool shown = false;
    host.strip = [&](uint32_t at, const auto& digits) {
        shown = at == 55 && digits[0] == 0xA00C && digits[2] == 0xA00C;
    };
    runStatusWindow(0x020D2DEC, w, list, pool, host);
    assert(shown && w.cell == 55);
}
} // namespace status_windows_test

#ifdef REFERENCE_TEST
extern "C" int statusWindowRun(uint32_t callback, uint8_t* record, int* values, const uint8_t* data,
                               const uint8_t* table, uint16_t* digits, uint32_t* out) {
    using namespace spectrobes::team_list;
    spectrobes::sprites::Window w;
    static_assert(sizeof(w) == 68);
    std::memcpy(&w, record, 68);
    List list;
    team_list_test::readList(list, values);
    list.row = int16_t(values[26]);
    list.placing = unsigned(values[27]);
    list.stored.fill(8);
    Records pool(9);
    std::memcpy(pool.data(), data, 9 * 64);
    StatusHost host;
    int n = 0;
    auto log = [&](auto... args) { ((out[n++] = uint32_t(args)), ...); };
    auto& g = host.graphics;
    g.allocate = [&](unsigned bytes, uint32_t tag) { log(1, bytes, tag); return 0x02320000u; };
    g.clear = [&](uint32_t a, unsigned bytes, bool dma) { log(2, a, bytes, dma); };
    g.font = [&](unsigned font) { log(3, font); };
    g.wait = [&] { log(4); };
    g.upload = [&](uint32_t a, uint32_t b, unsigned size, bool initial) { log(5, a, b, size, initial); };
    host.label = [&](uint32_t buffer, StatusHost::Source kind, unsigned index, unsigned columns) {
        log(6, buffer, kind, index, columns);
    };
    host.fill = [&](uint32_t a, unsigned size, uint8_t v) { log(7, a, size, v); };
    host.speciesByte = [&](unsigned row, unsigned at) { return table[row * 80 + at]; };
    auto strip = [&](uint32_t, const auto& words) {
        for (unsigned i = 0; i < words.size(); ++i) digits[i] = words[i];
    };
    host.strip = strip;
    host.health = strip;
    g.ink = [&](unsigned a, unsigned b) { log(8, a, b); };
    host.allocatePanel = [&](unsigned size, uint32_t tag) { log(9, size, tag); return 0x02320000u; };
    host.allocationSize = [&](uint32_t a) { log(10, a); return 6176u; };
    host.panelText = [&](uint32_t a, unsigned id, unsigned x, unsigned y) { log(11, a, id, x, y); };
    host.placeIcon = [&](uint16_t species, uint32_t layer, uint16_t row) { log(12, species, layer, row); };
    host.replaceIcon = [&](uint16_t species, uint32_t target) { log(13, species, target); };
    if (!runStatusWindow(callback, w, list, pool, host)) return -1;
    std::memcpy(record, &w, 68);
    values[0] = list.flags;
    values[26] = list.row;
    return n;
}
#endif
