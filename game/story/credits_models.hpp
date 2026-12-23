#pragma once

#include "credits_flight.hpp"

namespace spectrobes::credits {

// ASUE overlay 6, tables at 020DB0D0 through 020DB258. Each row selects
// a model, texture and up to four animations. 0xC53 means no resource.
struct ModelRecipe {
    static constexpr unsigned absent = 0xC53;
    std::array<unsigned, 6> ids{{absent, absent, absent, absent, absent, absent}};
    std::array<bool, 6> decompress{};
};

inline ModelRecipe modelRecipe(unsigned id) {
    ModelRecipe recipe;
    if (id >= 11) return recipe;
    recipe.ids[0] = id < 2 ? 161 + id : 148 + id;
    recipe.ids[1] = id < 2 ? 148 + id : 135 + id;
    recipe.decompress[0] = recipe.decompress[1] = true;
    if (id == 0 || id == 3 || id == 10) {
        recipe.ids[4] = id == 0 ? 136 : id == 3 ? 134 : 135;
        recipe.decompress[4] = true;
    }
    return recipe;
}

struct ModelResources {
    std::array<uint32_t, 6> handles{}; // +FC, +110, +130, +150, +170, +190
    uint32_t animationFlags = 0;       // +164
    int32_t width = 0, height = 0;     // +198, +19C
    uint32_t flags = 0;                // +1CC, also Scene::flags for slot 0
};

struct ResourceHost {
    std::function<uint32_t(unsigned id, bool decompress)> acquire;
    std::function<void(uint32_t handle)> release;
    std::function<void(unsigned slot, unsigned part)> detach;
    std::function<void(unsigned slot, unsigned part, uint32_t handle)> attach;
    std::function<void(unsigned slot)> bindTexture;
    std::function<std::array<int16_t, 3>(unsigned slot)> bounds;
};

// 020C2838. An inactive slot is left alone even if its old handles are nonzero.
inline void unloadModel(ModelResources& resources, unsigned slot, const ResourceHost& host) {
    if (!(resources.flags & 1)) return;
    for (unsigned i = 6; i; --i) {
        auto& handle = resources.handles[i - 1];
        if (!handle) continue;
        host.detach(slot, i - 1);
        host.release(handle);
        handle = 0;
    }
    resources.flags &= ~1u;
}

// 020C253C always unloads first. Bounds are signed halfwords in the model
// header. The wider of X and Z determines the horizontal extent.
inline void loadModel(ModelResources& resources, unsigned slot, const ModelRecipe& recipe, const ResourceHost& host) {
    unloadModel(resources, slot, host);
    for (unsigned i = 0; i < recipe.ids.size(); ++i) {
        if (recipe.ids[i] == ModelRecipe::absent) continue;
        const auto handle = host.acquire(recipe.ids[i], recipe.decompress[i]);
        resources.handles[i] = handle;
        host.attach(slot, i, handle);
        if (i == 0) {
            const auto size = host.bounds(slot);
            resources.width = size[0] > size[2] ? size[0] : size[2];
            resources.height = size[1];
            resources.flags |= 1;
        } else if (i == 1) host.bindTexture(slot);
        else if (i == 4) resources.animationFlags |= 1;
    }
}

struct CreditsModels {
    std::array<ModelResources, 5> slots{};

    struct Host {
        ResourceHost resources;
        std::function<void(const SceneCamera&)> apply;
        std::function<void(unsigned slot, uint32_t callback, unsigned, unsigned, unsigned)> drawCallback;
        std::function<void(unsigned slot, unsigned material, unsigned alpha)> alpha;
        std::function<void()> setupScene, finish;
    };

    // The same slot is replaced at each flight and during the opening.
    void loadFlight(uint8_t model, const ResourceHost& host) {
        loadModel(slots[2], 2, modelRecipe(model), host);
    }

