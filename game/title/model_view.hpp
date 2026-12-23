#pragma once

#include "controller.hpp"
#include "../core/angles.hpp"

namespace spectrobes::title {

// 020381B0..02038284. Row-vector rotations use the high twelve angle bits.
// Truncation after each product matters at the edges of a touch target.
struct Rotation {
    Triple rows[3];

    static Rotation axis(const AngleTables& angles, int axis, uint16_t angle) {
        const auto* pair = angles.sinCos + 2 * (angle >> 4);
        const int s = pair[0], c = pair[1];
        if (axis == 0) return {{{4096, 0, 0}, {0, c, s}, {0, -s, c}}};
        if (axis == 1) return {{{c, 0, -s}, {0, 4096, 0}, {s, 0, c}}};
        return {{{c, s, 0}, {-s, c, 0}, {0, 0, 4096}}};
    }

    Triple apply(Triple point) const {
        Triple result{};
        for (int col = 0; col < 3; ++col) {
            int64_t sum = 0;
            for (int row = 0; row < 3; ++row) sum += int64_t(point[row]) * rows[row][col];
            result[col] = int32_t(sum / 4096 - (sum % 4096 < 0));
        }
        return result;
    }

    Rotation then(const Rotation& next) const {
        return {{next.apply(rows[0]), next.apply(rows[1]), next.apply(rows[2])}};
    }
};

struct Pose {
    uint16_t pitch = 0, yaw = 0, roll = 0;
    Rotation rotation{};
    Triple scale{}, position{};

    void place(Triple center, const Triple& offset, const Triple& size) {
        position = center;
        position[1] += offset[1];
        position[2] += offset[2];
        for (int i = 0; i < 3; ++i) scale[i] = int(int64_t(size[i]) * 85 / 1000);
    }

    // 020197CC uses XYZ. The spinning layers explicitly use YX instead.
    void orient(const AngleTables& angles, bool spinning) {
        const auto x = Rotation::axis(angles, 0, pitch);
        const auto y = Rotation::axis(angles, 1, yaw);
        rotation = spinning ? y.then(x) : x.then(y).then(Rotation::axis(angles, 2, roll));
    }
};

struct ModelView {
    enum class Layer { foreground, primary, shared, secondary, backdrop };
    struct Item {
        Triple center{};
        Pose primary, secondary;
        uint16_t incline = 0xd548;
        int radius = 4096;
    };
    std::array<Item, 3> items{};
    Pose foreground, shared, backdrop;

    ModelView() {
        shared.pitch = 0x11c6;
        backdrop.pitch = 0x18e2;
        for (auto& item : items) item.secondary.pitch = 0x11c6;
    }

    // The input handler uses the previous draw's center, before the layer
    // offsets that separate the three models at each carousel position.
    bool hit(const Controller& controller, const Camera& camera, int index, Point pen) const {
        const auto& p = items[index].center;
        const auto& extent = controller.hitSize;
        return hitsSlot(camera, {p[0], p[1], p[2]}, {extent[0], extent[1], extent[2]}, pen);
    }

    // 0209F9FC. The shared object is repositioned for each visible item.
    // Submit each pose immediately so the renderer sees the right transform.
    template<class Draw>
    void update(const Controller& controller, const AngleTables& angles, Draw draw) {
        const auto& menu = controller.menu;
        const auto& prompt = menu.prompt;
        const int speed = controller.input.animation;
        if (prompt.foreground.mode != 4) {
            foreground.place({0, 0, prompt.foreground.depth}, {}, prompt.foreground.scale);
            foreground.orient(angles, false);
            draw(Layer::foreground, 0, foreground, 63);
        }
        if (menu.page == 2) return;
        for (int i = 0; i < menu.itemCount && i < 3; ++i) {
            auto& item = items[i];
            const auto& slot = menu.slots[i];
            const auto& model = prompt.models[i];
            const auto orbit = Rotation::axis(angles, 2, slot.angle);
            const auto incline = Rotation::axis(angles, 0, item.incline);
            item.center = incline.apply(orbit.apply({model.x, model.y, item.radius}));
            item.center[1] += slot.pressDepth;
            item.center[2] += model.depth;
            if (!model.hidden) {
                auto& pose = item.primary;
                pose.pitch = slot.tilt;
                pose.yaw += speed * 100;
                pose.orient(angles, true);
                pose.place(item.center, {0, 0x555, 0}, model.scale);
                draw(Layer::primary, i, pose, slot.intensity);
            }
            if (!model.transformMode) {
                shared.orient(angles, true);
                shared.place(item.center, model.position, model.size);
                draw(Layer::shared, i, shared, slot.intensity);
            }
            if (!model.animationMode) {
                item.secondary.orient(angles, false);
                item.secondary.place(item.center, model.savedPosition, model.savedSize);
                draw(Layer::secondary, i, item.secondary, slot.intensity);
            }
        }
        if (!prompt.backdrop.hidden) {
            backdrop.yaw -= speed * 64;
            backdrop.orient(angles, true);
            backdrop.place({0, 0, prompt.backdrop.depth}, {}, prompt.backdrop.scale);
            draw(Layer::backdrop, 0, backdrop, 63);
        }
    }
};

} // namespace spectrobes::title
