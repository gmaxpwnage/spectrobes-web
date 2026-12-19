#pragma once

#include "../game/map/briefing.hpp"
#include <cassert>

namespace briefing_test {
using namespace spectrobes::map;

struct Host {
    int input = 0, effects = 0;
    int pressed() { return input & 1; }
    bool touch() { return input & 2; }
    void sound(int id) { assert(id == 2); effects |= 1; }
    void draw() { effects |= 2; }
    void text(int id, int width, int height) {
        assert(id == 1296 && width == 208 && height == 48);
        effects |= 4;
    }
};

inline void testBriefing() {
    Save save;
    Field field;
    field.scripted = true;
    save.mapId = 157;
    assert(prepareBattle(save,field) == Target::briefing);
    Host host{1};
    Briefing scene;
    Target target = Target::none;
    for (int i = 0; i < 100 && target == Target::none; ++i)
        target = scene.tick(save,host);
    assert(target == Target::battle && host.effects == 7);
    assert(save.location.scene == 15 && save.location.previous == 27);
    assert(save.encounter.slots[2] == 39 && save.encounter.origin == 157);
}

#ifdef REFERENCE_TEST
extern "C" void briefingFrames(int top, int bottom, int count, int* inputs, int* output) {
    Briefing scene;
    Save save;
    save.location.scene = 27;
    scene.top = top;
    scene.bottom = bottom;
    for (int i = 0; i < count; ++i) {
        Host host{inputs[i]};
        auto next = scene.tick(save,host);
        int state[] = {scene.top,scene.bottom,int(scene.page),int(scene.elapsed),
            scene.scrollX,scene.scrollY,host.effects,save.location.scene,save.location.previous,
            next == Target::battle};
        output = std::copy_n(state,10,output);
        output = std::copy_n(scene.x.begin(),6,output);
        output = std::copy_n(scene.remaining.begin(),6,output);
    }
}
#endif
} // namespace briefing_test
