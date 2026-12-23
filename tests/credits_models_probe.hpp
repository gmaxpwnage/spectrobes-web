#pragma once

#include <cassert>
#include <vector>
#include "../game/story/credits_models.hpp"

namespace credits_models_test {
using namespace spectrobes::credits;
inline void testModelLoading() {
    ModelResources slot;
    ResourceHost host;
    host.acquire = [](unsigned id, bool packed) { assert(packed); return id; };
    host.attach = [](unsigned, unsigned, uint32_t) {};
    host.bounds = [](unsigned) { return std::array<int16_t, 3>{{-9, 15, -2}}; };
    host.bindTexture = [](unsigned) {};
    host.detach = [](unsigned, unsigned) {};
    std::vector<uint32_t> freed;
    host.release = [&](uint32_t handle) { freed.push_back(handle); };
    loadModel(slot, 2, modelRecipe(10), host);
    assert(slot.width == -2 && slot.height == 15 && slot.animationFlags == 1);
    unloadModel(slot, 2, host);
    unloadModel(slot, 2, host);
    assert((freed == std::vector<uint32_t>{135, 145, 158}));
    CreditsFrame f;
    f.scene.frameState = 3;
    f.update(0, 0, {}, {});
    assert(f.scene.frameState == 4 && !f.flight.state);
}
} // namespace credits_models_test

#ifdef REFERENCE_TEST
extern "C" int creditsRollRun(int shadow, unsigned flags, unsigned node, uint16_t ship, uint16_t other,
                              const int16_t* table, uint32_t* joint, int32_t* output) {
    std::array<int32_t, 9> rotation;
    for (unsigned i = 0; i < 9; ++i) rotation[i] = int32_t(joint[10 + i]);
    int n = 0;
    spectrobes::credits::modelRoll(shadow != 0, flags, node, ship, other, {nullptr, table}, joint[0], rotation,
                                  [&](int32_t v) { output[n++] = v; });
    for (unsigned i = 0; i < 9; ++i) joint[10 + i] = uint32_t(rotation[i]);
    return n;
}

extern "C" int creditsFrameRun(unsigned state, uint32_t flags, int64_t elapsed, const int16_t* table, uint32_t* out) {
    using namespace spectrobes::credits;
    CreditsFrame frame;
    frame.scene.scene = 10;
    frame.scene.frameState = uint8_t(state);
    frame.scene.viewFlags = flags;
    CreditsFrame::Host host;
    int n = 0;
    host.readClock = [&] { out[n++] = 1; };
    host.begin = [&] { out[n++] = 2; };
    host.reset = [&] { out[n++] = 3; };
    host.models.apply = [&](const spectrobes::SceneCamera&) { out[n++] = 4; };
    host.applyView = [&] { out[n++] = 5; };
    host.drawModels = [&] { out[n++] = 6; };
    unsigned writes = 0;
    host.write = [&](uint32_t, uint32_t) { ++writes; };
    frame.update(elapsed, 0, {nullptr, table}, host);
    out[n++] = writes;
    out[n++] = frame.scene.frameState;
    out[n++] = frame.scene.viewFlags;
    out[n++] = frame.flight.state;
    out[n++] = frame.flight.next;
    out[n++] = frame.models[0].roll;
    return n;
}

extern "C" int creditsModelsRun(unsigned op, unsigned id, uint32_t* fields, int16_t* bounds, uint32_t* out) {
    using namespace spectrobes::credits;
    using spectrobes::SceneCamera;
    CreditsModels m;
    Scene scene;
    Flight flight;
    SceneCamera camera;
    std::array<spectrobes::credits::Model, 4> models{};
    for (unsigned i = 0; i < 5; ++i) {
        auto& slot = m.slots[i];
        auto p = fields + i * 10;
        for (unsigned j = 0; j < 6; ++j) slot.handles[j] = p[j];
        slot.animationFlags = p[6];
        slot.width = int32_t(p[7]);
        slot.height = int32_t(p[8]);
        slot.flags = p[9];
    }
    scene.flags = m.slots[0].flags;
    int n = 0;
    auto log = [&](auto... values) { ((out[n++] = uint32_t(values)), ...); };
    CreditsModels::Host h;
    auto& r = h.resources;
    r.acquire = [&](unsigned resource, bool packed) {
        log(1, resource, packed);
        return uint32_t(0x02260000 + resource * 4);
    };
    r.release = [&](uint32_t handle) { log(2, handle); };
    r.detach = [&](unsigned slot, unsigned part) { log(3, slot, part); };
    r.attach = [&](unsigned slot, unsigned part, uint32_t handle) { log(4, slot, part, handle); };
    r.bindTexture = [&](unsigned slot) { log(5, slot); };
    r.bounds = [&](unsigned slot) {
        const auto p = bounds + slot * 3;
        return std::array<int16_t, 3>{{p[0], p[1], p[2]}};
    };
    h.apply = [&](const SceneCamera& c) {
        log(6, c.type, c.orbit.yaw, c.orbit.roll, c.orbit.radius, c.eye.x, c.eye.y, c.eye.z,
            c.target.x, c.target.y, c.target.z);
    };
    h.drawCallback = [&](unsigned slot, uint32_t a, unsigned b, unsigned c, unsigned d) { log(7, slot, a, b, c, d); };
    h.alpha = [&](unsigned slot, unsigned material, unsigned value) { log(8, slot, material, value); };
    h.setupScene = [&] { log(9, scene.viewModel, scene.scene); };
    h.finish = [&] { log(10, scene.frameState); };
    if (op == 0) m.loadFlight(uint8_t(id), r);
    if (op == 1) unloadModel(m.slots[2], 2, r);
    if (op == 2) {
        m.start(scene, flight, models, camera, h);
        log(11, scene.frameState, scene.ending, flight.state, flight.next, flight.index);
        for (unsigned i = 1; i < 4; ++i) {
            const auto& a = models[i].anchor;
            log(a.x, a.y, a.z);
            if (i > 1) log(models[i].shownTurn);
        }
    }
    if (op == 3) m.finish(scene, h);
    for (unsigned i = 0; i < 5; ++i) {
        const auto& slot = m.slots[i];
        auto p = fields + i * 10;
        for (unsigned j = 0; j < 6; ++j) p[j] = slot.handles[j];
        p[6] = slot.animationFlags;
        p[7] = uint32_t(slot.width);
        p[8] = uint32_t(slot.height);
        p[9] = slot.flags;
    }
    return n;
}
#endif
