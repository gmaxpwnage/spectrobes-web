#pragma once

#include <cstdint>

// The lab and mobile lists show five models per page (ASUE, ARM9 overlay 6).
// Turning a page moves the camera past the edge, changes the models there and
// comes back from the other side.
namespace spectrobes::title {

struct PageScroll {
    enum class Event {
        none,
        waiting,    // Off screen while the next models are still loading.
        changePage, // Off screen, so the models can be replaced.
        arrived,
    };
    static constexpr int step = 4915, restEye = -9 * 4096, restTarget = 9216;

    int32_t eyeY = 0, targetY = 0;
    bool resting = false;

    // 020AE1A0 and 020B3E0C, when the screen opens.
    Event enter(bool up) {
        move(up ? step : -step);
        if (up ? eyeY < restEye : eyeY > restEye) return Event::none;
        return settle();
    }

    // 020AE288 and 020B3EF4. A direction of 1 moves the camera up and -1 down.
    Event turn(int direction, bool loading) {
        const bool farBelow = eyeY <= -24 * 4096;
        move(direction * (farBelow ? 2 * step : step));
        if (direction != 1 && direction != -1) return Event::none;
        const bool up = direction == 1;
        if (resting && (up ? eyeY > 4096 : eyeY < -64 * 4096)) {
            if (loading) return Event::waiting;
            eyeY = up ? -64 * 4096 : 4096;
            targetY = eyeY + (restTarget - restEye);
            resting = false;
            return Event::changePage;
        }
        if (!resting && (up ? eyeY >= restEye : eyeY <= restEye)) return settle();
        return Event::none;
    }

private:
    void move(int amount) {
        eyeY += amount;
        targetY += amount;
    }

    Event settle() {
        eyeY = restEye;
        targetY = restTarget;
        resting = true;
        return Event::arrived;
    }
};

} // namespace spectrobes::title
