#pragma once

#include <cassert>
#include <cstring>
#include <initializer_list>

#include "../game/launcher.hpp"

namespace launcher_test {

using spectrobes::Launcher;
using spectrobes::LauncherMusic;

struct MusicHost {
    int piece = -1, stopped = 0, faded = 0;
    void play(int index) { piece = index; }
    void fadeOut(int) { ++faded; }
    void stop() { ++stopped; }
};

inline void testLauncher() {
    spectrobes::LauncherIcon icon;
    for (int i = 0; i < 16; ++i) assert(icon.step());
    assert(icon.scaleX == 4096 && icon.scaleY == 4096);
    icon.remove();
    for (int i = 0; i < 8; ++i) assert(icon.step());
    assert(!icon.step());
    static_assert(spectrobes::LauncherDisplay::highlight(0xFABC, true) == 0x1ABC);
    static_assert(spectrobes::LauncherDisplay::highlight(0x1ABC, false) == 0xABC);
    Launcher launcher(11);
    const auto count = [](int group) { return group + 3; };
    const auto tap = [&](int x, int y) { return launcher.update({{x, y}, true, true}, count); };
    assert(!tap(240, 100) && !tap(100, 70) && launcher.scene() == Launcher::none);
    assert(!tap(40, 40) && launcher.group() == 9 && launcher.sceneCount() == 12);
    assert(!tap(240, 100) && !tap(100, 70) && launcher.scene() == 3 && tap(240, 100));
    assert(!tap(200, 40) && launcher.group() == 9 && !tap(0, 0) && launcher.scene() == Launcher::none);

    LauncherMusic music;
    MusicHost host;
    for (int i = 0; i < 30; ++i) music.update(false, 0x23, host);
    assert(host.piece == 5);
    for (int i = 0; i < 7200; ++i) music.update(true, 0, host);
    assert(host.faded == 1 && !host.stopped);
}

} // namespace launcher_test

#ifdef REFERENCE_TEST

struct LauncherScene {
    spectrobes::Launcher launcher;
    spectrobes::LauncherMusic music;
};

struct LauncherDrawing {
    const uint8_t* ram;
    int* out;
    uint32_t word(uint32_t at) const {
        uint32_t v;
        std::memcpy(&v, ram + (at - 0x02000000), 4);
        return v;
    }
    void log(int tag, int a, int b = 0, int c = 0, int d = 0) {
        for (int v : {tag, a, b, c, d}) *out++ = v;
    }
    void launch(uint32_t at) { log(1, at); }
    void select(bool group, int slot, bool on) { log(2, (group ? 100 : 200) + slot, on); }
    void remove(int slot) { log(3, 200 + slot); }
    void add(int, uint32_t type, uint32_t icon, int x, int y) { log(4, type, icon, x, y); }
    void clear(bool second, int x, int y, int w, int h) { log(second ? 8 : 5, x, y, w, h); }
    void text(int x, int y, uint32_t at) { log(6, x, y, at); }
    void build(int x, int y, uint32_t format, uint32_t date) { log(7, x, y, format, date); }
};

struct LauncherServices : LauncherDrawing {
    int pendingCount;
    bool blocked, done;
    std::array<uint16_t, 4> buttons;
    void allocate(int size) { log(10, size); }
    void clearWork() { log(11, 0); }
    void resources() { log(12, 0); }
    void controller(uint32_t type) { log(13, type); }
    void audio(int channel) { log(14, channel); }
    void ready() { log(15, 0); }
    auto keys() const { return buttons; }
    void input() { log(16, 0); }
    void reset(int screen) { log(17, screen); }
    void begin(int screen) { log(18, screen); }
    void run() { log(19, 0); }
    bool finished() const { return done; }
    void change(uint32_t target) { log(20, target); }
    void sprites() { log(21, 0); }
    void end(int screen) { log(22, screen); }
    void submit(int screen) { log(23, screen); }
    bool pending() const { return pendingCount > 0; }
    bool canDrain() const { return !blocked; }
    void drain() { --pendingCount; log(24, 0); }
    void shutdown() { log(25, 0); }
    void brightness(int layer, int value, int speed) { log(26, layer, value, speed); }
    bool fading() const { return done; }
    void next() { log(27, 0); }
};

extern "C" {

__declspec(dllexport) LauncherScene* launcherCreate(int groups) { return new LauncherScene{spectrobes::Launcher(groups), {}}; }
__declspec(dllexport) void launcherDestroy(LauncherScene* self) { delete self; }

__declspec(dllexport) int launcherDraw(LauncherScene* self, int x, int y, int pressed, int down,
                                     const uint8_t* ram, int* out) {
    LauncherDrawing host{ram, out};
    spectrobes::LauncherDisplay::update(self->launcher, {{x, y}, pressed != 0, down != 0}, host);
    return int(host.out - out);
}

__declspec(dllexport) int launcherHighlight(int attr, int on) {
    return spectrobes::LauncherDisplay::highlight(uint16_t(attr), on != 0);
}

__declspec(dllexport) int launcherSequence(const int* v, const uint8_t* ram, int* out) {
    using Seq = spectrobes::LauncherSequence;
    LauncherServices host{{ram, out}, v[3], bool(v[4]), bool(v[5]), {}};
    for (int i = 0; i < 4; ++i) host.buttons[i] = uint16_t(v[7+i]);
    Seq seq{bool(v[1]), bool(v[2]), {}, uint32_t(v[6])};
    if (v[0] < 3) seq.dispatch(Seq::Phase(v[0]), host);
    else Seq::fade(v[0] == 3, host);
    host.log(28, seq.allocated, seq.leaving, seq.target);
    host.log(29, seq.keys[0], seq.keys[1], seq.keys[2], seq.keys[3]);
    return int(host.out - out);
}

__declspec(dllexport) void launcherIcon(const int* v, int* out) {
    spectrobes::LauncherIcon icon{v[0], v[1], v[2], v[3]};
    auto initial = icon;
    auto setup = initial.reset(uint16_t(v[4]), v[5], v[6], v[7], v[8]);
    for (auto value : {setup.flags, setup.x, setup.y, setup.priority, setup.cell}) *out++ = value;
    auto draw = icon.draw(uint16_t(v[4]), v[5] & 3, v[9], v[10], v[11],
        [&](int screen, int x, int y) {
            assert(screen == (v[5] & 3) && x == v[2] && y == v[3]);
            return v[12];
        }, [&](uint32_t at) { return v[13 + ((at >> 1) & 1)]; });
    *out++ = draw.flags;
    *out++ = draw.count;
    *out++ = draw.parts;
    *out++ = icon.step();
    for (int value : {icon.retiring, icon.delay, icon.scaleX, icon.scaleY}) *out++ = value;
}

// `out`: whether the scene starts, the group, the scene and the number of scenes, the piece, fades and stops.
__declspec(dllexport) void launcherUpdate(LauncherScene* self, int x, int y, int pressed, int down, int playing, uint64_t ticks,
                                          const int* counts, int* out) {
    launcher_test::MusicHost host;
    self->music.update(playing != 0, ticks, host);
    out[0] = self->launcher.update({{x, y}, pressed != 0, down != 0}, [&](int group) { return counts[group]; });
    out[1] = self->launcher.group(), out[2] = self->launcher.scene(), out[3] = self->launcher.sceneCount();
    out[4] = host.piece, out[5] = host.faded, out[6] = host.stopped;
}

}

#endif
