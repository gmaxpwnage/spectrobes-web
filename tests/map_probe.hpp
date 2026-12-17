#pragma once

#include "../game/map/scene.hpp"
#include "../game/map/camera.hpp"
#include "../game/movie.hpp"
#include <cassert>

namespace map_test {
using namespace spectrobes::map;

struct Host {
    int trace = 0;
    bool root = false;
    unsigned passes = 0, swap = 0;
    void run(Pass pass) { passes = passes * 31 + unsigned(pass) + 1; }
    void swapBuffers(unsigned mode) { swap = mode; }
    bool atRoot() { return root; }
    bool changed = false, blocked = false;
    void change(Target) { trace = trace * 10 + 1; }
    bool musicChanged() { return changed; }
    void fadeMusic(int duration) {
        assert(duration == 30);
        trace = trace * 10 + 2;
    }
    bool musicBlocked() { return blocked; }
    void playMusic(int id) {
        assert(id == -4);
        trace = trace * 10 + 3;
    }
    void updateOverlay() { trace = trace * 10 + 4; }
    void finishFrame() { trace = trace * 10 + 5; }
};

inline void testMap() {
    Save save;
    Field field;
    Transition transition;
    Host host;
    field.request = Exit::movie;
    assert(transition.tick(true, save, field, host) == Target::movie);
    assert(spectrobes::movie::leave(save.location) == spectrobes::movie::Target::map);
    assert(save.location.scene == 14 && save.location.previous == 20);
    field.request = Exit::encounter;
    transition = {};
    transition.delay = 2;
    field.scripted = true;
    save.mapId = 157;
    assert(transition.tick(true, save, field, host) == Target::none);
    assert(transition.tick(false, save, field, host) == Target::none);
    assert(transition.tick(false, save, field, host) == Target::briefing);
    assert(save.location.scene == 27 && save.encounter.group == 2);
}

#ifdef REFERENCE_TEST
extern "C" void followTest(int* p, const int16_t* table, int* output) {
    Field field;
    field.focus = {p[0], p[1], p[2]};
    field.position = {p[3], p[4], p[5]};
    field.shopFocus = {p[6], p[7], p[8]};
    field.request = Exit(p[9]);
    CameraRig rig;
    rig.destination = {p[10], p[11], p[12]};
    rig.pan = p[13];
    rig.alternate = p[14];
    rig.remaining = p[15];
    rig.pitchDegrees = p[16];
    rig.distance = p[17];
    rig.approachTicks = p[18];
    rig.update(field, {nullptr, table});
    if (output) {
        spectrobes::Camera camera;
        assert(rig.build(field, p[19], {0, 4096, 0}, p[20], camera));
        for (auto& row : camera.view)
            for (int value : row) *output++ = value;
        for (auto& row : camera.projection)
            for (int value : row) *output++ = value;
    }
    for (auto point : {field.eye, field.focus}) {
        *p++ = point.x;
        *p++ = point.y;
        *p++ = point.z;
    }
    *p++ = rig.remaining;
    *p++ = rig.distance;
    *p++ = int(rig.approachTicks);
}

extern "C" int mapTest(int request, int mapId, int bits, int* out) {
    Save save;
    Scene scene;
    auto& field = scene.field;
    auto& transition = scene.transition;
    Host host;
    scene.layers = 0x35;
    scene.overlay = bits & 4;
    scene.showLayers = bits & 16;
    scene.extraPass = bits & 64;
    host.root = bits & 256;
    field.request = Exit(request);
    field.position = {1, 2, 3};
    field.heading = 13;
    field.eye = {4, 5, 6};
    field.focus = {7, 8, 9};
    field.shopFocus = {10, 11, 12};
    field.offset = {14, 15, 16};
    field.objects = {{{17, 18, 19, 20, 21}}, {{22, 23, 24, 25, 26}}};
    field.scripted = bits & 1;
    transition.finished = bits & 2;
    transition.delay = (bits >> 2) & 1;
    transition.pendingMusic = bits & 8;
    transition.musicDelay = (bits >> 4) & 1;
    transition.music = -4;
    host.changed = bits & 32;
    host.blocked = bits & 64;
    save.mapId = mapId;
    save.location.scene = bits & 128 ? 5 : 9;
    save.transition = 42;
    save.field = 41;
    save.progress.fill(40);
    save.counters.fill(39);
    save.objects.resize(2);
    const auto target = scene.frame(save, host, [&] { host.run(Pass::tasks); },
                                    [&] { host.run(Pass::field); },
                                    [&] { return host.atRoot(); });
    auto& l = save.location;
    auto& e = save.encounter;
    const int state[] = {int(target), host.trace, transition.finished, int(transition.delay),
        transition.pendingMusic, transition.musicDelay, l.flags, l.scene, l.previous,
        save.field, int(save.status), save.display, l.heading, save.transition,
        e.slots[0], e.slots[1], e.slots[2], e.group, e.mode, e.enabled, e.origin};
    for (auto value : state) *out++ = value;
    for (auto v : {l.position, save.eye, save.focus, save.offset}) {
        *out++ = v.x;
        *out++ = v.y;
        *out++ = v.z;
    }
    for (auto& record : save.objects)
        for (auto value : record) *out++ = value;
    for (auto value : save.progress) *out++ = value;
    for (auto value : save.counters) *out++ = value;
    *out++ = int(host.passes);
    *out++ = int(scene.layers);
    *out++ = int(host.swap);
    return 70;
}
#endif

} // namespace map_test
