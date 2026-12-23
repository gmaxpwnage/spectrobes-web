#pragma once

// Camera, lights and screen effects of the Ultimate scene in overlay 9.
// Two invisible models act as rigs. Their animated joints carry the camera
// and the four lights, so the model stream also directs the shot.

#include "../graphics/camera_builder.hpp"
#include "ultimate.hpp"
#include <cstring>

namespace spectrobes::ultimate {

constexpr uint32_t backdropModel = 0x20000, cameraRig = 0x170000, lightRig = 0x180000;

// One model joint relative to its parent, as the engine leaves it while
// walking the skeleton. The axes are the rows of the rotation matrix. The
// rigs ignore parents, so their animated joints carry the whole movement.
struct Joint {
    Vector3 axes[3]{};
    Vector3 position{};
};

struct Light {
    Vector3 direction{};
    uint16_t color = 0x7FFF;

    // 0202B878 and 0202B864 pack the hardware commands. Directions have ten
    // bits per axis, so an exact +1.0 wraps to -1.0 as it does on the DS.
    uint32_t vectorCommand(unsigned index) const {
        auto axis = [](int v) { return uint32_t(v >> 3) & 1023; };
        return axis(direction.x) | axis(direction.y) << 10 | axis(direction.z) << 20 | index << 30;
    }
    uint32_t colorCommand(unsigned index) const { return color | index << 30; }
};

struct View {
    // 02095E48. Half the vertical field of view is about 19 degrees. The
    // shared engine default at 02019590 is 30 degrees and half the depth.
    int sine = 0x548, cosine = 0xF1A, aspect = 0x1555, nearZ = 0x199, farZ = 2048 * 4096;
    Vector3 eye{25 * 4096, 25 * 4096, 25 * 4096}, target{0, 5 * 4096, 0}, up{0, 4096, 0};
    // 02095DF4 and 02099564. White light from the back, right, front and
    // left, each tilted down by 45 degrees after normalization.
    std::array<Light, 4> lights{{{{0, -4096, -4096}}, {{4096, -4096, 0}},
                                 {{0, -4096, 4096}}, {{-4096, -4096, 0}}}};

    // 0201949C, the perspective entry of the projection table at 02075CC0.
    void applyCamera(CameraBuilder& camera) const {
        camera.perspective(sine, cosine, aspect, nearZ, farZ);
        camera.lookAt(eye, up, target);
    }

    // 02017E0C normalizes the stored directions in place before every use.
    void normalizeLights() {
        for (auto& light : lights) light.direction = normalizedVector(light.direction);
    }

    // 02096DD4 runs after each joint of the camera rig. The first joint
    // with either name wins and the walk ignores the rest. The camera looks
    // along the joint's negative Z axis.
    bool followCamera(const char* name, const Joint& joint) {
        if (std::strcmp(name, "a_CameraCon1") && std::strcmp(name, "a_c1")) return false;
        const auto& p = joint.position;
        const auto& back = joint.axes[2];
        eye = p;
        target = {p.x - back.x, p.y - back.y, p.z - back.z};
        up = normalizedVector(joint.axes[1]);
        return true;
    }

    // 02096C94. Joints a_Light0 to a_Light3 point along negative Z too.
    void followLight(const char* name, const Joint& joint) {
        if (auto* light = named("a_Light", name)) {
            const auto& back = joint.axes[2];
            light->direction = normalizedVector({-back.x, -back.y, -back.z});
        }
    }

    // 02096BE4. The rig has no visible surface, so the ambient color of
    // materials a_LightColor0 to a_LightColor3 stores the light color. The
    // argument is the material's diffuse and ambient hardware command.
    void followLightColor(const char* name, uint32_t diffuseAmbient) {
        if (auto* light = named("a_LightColor", name)) light->color = diffuseAmbient >> 16 & 0x7FFF;
    }

private:
    Light* named(const char* prefix, const char* name) {
        const auto length = std::strlen(prefix);
        if (std::strncmp(prefix, name, length)) return nullptr;
        const unsigned index = name[length] - '0';
        return index < lights.size() && !name[length + 1] ? &lights[index] : nullptr;
    }
};

// 02096B3C turns the backdrop by 0.7 degrees per update, whether or not the
// sequence is paused on a model group.
constexpr uint16_t turnBackdrop(uint16_t heading) { return uint16_t(heading + 128); }

// 0209922C, at VBlank. Display capture mixes the new frame with the one
// before it and feeds the result back, which leaves a motion trail. The two
// visual channels of the timeline are the weights, in sixteenths.
constexpr uint32_t captureControl(unsigned current, unsigned previous) {
    return 0xC0330000 | previous << 8 | current;
}

// 02096500. Preview mode prints three two-digit numbers on the text layer:
// both blend weights and the sequence. A digit is two tiles high.
inline void drawPreviewDigits(uint16_t* tilemap, unsigned current, unsigned previous,
                              unsigned sequence) {
    // 02099584. Zero to three and four to nine are on separate tile rows.
    auto tile = [](unsigned digit) { return uint16_t(digit < 4 ? 0x31D0 + digit : 0x3210 + digit - 4); };
    auto print = [&](unsigned column, unsigned value) {
        for (unsigned digit : {value / 10, value % 10}) {
            auto* cell = tilemap + 11 * 32 + column++;
            cell[0] = tile(digit);
            cell[32] = tile(digit) + 32;
        }
    };
    print(12, current);
    print(15, previous);
    print(18, sequence);
}

// 020994A8 and 02099468 animate the wireless signal icon. Scene entry only
// creates it when save+0x10AA is 2, a linked battle. The level is 0 to 3.
struct SignalIcon {
    unsigned level = 0;
    uint32_t script = 0;

    void show(unsigned strength) {
        // 0209B364. The four animation scripts are not stored in order.
        static constexpr uint32_t scripts[] = {0x02099744, 0x02099764, 0x02099754, 0x02099734};
        level = strength;
        script = scripts[strength & 3];
    }
    // Returns true when the animation has to restart.
    bool update(unsigned strength) {
        if (strength == level) return false;
        show(strength);
        return true;
    }
};

} // namespace spectrobes::ultimate
