#pragma once

// The camera that menus, viewers and shops share. Each scene starts from one
// set of defaults and changes a few values.

#include "camera_builder.hpp"
#include "orbit.hpp"
#include <optional>

namespace spectrobes {

struct SceneCamera {
    // The table at 02075CC0. Plain types ignore the scale of their volume.
    // The debug types move with the buttons, and no scene selects them.
    enum class Type : uint32_t {
        perspective, scaledPerspective, frustum, scaledFrustum, orthographic, scaledOrthographic,
        debug, debugAgain,
    };
    struct Lens {
        int sine = 2048, cosine = 3547;  // of half the vertical field of view, 30 degrees
        int aspect = 5461, nearZ = 409, farZ = 1024 * 4096, scale = 4096;
    };
    // Used by the frustum and orthographic types.
    struct Box {
        int top = 3 * 4096, bottom = -3 * 4096, left = -4 * 4096, right = 4 * 4096;
        int nearZ = 409, farZ = 1024 * 4096, scale = 4096;
    };
    Type type = Type::perspective;
    Orbit orbit{8960, 0, 0, 2 * 4096};
    Lens lens{};
    Box box{};
    Vector3 eye{}, target{}, up{0, 4096, 0};

    // 02019590. The defaults look down from about 49 degrees.
    static SceneCamera defaults(const AngleTables& angles) {
        SceneCamera camera;
        camera.orbit.place(camera.target, angles, camera.eye, camera.up);
        return camera;
    }

    // 02018EB8. Up and Down tilt, Left and Right turn, L and R zoom.
    void steer(uint16_t held) {
        constexpr int step = 256, steepest = 63 * 256;
        auto pressed = [&](unsigned button) { return held & button; };
        if (pressed(64)) orbit.pitch = int16_t(std::min(orbit.pitch + step, steepest));
        if (pressed(128)) orbit.pitch = int16_t(std::max(orbit.pitch - step, -steepest));
        if (pressed(32)) orbit.yaw = int16_t(orbit.yaw - step);
        if (pressed(16)) orbit.yaw = int16_t(orbit.yaw + step);
        if (pressed(512)) orbit.radius = std::min(orbit.radius + step, 150 * 4096);
        if (pressed(256)) orbit.radius = std::max(orbit.radius - step, 4096);
    }

