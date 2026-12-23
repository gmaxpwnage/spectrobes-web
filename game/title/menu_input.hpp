#pragma once

#include "menu.hpp"
#include "../graphics/camera.hpp"

namespace spectrobes::title {

// 02098814–02098924. Project the center and one offset corner. The
// original uses the pixel results even if a point is outside the viewport.
inline bool hitsSlot(const Camera& camera, Vector3 center, Vector3 extent, Point pen) {
    const auto p = camera.project(center).pixel;
    const auto q = camera.project({center.x + extent.x, center.y + extent.y,
                                   center.z + extent.z}).pixel;
    auto contains = [](int coordinate, int origin, int edge) {
        const int64_t delta = int64_t(edge) - origin;
        const int64_t radius = delta < 0 ? -delta : delta;
        return coordinate >= origin - radius && coordinate < origin + radius;
    };
    return contains(pen.x, p.x, q.x) && contains(pen.y, p.y, q.y);
}

struct Input {
    Point pen{255, 255};
    uint16_t held = 0, pressed = 0;
    bool touched = false, released = false;
    bool down = false;
};

struct MenuInput {
    enum class Motion : uint8_t { begin, turning, settle };
    Motion motion = Motion::begin;
    uint8_t selected = 0, focused = 0;
    int16_t velocity = 0, direction = 0, tapDirection = 0;
    int16_t frames = 0, steps = 0, speed = 0;
    Point origin{255, 255}, pen{255, 255};
    bool pending = false, dragging = false;
    int32_t animation = 0;
    int32_t backX = 0, backY = 0;

    // 0209EBDC. Apply a completed turn before sampling new input. A tap
    // selects the front object or rotates a side object into its place.
    template<class HitTest, class Service>
    void tick(Menu& menu, Input input, HitTest hit, Service& service) {
        if (pending) commit(menu, service);
        pen = input.pen;
        if (menu.page == 2) return;

        if (motion == Motion::begin && input.touched) {
            for (int i = 0; i < menu.itemCount && i < 3; ++i) {
                if (!hit(i, pen)) continue;
                selected = uint8_t(i);
                auto& slot = menu.slots[i];
                slot.pressDepth = -1024;
                slot.intensity = 2;
                origin = pen;
                dragging = true;
                service(Action::blockEffectInput, 1);
                service(Action::pressSlot);
                constexpr int front = 225 * 182;
                if (slot.angle == front) tapDirection = 0;
                else tapDirection = slot.angle > front || slot.angle < 45 * 182 ? -1 : 1;
                break;
            }
        }

        if (frames <= 0 && !speed) {
            if (dragging) swipe(menu);
            else keys(menu, input, service);
        }
        if (input.released && frames <= 0 && dragging) {
            if (pen.x > origin.x + 20 || pen.x < origin.x - 20 ||
                pen.y > origin.y + 20 || pen.y < origin.y - 20) {
                pending = true;
            } else if (!tapDirection) {
                confirm(menu, selected, service);
            } else if (tapDirection != 255) {
                const auto index = menu.slots[selected].index;
                if (tapDirection == -1) steps = index;
                if (tapDirection == 1) steps = int16_t(menu.itemCount - index);
                turn(menu);
            }
        }
        if (frames > 0) animate(menu, service);
        service(Action::updateEffect);
    }

private:
    static constexpr int tenDegrees = 1820;

    template<class Service>
    void confirm(Menu& menu, unsigned item, Service& service) {
        using Stage = Menu::Stage;
        const Stage routes[][3] = {
            {menu.firstAction, Stage::shrink, Stage::secondChoice},
            {Stage::shrink, Stage::shrink, Stage::startExit}
        };
        if (menu.page >= 2 || item >= 3) return;
        pending = true;
        menu.prompt.stage = routes[menu.page][item];
        service(Action::sound, 1, 2);
    }

    template<class Service>
    void keys(Menu& menu, Input input, Service& service) {
        if (input.held & 0x30) {
            tapDirection = input.held & 0x20 ? -1 : 1;
            steps = 1;
            turn(menu);
        } else if (input.pressed & 9) {
            confirm(menu, menu.prompt.counter, service);
        } else if ((input.pressed & 2) && menu.page == 1) {
            pending = menu.back = true;
            menu.prompt.stage = Menu::Stage::shrink;
            service(Action::sound, 1, 3);
            if (menu.prompt.counter == 2) backX = backY = 256 << 16;
        }
    }

    void turn(const Menu& menu) {
        frames = int16_t(menu.prompt.angleStep * steps);
        velocity = tenDegrees;
        direction = tapDirection;
        speed = 1;
    }

    void swipe(const Menu& menu) {
        const int dx = pen.x - origin.x;
        const int distance = dx < 0 ? -dx : dx;
        if (distance <= 35) return;
        const int span = distance / 70 + 1;
        const int multiplier = distance / 140 + 1;
        speed = int16_t(multiplier * std::min(multiplier, 3));
        frames = int16_t(menu.prompt.angleStep * span);
        velocity = int16_t(tenDegrees * speed);
        steps = int16_t(span * speed);
        direction = (dx > 0 ? 1 : -1) * (pen.y > 72 ? 1 : -1);
    }

    // 0209DF08, 0209DE08, 0209DDD0. Long throws add complete
    // revolutions as the carousel slows down.
    template<class Service>
    void animate(Menu& menu, Service& service) {
        if (motion == Motion::begin) {
            tapDirection = 255;
            motion = menu.itemCount <= 1 ? Motion::settle : Motion::turning;
            if (motion == Motion::turning) menu.prompt.spriteStage = SpriteStage::slide;
            animation = -6;
            menu.prompt.current.fill(0);
            menu.prompt.target.fill(2);
            service(Action::sound, 1, 139);
            return;
        }
        if (motion == Motion::turning) {
            const int revolution = menu.prompt.angleStep * menu.itemCount;
            if (speed >= 2 && frames == revolution) {
                velocity = int16_t(tenDegrees * --speed);
                frames = int16_t(frames + revolution);
                steps = int16_t(steps + menu.itemCount);
            }
            for (auto& slot : menu.slots)
                slot.angle = uint16_t(slot.angle + velocity * direction);
            if (--frames) return;
            motion = Motion::settle;
        }
        animation = -1;
        menu.rotation = 225;
        pending = true;
    }

    // 0209F1C0 and 0209F348
    template<class Service>
    void commit(Menu& menu, Service& service) {
        for (int i = 0; i < menu.itemCount && i < 3; ++i)
            menu.slots[i].index = int16_t(menu.slots[i].index + direction * steps);
        menu.layout();
        for (int i = 0; i < 3; ++i) {
            if (!menu.slots[i].index) menu.prompt.counter = focused = uint8_t(i);
        }
        if (steps && menu.page != 2) {
            menu.prompt.current.fill(0);
            menu.prompt.target = {0, 3, 3};
        }
        service(Action::refreshSelection);
        menu.slots[selected].pressDepth = 0;
        menu.slots[selected].intensity = 63;
        origin = {255, 255};
        frames = direction = steps = velocity = speed = 0;
        pending = dragging = false;
        selected = 0;
        motion = Motion::begin;
        menu.prompt.spriteStage = SpriteStage::steady;
        service(Action::blockEffectInput, 0);
    }
};

} // namespace spectrobes::title
