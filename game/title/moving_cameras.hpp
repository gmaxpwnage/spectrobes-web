#pragma once

#include "../graphics/scene_camera.hpp"

// Cameras that move during a scene of the title overlay (ASUE, ARM9 overlay 6).
namespace spectrobes::title {

// 02096CD4. The background scrolls by moving the camera over it. The position
// counts half units from the top left.
inline SceneCamera backgroundCamera(float x, float y, SceneCamera camera) {
    const int32_t across = int32_t(4096.0f * (7.5f - x / 2.0f));
    const int32_t down = int32_t(4096.0f * (0.0f - (5.5f - y / 2.0f)));
    camera.type = SceneCamera::Type::perspective;
    camera.eye = {across, down, 38912};
    camera.target = {across, down, 0};
    return camera;
}

// The staff roll cuts between eight cameras. The table at 020DAF90 lists them
// in this order.
struct StaffCamera {
    enum class Mode { still, chase, lead, behindRaised, behind, attached, window, fixed };
    struct Shot {
        int32_t eyeHeight = 0, targetHeight = 0, distance = 0;
    };
    struct Subject {
        Vector3 position{};
        uint16_t pitch = 0, yaw = 0;
    };

    uint16_t yaw = 0;
    Vector3 position{}, focus{}, lastEye{};
    Shot close, wide;
    int32_t raise = 0;
    bool closeUp = false;

    SceneCamera place(Mode mode, const Subject& subject, const AngleTables& angles, SceneCamera camera) {
        const Shot& shot = closeUp ? close : wide;
        camera.type = SceneCamera::Type::perspective;
        switch (mode) {
        case Mode::still: // 020C8A40
            behind(camera, closeUp ? focus : position, 0, shot, angles);
            break;
        case Mode::chase: // 020C8940
            position = along(subject.position, facing(subject.yaw, angles), -8 * 4096);
            camera.target = subject.position;
            camera.eye = raised(position, wide.eyeHeight);
            break;
        case Mode::lead: { // 020C8830
            const Vector3 ahead = facing(yaw, angles);
            const Vector3 point = along(position, ahead, raise);
            camera.target = raised(point, close.targetHeight);
            camera.eye = raised(along(point, ahead, close.distance), close.eyeHeight);
            break;
        }
        case Mode::behindRaised: // 020C8704
        case Mode::behind: {     // 020C85DC
            Shot used = shot;
            if (closeUp) {
                used.eyeHeight += raise;
                if (mode == Mode::behindRaised) used.targetHeight += raise;
            }
            behind(camera, position, yaw, used, angles);
            break;
        }
        case Mode::attached: // 020C836C
            attach(camera, subject, shot, angles);
            break;
        case Mode::window: // 020C827C
            // A frustum off to one side shows the scene in part of the screen.
            // The distances of the two shots are its near and far planes.
            camera.box = {closeUp ? 4506 : 0, closeUp ? 410 : -4096, -2048, 2048,
                          wide.distance, close.distance, 4096};
            [[fallthrough]];
        case Mode::fixed: // 020C8214
            camera.type = SceneCamera::Type::scaledFrustum;
            camera.eye = position;
            camera.target = focus;
            break;
        }
        return camera;
    }

private:
    static int32_t product(int64_t sum) { return int32_t(sum >> 12); }
    static Vector3 raised(Vector3 point, int32_t height) { return {point.x, point.y + height, point.z}; }
    // 02039484
    static Vector3 along(Vector3 from, Vector3 direction, int32_t distance) {
        return {product(int64_t(direction.x) * distance) + from.x,
                product(int64_t(direction.y) * distance) + from.y,
                product(int64_t(direction.z) * distance) + from.z};
    }
    static const int16_t* sinCos(uint16_t angle, const AngleTables& angles) {
        return angles.sinCos + 2 * (angle >> 4);
    }
    static Vector3 facing(uint16_t yaw, const AngleTables& angles) {
        const auto* turn = sinCos(yaw, angles);
        return {turn[0], 0, turn[1]};
    }
    static Vector3 opposite(Vector3 v) { return {-v.x, -v.y, -v.z}; }

    static void behind(SceneCamera& camera, Vector3 base, uint16_t yaw, const Shot& shot,
                       const AngleTables& angles) {
        camera.target = raised(base, shot.targetHeight);
        camera.eye = raised(along(base, opposite(facing(yaw, angles)), shot.distance), shot.eyeHeight);
    }

    // The close camera looks from the side. The wide one follows behind and
    // tilts with the subject, like a camera mounted on a ship.
    void attach(SceneCamera& camera, const Subject& subject, const Shot& shot, const AngleTables& angles) {
        yaw = subject.yaw;
        position = subject.position;
        const auto* turn = sinCos(yaw, angles);
        Vector3 direction{turn[1], 0, -turn[0]}, up{0, 4096, 0};
        if (!closeUp) {
            const auto* tilt = sinCos(subject.pitch, angles);
            direction = {product(-int64_t(tilt[1]) * turn[0]), tilt[0], product(-int64_t(tilt[1]) * turn[1])};
            up = {product(int64_t(tilt[0]) * turn[0]), tilt[1], product(int64_t(tilt[0]) * turn[1])};
        }
        camera.target = raised(position, shot.targetHeight);
        camera.eye = along(along(position, up, shot.eyeHeight), direction, shot.distance);
        camera.up = up; // Upright again after the camera has been applied.
        if (!closeUp) lastEye = camera.eye;
    }
};

} // namespace spectrobes::title