    // 02019568
    void apply(CameraBuilder& builder, const AngleTables& angles, uint16_t held = 0) {
        const bool scaled = type == Type::scaledPerspective || type == Type::scaledFrustum ||
                            type == Type::scaledOrthographic;
        switch (type) {
            case Type::frustum:
            case Type::scaledFrustum:
                builder.frustum(box.top, box.bottom, box.left, box.right, box.nearZ, box.farZ,
                                scaled ? box.scale : 4096);
                break;
            case Type::orthographic:
            case Type::scaledOrthographic:
                builder.orthographic(box.top, box.bottom, box.left, box.right, box.nearZ, box.farZ,
                                     scaled ? box.scale : 4096);
                break;
            case Type::debug:
            case Type::debugAgain:
                steer(held);
                orbit.place(target, angles, eye, up);
                [[fallthrough]];
            default:
                builder.perspective(lens.sine, lens.cosine, lens.aspect, lens.nearZ, lens.farZ,
                                    scaled ? lens.scale : 4096);
        }
        builder.lookAt(eye, up, target);
    }
};

// The starting camera of a scene, by overlay and the address of the function
// that sets it up. Battles use battle::CameraRig and continue from there.
inline std::optional<SceneCamera> sceneCamera(unsigned overlay, uint32_t setup, const AngleTables& angles) {
    auto camera = SceneCamera::defaults(angles);
    auto look = [&](Vector3 eye, Vector3 target = {}) {
        camera.eye = eye;
        camera.target = target;
        return camera;
    };
    // Cameras with a fixed position also reset the orbit, though it goes
    // unused.
    auto still = [&](Vector3 eye, Vector3 target = {}, int radius = 3 * 4096) {
        camera.orbit = {0, 0, 0, radius};
        return look(eye, target);
    };
    auto fieldOfView = [&] {  // 30 degrees again, from the sine table
        camera.lens.sine = angles.sinCos[682];
        camera.lens.cosine = angles.sinCos[683];
    };
    auto distant = [&](Vector3 target) {
        fieldOfView();
        camera.lens.farZ = 2048 * 4096;
        return look({target.x, target.y, target.z + 50 * 4096}, target);
    };
    const Vector3 front{0, 0, 10 * 4096};
    const uint32_t key = overlay << 28 | (setup & 0xFFFFFF);
    switch (key) {
        case 0x0096924: return look({0, 0, -4096});
        case 0x10098808:
            fieldOfView();
            return look({0, 0, 4 * 4096});
        case 0x2009D690:
            fieldOfView();
            camera.lens.farZ = 2048 * 4096;
            return look({0, 64 * 4096, 96 * 4096});
        case 0x200A0DC8:
            camera.type = SceneCamera::Type::orthographic;
            camera.box = {6 * 4096, -6 * 4096, -8 * 4096, 8 * 4096, 409, 2048 * 4096};
            return look({0, 0, 1024 * 4096});
        case 0x200A4F14: return still({0, 11072, 4 * 4096});
        case 0x200AD00C: return still({0, -9 * 4096, 10 * 4096}, {0, 9216, 0});
        case 0x200A8384: case 0x300AA9EC:
            return still(front, {}, 8 * 4096);
        case 0x200AAAB0: case 0x200AECD8:
        case 0x30099AF4: case 0x3009B8AC: case 0x3009E034: case 0x300A4070:
            return still(front);
        case 0x300A1054:
            camera.lens.farZ = 2048 * 4096;
            camera.lens.scale = 9830;
            return still(front);
        // Item menus. Four of them set a scale for a type that ignores it.
        case 0x70096A28: case 0x700A2EF0: case 0x700A7F00: case 0x700BF3B8:
            camera.lens.scale = 9830;
            [[fallthrough]];
        case 0x7009D7C8: case 0x700B5268:
            camera.lens.farZ = 2048 * 4096;
            return look({0, 0, 50 * 4096});
        case 0x700A75D0: case 0x700C94B4: case 0x700CC530: case 0x700CD4A0:
            camera.lens.farZ = 2048 * 4096;
            return look({0, -45875, 8 * 4096}, {0, 205, 0});
        case 0x700BE4C4: case 0x700C2BE4:
            camera.type = SceneCamera::Type::orthographic;
            camera.lens.farZ = 2048 * 4096;
            return look({0, 0, 12 * 4096});
        // The excavation field, the awakened Spectrobe from above, and naming.
        case 0x500971A4:
            camera.type = SceneCamera::Type::orthographic;
            camera.box = {39731, -40140, -52428, 52019, 409, 2048 * 4096};
            return look({0, 0, 1024 * 4096});
        case 0x500A727C:
            camera.lens = {1600, 3770, 5461, 409, 2048 * 4096, 9830};
            camera.up = {0, 0, -4096};
            return look({0, 24165, 190874}, {0, 6144, 190874});
        case 0x500AA238:
            camera.lens.farZ = 2048 * 4096;
            camera.lens.scale = 9830;
            return look({0, 15 * 4096, 50 * 4096}, {0, 15 * 4096, 0});
        // Team selection, then the two Spectrobe viewers.
        case 0x80096808: return distant({0, 15 * 4096, 0});
        case 0x800AAD88: return distant({0, 5 * 4096, 0});
        case 0x800ACF14: return distant({20 * 4096, 20 * 4096, 0});
        // Title menu, lab and mobile lists.
        case 0x6009F3C8: case 0x600AF380: case 0x600B4F74: return still(front);
        case 0x600A5238: return look({0, 0, 12 * 4096}); // Card
        // Backup, mobile status, language and Wi-Fi.
        case 0x600AB0E8: case 0x600B8D88: case 0x600CA370: case 0xB009BA98:
            return still({0, 16 * 4096, 28 * 4096}, {0, 8 * 4096, 0});
        case 0x600BEB50: // Cube list
            camera.lens.sine = 1401;
            camera.lens.cosine = 3849;
            [[fallthrough]];
        case 0x600C236C: // Staff roll
            return still({0, 0, 28 * 4096}, {0, 0, -5 * 4096});
        default: return {};
    }
}

// 020AAC6C. X and Y zoom the first Spectrobe viewer. Holding Select lets the
// direction buttons slide it, vertically before horizontally.
inline void steerViewer(SceneCamera& camera, uint16_t held) {
    enum : unsigned { select = 4, right = 16, left = 32, up = 64, down = 128, x = 1024, y = 2048 };
    auto slide = [&](int across, int along) {
        camera.eye.x += across, camera.target.x += across;
        camera.eye.y += along, camera.target.y += along;
    };
    if (held & x) camera.eye.z += 2048;
    if (held & y) camera.eye.z -= 2048;
    if (!(held & select)) return;
    if (held & up) slide(0, -4096);
    else if (held & down) slide(0, 4096);
    if (held & left) slide(4096, 0);
    else if (held & right) slide(-4096, 0);
}

} // namespace spectrobes