    // 020C236C, frame state 0. The caller supplies the setupScene binding
    // for the existing scene, particles, camera and angle tables.
    void start(Scene& scene, Flight& flight, std::array<Model, 4>& models, SceneCamera& camera, const Host& host) {
        camera.type = SceneCamera::Type::perspective;
        camera.eye = {0, 0, 114688};
        camera.target = {0, 0, -20480};
        camera.orbit.yaw = camera.orbit.roll = 0;
        camera.orbit.radius = 12288;
        host.apply(camera);
        slots[0].flags = scene.flags;
        for (unsigned i = 0; i < 2; ++i) {
            scene.viewModel = uint8_t(i);
            loadModel(slots[i], i, modelRecipe(i), host.resources);
            if (!i) scene.flags = slots[0].flags;
            host.drawCallback(i, i ? 0x020C62BC : 0x020C63A0, 0, 6, 2);
        }
        host.alpha(1, 4, 31);
        constexpr Vector parked{2048000, 2048000, 2048000};
        for (unsigned i = 3; i < 5; ++i) {
            scene.viewModel = uint8_t(i + 4);
            loadModel(slots[i], i, modelRecipe(scene.viewModel), host.resources);
            models[i - 1].anchor = parked;
            models[i - 1].shownTurn = 0xBFF4;
        }
        scene.viewModel = 10;
        loadFlight(scene.viewModel, host.resources);
        models[1].anchor = parked;
        flight.position = flight.copyA = flight.copyB = parked;
        flight.index = -1;
        flight.model = scene.viewModel = 11;
        scene.scene = 10;
        host.setupScene();
        slots[0].flags = scene.flags;
        scene.ending = flight.state = 0;
        flight.next = 0;
        scene.frameState = 4;
    }

    // 020C22A4 releases only the two leading models before ending the sequence.
    void finish(Scene& scene, const Host& host) {
        scene.frameState = 6;
        slots[0].flags = scene.flags;
        unloadModel(slots[0], 0, host.resources);
        scene.flags = slots[0].flags;
        unloadModel(slots[1], 1, host.resources);
        host.finish();
    }
};

// 020C63A0 (ship) and 020C62BC (shadow). Node zero multiplies the current
// geometry matrix. Shadow nodes 1 through 9 replace their joint rotation.
inline void modelRoll(bool shadow, uint32_t renderFlags, unsigned node, uint16_t shipRoll, uint16_t shadowRoll,
                      const AngleTables& angles, uint32_t& jointFlags, std::array<int32_t, 9>& rotation,
                      const std::function<void(int32_t)>& multiply) {
    if (!(renderFlags & 16) || node > 9 || (!shadow && node)) return;
    const auto matrix = detail::aboutZ(angles, node ? shadowRoll : shipRoll);
    if (node == 0) {
        for (unsigned i = 0; i < 9; ++i) multiply(matrix[i]);
    } else {
        jointFlags &= ~2u;
        for (unsigned i = 0; i < 9; ++i) rotation[i] = matrix[i];
    }
}

// 020C1E78 combines the scene, the separately timed flights and the
// optional 3D pass. The original shares anchor and angle fields between
// the three stages. Synchronize them at the boundaries of the flight.
struct CreditsFrame {
    Scene scene;
    Flight flight;
    CreditsModels resources;
    std::array<Model, 4> models{};
    std::array<Particle, 70> particles{};
    SceneCamera camera;

    struct Host {
        CreditsModels::Host models;
        std::function<uint16_t()> timer;
        std::function<void()> readClock, begin, reset, applyView, drawModels;
        std::function<void(uint32_t, uint32_t)> write;
        OpeningHost opening;
    };

    void update(int64_t elapsed, uint16_t pressed, const AngleTables& angles, const Host& host) {
        auto modelHost = host.models;
        modelHost.setupScene = [&] {
            const SetupHost setup{host.timer, host.models.apply,
                                  [&] { resources.loadFlight(scene.viewModel, host.models.resources); }};
            setupScene(scene, particles, models, camera, angles, setup);
        };
        switch (scene.frameState) {
        case 0: resources.start(scene, flight, models, camera, modelHost); break;
        case 1: modelHost.setupScene(); scene.frameState = 4; break;
        case 2: case 3: scene.frameState = 4; break;
        case 4: {
            host.readClock();
            const SceneHost moves{host.timer, modelHost.setupScene, pressed};
            if (scene.scene == 14) runOpening(scene, particles, models, scene.path, angles, moves, host.opening);
            else runScene(scene, particles, scene.path, angles, moves);
            break;
        }
        case 5: resources.finish(scene, modelHost); break;
        default: break;
        }
        flight.position = models[1].anchor;
        flight.copyA = models[2].anchor;
        flight.copyB = models[3].anchor;
        flight.model = scene.viewModel;
        flight.turn = scene.turn;
        flight.tilt = scene.tilt;
        frame(flight, elapsed, angles, {[&] {
            scene.viewModel = flight.model;
            resources.loadFlight(flight.model, host.models.resources);
        }});
        models[1].anchor = flight.position;
        models[2].anchor = flight.copyA;
        models[3].anchor = flight.copyB;
        if (!(scene.viewFlags & 4)) return;
        host.begin();
        host.reset();
        followFrame(scene, models, scene.rig, camera, scene.viewFlags, angles, host.models.apply);
        host.applyView();
        host.drawModels();
        drawParticles(particles, host.write);
    }
};
} // namespace spectrobes::credits
