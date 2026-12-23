#pragma once

#include "../game/core/launcher_resources.hpp"
#include <cassert>
#include <cstring>

namespace launcher_resource_test {
using Resources = spectrobes::LauncherResources;

inline void testResources() {
    static_assert(Resources::layer(0, 1, 0xFFFF).control == 0x21D3);
    static_assert(Resources::layer(1, 1, 0).control == 0x190);
    static_assert(Resources::layer(0, 2, 0).tileOffset == 1);
}

#ifdef REFERENCE_TEST
struct Host {
    const uint8_t* ram;
    const int* values;
    int* out;

    uint32_t word(uint32_t at) const {
        uint32_t value;
        std::memcpy(&value, ram + (at - 0x02000000), 4);
        return value;
    }
    void log(int tag, int a = 0, int b = 0, int c = 0, int d = 0, int e = 0) {
        for (int n : {tag, a, b, c, d, e}) *out++ = n;
    }
    void resetVideo() { log(1); }
    uint16_t control(int screen, int i) const { return uint16_t(values[4*screen + i]); }
    void configure(int screen, const Resources::Display& display) {
        log(2, screen, display.brightness, display.enabled, display.palette);
        for (auto l : display.layers) log(l.control, l.characterBase, l.mapBase, l.tileOffset, l.extended, l.priority);
    }
    void queue(int size) { log(3, size); }
    int archive() { return values[8]; }
    int files() { return values[9]; }
    int load(int files, int name) { log(4, files, name); return values[10]; }
    void track(Resources::Kind kind, int handle) { log(5, int(kind), handle); }
    void colors(int screen, int source, int index) { log(6, screen, source, index); }
    void tiles(int screen, int source, int tile, int bytes) { log(7, screen, source, tile, bytes); }
    int map(int screen, int source, int layer) { log(8, screen, source, layer); return 201 + screen; }
    void scroll(int background, int x, int y) { log(9, background, x, y); }
    int sprites(int bytes, int capacity) { log(10, bytes, capacity); return 0x1164C; }
    int text(int i, int files, int type, int width, int height) {
        log(11, i, files, type, width, height);
        return i == 0 ? 0x156E4 : 0x15B00;
    }
    void clearPhases() { log(12); }
    void phase(uint32_t at) { log(13, at); }
    void release(Resources::Kind kind, uint32_t handle) { log(14, int(kind), handle); }
};

extern "C" int launcherResources(const int* values, const uint8_t* ram, int* out) {
    Host host{ram, values, out};
    Resources r;
    r.setup(host);
    for (int event = 0; event < 3; ++event)
        for (int i = 0; i < 6; ++i)
            Resources::notify(event, Resources::Kind(i), 42 + i, host);
    return int(host.out - out);
}
#endif
} // namespace launcher_resource_test
