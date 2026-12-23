#pragma once

#include "../game/graphics/scene_camera.hpp"
#include "../game/title/moving_cameras.hpp"
#include "../game/title/page_scroll.hpp"
#include <cassert>
#include <cstring>
#include <vector>

namespace scene_camera_test {
using namespace spectrobes;

inline void testSceneCamera() {
    // Only the angles 0 and the default tilt are looked up here.
    std::vector<int16_t> table(8192);
    table[1] = 4096;
    table[1120] = 3102;
    table[1121] = 2675;
    table[682] = 2046;
    table[683] = 3548;
    const AngleTables angles{nullptr, table.data()};
    auto camera = SceneCamera::defaults(angles);
    assert(camera.eye.x == 0 && camera.eye.y == 6204 && camera.eye.z == 5350 && camera.up.y == 4096);

    camera.orbit.pitch = 63 * 256 - 10;
    camera.steer(64 | 32 | 256);
    assert(camera.orbit.pitch == 63 * 256 && camera.orbit.yaw == -256 && camera.orbit.radius == 7936);
    camera.orbit.radius = 4100;
    camera.steer(256);
    assert(camera.orbit.radius == 4096);

    assert(!sceneCamera(3, 0x02000000, angles));
    const auto shop = sceneCamera(3, 0x02099AF4, angles);
    assert(shop && shop->eye.z == 40960 && shop->eye.y == 0);
    assert(sceneCamera(2, 0x0209D690, angles)->lens.sine == 2046);
    assert(sceneCamera(11, 0x0209BA98, angles)->target.y == 8 * 4096);

    // A full page turn passes the edge once and ends where it began.
    title::PageScroll scroll{title::PageScroll::restEye, title::PageScroll::restTarget, true};
    using Event = title::PageScroll::Event;
    int changes = 0, ticks = 0;
    for (Event event = Event::none; event != Event::arrived; ++ticks) {
        event = scroll.turn(1, false);
        changes += event == Event::changePage;
        assert(ticks < 100);
    }
    assert(changes == 1 && scroll.eyeY == -36864 && scroll.targetY == 9216);
}

#ifdef REFERENCE_TEST
// The record as the original lays it out, from the projection type at +0 to
// the up vector at +0x5C.
inline void read(const uint8_t* in, SceneCamera& c) {
    std::memcpy(&c.type, in, 4);
    std::memcpy(&c.orbit, in + 6, 6);
    std::memcpy(&c.orbit.radius, in + 12, 4);
    std::memcpy(&c.lens, in + 16, 24);
    std::memcpy(&c.box, in + 40, 28);
    std::memcpy(&c.eye, in + 68, 12);
    std::memcpy(&c.target, in + 80, 12);
    std::memcpy(&c.up, in + 92, 12);
}
inline void write(const SceneCamera& c, uint8_t* out) {
    std::memcpy(out, &c.type, 4);
    std::memcpy(out + 6, &c.orbit, 6);
    std::memcpy(out + 12, &c.orbit.radius, 4);
    std::memcpy(out + 16, &c.lens, 24);
    std::memcpy(out + 40, &c.box, 28);
    std::memcpy(out + 68, &c.eye, 12);
    std::memcpy(out + 80, &c.target, 12);
    std::memcpy(out + 92, &c.up, 12);
}
// Updates the record in place and returns the view and projection matrices.
extern "C" bool sceneCameraApply(uint8_t* record, const int16_t* sinCos, uint16_t held, int32_t* out) {
    SceneCamera c;
    read(record, c);
    CameraBuilder builder;
    c.apply(builder, {nullptr, sinCos}, held);
    write(c, record);
    Camera result;
    if (!builder.build({0, 0, 255, 191}, result)) return false;
    for (const auto& row : result.view) for (int v : row) *out++ = v;
    for (const auto& row : result.projection) for (int v : row) *out++ = v;
    return true;
}
extern "C" void placeBackground(float x, float y, SceneCamera* camera) {
    *camera = title::backgroundCamera(x, y, *camera);
}
// v: yaw, position, focus, last eye, two shots, raise, close-up, then the
// subject's position, pitch and yaw.
extern "C" void placeStaffCamera(int mode, int* v, const int16_t* sinCos, SceneCamera* camera) {
    title::StaffCamera staff;
    staff.yaw = uint16_t(v[0]);
    std::memcpy(&staff.position, v + 1, 36);
    std::memcpy(&staff.close, v + 10, 24);
    staff.raise = v[16], staff.closeUp = v[17];
    const title::StaffCamera::Subject subject{{v[18], v[19], v[20]}, uint16_t(v[21]), uint16_t(v[22])};
    *camera = staff.place(title::StaffCamera::Mode(mode), subject, {nullptr, sinCos}, *camera);
    v[0] = staff.yaw;
    std::memcpy(v + 1, &staff.position, 36);
}
extern "C" void steerViewer(unsigned held, SceneCamera* camera) { steerViewer(*camera, uint16_t(held)); }
extern "C" int scrollPage(int* v, int entering, int direction, int loading) {
    title::PageScroll scroll{v[0], v[1], bool(v[2])};
    const auto event = entering ? scroll.enter(direction) : scroll.turn(direction, loading);
    v[0] = scroll.eyeY;
    v[1] = scroll.targetY;
    v[2] = scroll.resting;
    return int(event);
}
extern "C" bool sceneCameraSetup(unsigned overlay, uint32_t setup, const int16_t* sinCos, uint8_t* record) {
    const auto c = sceneCamera(overlay, setup, {nullptr, sinCos});
    if (c) write(*c, record);
    return c.has_value();
}
#endif
} // namespace scene_camera_test
