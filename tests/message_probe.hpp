#pragma once

#include "../game/map/message.hpp"
#include <cassert>

namespace message_test {
using namespace spectrobes::map;

struct Host {
    uint32_t trace = 0;
    const uint8_t* times = nullptr;
    void mark(unsigned id) { trace = trace * 31 + id; }
    bool inspect(int) { return true; }
    void onReturn() { mark(1); }
    void finish() { mark(2); }
    void setup() { mark(3); }
    void switchScreens() { mark(4); }
    void clearFirst() { mark(5); }
    void clearSecond() { mark(6); }
    void loadScript(int) { mark(7); }
    void beginScript() {}
    template <class Layout> void setWindow(const Layout&) {}
    template <class Portraits> void drawEvent(bool, Portraits*) {}
    void closeWindows() {}
    void endScript(unsigned) {}
    void complete(unsigned) {}
    void fade(int,int) {}
    void effect(unsigned) {}
    void voice(unsigned) {}
    void quiet(unsigned) {}
    void stopEffect(unsigned,unsigned) {}
    int playing(int) { return -1; }
    void stop(int) {}
    void play(int,unsigned) {}
    void volume(int,int) {}
    template<class Layout> void layout(const Layout&) {}
    // Dialogue display and input. Tests that type text override these.
    void clearName() {}
    void showName(unsigned, unsigned) {}
    void animatePortrait(unsigned, unsigned, unsigned, bool, int, int) {}
    void placeArrow(int, int, bool) {}
    void showArrow(bool) {}
    void drawGlyph(unsigned, int, int) {}
    void flushText() {}
    bool confirm() { return false; }
    bool autoplay() { return false; }
    bool toggle() { return false; }
    bool touch(int&, int&) { return false; }
    // Portraits.
    void loadPalette(unsigned, unsigned) {}
    void showSilhouette(unsigned, bool) {}
    void hideSilhouette() {}
    void loadPortraitImage(unsigned, unsigned) {}
    void releasePortraitImage(unsigned) {}
    void createPortraitSprite(unsigned, unsigned, unsigned, int, int) {}
    void releasePortraitSprite(unsigned) {}
    void scalePortrait(unsigned, bool, int, int) {}
    void placePortrait(unsigned, int, int) {}
    template <class Palette> void copyPalette(unsigned, const Palette&) {}
    template<class Commands, class Result>
    bool executeCommand(Message& m, Commands&, Result) { return execute(m); }
    void graphics() { mark(8); }
    void portraits() { mark(9); }
    void windows() { mark(10); }
    int random(int n) { assert(n > 0); return 17; }
    void draw(const Wipe&, bool opening) { mark(opening ? 11 : 12); }
    const uint8_t* patterns() { return times; }
    bool execute(Message& m) { mark(13); ++m.step; return true; }
    void release(bool full) { mark(full ? 14 : 15); }
    void restore(bool full) { mark(full ? 16 : 17); }
};

inline void testWipe() {
    uint8_t times[192]{};
    Message message;
    Host host{0, times};
    Save save;
    Tasks tasks;
    uint32_t layers = 0;
    bool active = true;
    for (int i = 0; i < 120 && active; ++i) active = message.tick(save, tasks, layers, host);
    assert(!active && layers == 1 && !tasks.top && !tasks.bottom && save.location.scene == 5);
}

#ifdef REFERENCE_TEST
extern "C" void wipeTest(int variant, int frame, const uint8_t* patterns, const uint16_t* frames,
                         uint16_t* tiles, uint8_t* state) {
    Wipe wipe;
    for (int i = 0; i <= frame; ++i) state[144] = wipe.tick(patterns, variant, i);
    Wipe::Tiles result;
    wipe.draw(frames, variant & 4, result);
    std::copy(result.begin(), result.end(), tiles);
    for (auto b : wipe.blocks) {
        *state++ = b.state;
        *state++ = b.remaining;
        *state++ = b.delay;
    }
}

extern "C" void fieldMessage(int* p, const uint8_t* timings) {
    Message m;
    Save save;
    Host host{0, timings};
    Tasks tasks;
    uint32_t layers = 12;
    save.location.scene = p[0];
    m.step = p[1];
    m.frame = p[2];
    m.light = p[3];
    m.topScreen = p[4];
    m.shade = p[5];
    m.wantsShade = p[5];
    m.alpha = 12;
    m.keepShade = p[6];
    m.delay = p[7];
    m.event = p[8];
    m.variant = 3;
    const bool live = m.tick(save, tasks, layers, host);
    const int state[] = {live, int(m.step), int(m.frame), m.light, tasks.top, tasks.bottom,
        m.shade, m.targetAlpha, m.alpha, int(m.delay), int(layers), int(host.trace),
        int(m.variant), save.location.scene};
    for (int v : state) *p++ = v;
}
#endif
} // namespace message_test
