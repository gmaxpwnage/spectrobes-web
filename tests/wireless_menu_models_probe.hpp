#pragma once
#include "../game/wireless/wireless_menu_models.hpp"

namespace menu_models_test {
using Models = spectrobes::WirelessMenuModels;
struct Recorder {
    int* out;
    void camera(spectrobes::SceneCamera c) {
        for (int v : {int(c.type), c.lens.sine, c.lens.cosine, c.lens.farZ}) *out++ = v;
        for (auto a : {c.eye, c.target, c.up}) for (int v : {a.x, a.y, a.z}) *out++ = v;
    }
    void load(int i, bool rear, Models::Resource r, int group) {
        for (int v : {i, int(rear), r.model, r.texture, r.motion, -1, group, r.animation, r.rate}) *out++ = v;
    }
    void position(int, Models::Pair p) {
        for (int v : {p.x, p.y, p.z, p.x, p.y, p.z, p.speed}) *out++ = v;
    }
    void configureFront(int, int x, int y, int speed, int flags, int animationFlags) {
        for (int v : {x, y, speed, flags, speed, animationFlags}) *out++ = v;
    }
    void stop(int i, bool rear) { *out++ = 2 * i + rear; }
    void freeModel(int i, bool rear) { *out++ = 10 + 2 * i + rear; }
};
#ifdef REFERENCE_TEST
extern "C" int wirelessMenuModels(int duel, int* out) {
    Recorder r{out};
    Models::setup(duel, r);
    Models::release(r);
    return int(r.out - out);
}
#endif
} // namespace menu_models_test
