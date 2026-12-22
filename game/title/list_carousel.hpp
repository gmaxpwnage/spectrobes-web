#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "menu_input.hpp"

// The ring of models on each page of the lab and mobile lists (ASUE, ARM9
// overlay 6). Slot 0 never has a model. Addresses give the lab function first,
// then the mobile one.
namespace spectrobes::title {

struct ListCarousel {
    static constexpr int slotCount = 5, none = slotCount;
    static constexpr int degree = 182, quarterTurn = 270;
    static constexpr int tenDegrees = 1820;
    static constexpr int restRadius = 0x4999, pressDepth = 2354;
    static constexpr int ringSpeed = 8192, labelSpeed = 1024;

    // The label under the front model unrolls when it arrives there.
    struct Label {
        bool playing = false;
        int32_t rate = 0, frame = 0;
    };
    struct Slot {
        bool present = false;
        int16_t index = 0; // Place in the ring. 0 is the front.
        uint16_t angle = 0;
        int32_t radius = restRadius;
        Label label;
    };
    enum class Motion : uint8_t { begin, turning, settled };
    enum class Event { none, turnStarted, chosen };

    // What each slot of a page leads to. The focus skips unused slots.
    using Links = std::array<int, slotCount>;
    static constexpr int unused = 7;

    std::array<Slot, slotCount> slots{};
    Links links{};
    int32_t unrolledFrame = 24576; // 32768 in the mobile list.
    bool silentNudge = false;      // Only the lab plays a sound on leaving.

    int itemCount = 0;
    int16_t stepFrames = 0, frontAngle = quarterTurn;
    Motion motion = Motion::begin;
    int16_t frames = 0, velocity = 0, steps = 0, speed = 0;
    int16_t turnDirection = 0, tapDirection = 0;

    int selected = 0, front = none, rolling = none;
    bool rollUp = false, unroll = false;
    int focused = 0, next = 0;
    int32_t ringRate = -ringSpeed;

    Point origin{255, 255}, pen{255, 255};
    bool dragging = false, pending = false, holdingFront = false;

    // 020AFCA0 and 020B5898, then 020AF10C and 020B4D00. A new page starts
    // half a step off, so that it can turn into place.
    void open(int items) {
        itemCount = items;
        frontAngle = int16_t(items == 2 ? quarterTurn : quarterTurn - 360 / (2 * items));
        const int spacing = 65536 / items;
        stepFrames = int16_t(spacing / tenDegrees);
        uint16_t angle = uint16_t(frontAngle * degree);
        int16_t index = 0;
        for (auto& slot : slots) {
            if (!slot.present) continue;
            slot.index = index++;
            slot.angle = angle;
            slot.radius = restRadius;
            slot.label.playing = false;
            slot.label.frame = 0;
            angle = uint16_t(angle - spacing);
        }
        front = rolling = none;
        rollUp = unroll = false;
        next = focused;
        reset();
    }

    // 020AE630 and 020B422C. Turns the page's starting item to the front.
    // Returns true once input can begin.
    bool arrive(int item, Event& event) {
        event = Event::none;
        if (motion != Motion::settled && !frames) {
            const bool aligned = frontAngle == quarterTurn;
            steps = int16_t(aligned ? item - 1 : item);
            const int distance = stepFrames * steps - stepFrames / 2;
            if (!steps && aligned) {
                frames = 1;
                tapDirection = velocity = 0;
            } else {
                tapDirection = aligned ? -1 : 1;
                frames = int16_t(aligned ? 2 * distance : distance);
                velocity = tenDegrees;
                turnDirection = tapDirection;
                speed = 1;
            }
            focused = 1;
        }
        if (frames > 0) event = advance();
        if (motion != Motion::settled) return false;
        motion = Motion::begin;
        return true;
    }

    // 020AE0A0 and 020B3D0C. Rolls up the label before the page changes.
    // Returns true when the camera can move on.
    bool leave(Event& event) {
        event = Event::none;
        if (motion == Motion::begin) {
            ringRate = -ringSpeed;
            frames = 1;
            if (frontAngle != quarterTurn) {
                front = rolling = none;
            } else if (itemCount != 2) {
                tapDirection = turnDirection = steps = speed = 1;
                velocity = 0;
            }
            rollUp = true;
        }
        if (motion != Motion::settled) event = advance();
        else rollLabel();
        focused = 0;
        return motion == Motion::settled && rolling == none;
    }

    // 020AE9AC and 020B45A0. `ready` is false while a dialog or the other
    // screen has control. The other screen can press `remoteSlot` itself.
    template<class HitTest>
    Event input(const Input& input, bool ready, int remoteSlot, HitTest hit) {
        if (pending) {
            ringRate = ringSpeed;
            commit();
            reset();
            unrollLabel();
        }
        pen = input.pen;
        Event event = Event::none;
        if (ready && rolling == none && motion == Motion::begin) {
            if (input.touched) press(hit);
            if (frames <= 0 && !speed) {
                if (dragging) swipe();
                else if (input.held & 0x30) turn(input.held & 0x20 ? 1 : -1, 1);
            }
            if (input.released && frames <= 0 && dragging) event = release();
        } else if (remoteSlot != none && !dragging) {
            selected = remoteSlot;
            slots[selected].radius -= pressDepth;
            dragging = true;
        }
        rollLabel();
        if (frames > 0) event = advance();
        return event;
    }

    // 020AEFD4 and 020B4BC8. Rolls up the label of the slot that was in front.
    void rollLabel(bool changingPage = false) {
        if (rolling == none) return;
        const int rate = changingPage ? 2 * labelSpeed : labelSpeed;
        auto& label = slots[rolling].label;
        if (rollUp) {
            label.rate = -rate;
            label.frame = unrolledFrame;
            rollUp = false;
        } else if (label.frame <= rate) {
            label.playing = false;
            rolling = none;
        }
    }

private:
    void reset() {
        origin = {255, 255};
        slots[selected].radius = restRadius;
        selected = 0;
        turnDirection = steps = velocity = speed = 0;
        pending = dragging = false;
        motion = Motion::begin;
    }

    void turn(int direction, int count) {
        tapDirection = turnDirection = int16_t(direction);
        steps = int16_t(count);
        frames = int16_t(stepFrames * steps);
        velocity = tenDegrees;
        speed = 1;
    }

    template<class HitTest>
    void press(HitTest hit) {
        constexpr int left = 0x3ffc, right = 0xbff4;
        for (int i = 1; i < slotCount; ++i) {
            auto& slot = slots[i];
            if (!slot.present || !hit(i, pen)) continue;
            slot.radius -= pressDepth;
            selected = i;
            origin = pen;
            dragging = true;
            if (slot.angle == uint16_t(frontAngle * degree)) tapDirection = 0;
            else if (slot.angle < left || slot.angle > right) tapDirection = 1;
            else if (slot.angle < right) tapDirection = -1;
            if (!tapDirection) holdingFront = true;
        }
    }

    // The distance is negative here, unlike in the title menu. A drag of 70
    // pixels or more within one frame therefore cancels the turn, and only
    // the usual slower drag works.
    void swipe() {
        const int dx = pen.x - origin.x;
        if (dx >= -35 && dx <= 35) return;
        turnDirection = dx > 0 ? -1 : 1;
        const int distance = dx * turnDirection;
        const int span = distance / 70 + 1;
        speed = int16_t(std::min(distance / 140 + 1, 3));
        frames = int16_t(stepFrames * span);
        velocity = int16_t(tenDegrees * speed);
        steps = int16_t(speed * span);
        if (pen.y <= 72) turnDirection = int16_t(-turnDirection);
    }

    Event release() {
        const bool moved = pen.x > origin.x + 20 || pen.x < origin.x - 20 ||
                           pen.y > origin.y + 20 || pen.y < origin.y - 20;
        if (moved || !tapDirection) {
            holdingFront = false;
            pending = true;
            return moved ? Event::none : Event::chosen;
        }
        const int index = slots[selected].index;
        if (tapDirection == -1) turn(-1, index);
        else if (tapDirection == 1) turn(1, itemCount - index);
        return Event::none;
    }

    Event advance() {
        switch (motion) {
        case Motion::begin: return begin();
        case Motion::turning: step(); break;
        case Motion::settled: settle(); break;
        }
        return Event::none;
    }

    // 020ADA4C and 020B3634
    Event begin() {
        ringRate = -ringSpeed;
        rolling = front;
        tapDirection = 255;
        next = focused;
        focused = 0;
        motion = Motion::turning;
        holdingFront = false;
        return silentNudge && frames == 1 ? Event::none : Event::turnStarted;
    }

    // 020AD918 and 020B3500. Fast turns add a full revolution per speed.
    void step() {
        const int revolution = stepFrames * itemCount;
        if (speed >= 2 && frames == revolution) {
            velocity = int16_t(tenDegrees * --speed);
            frames = int16_t(frames + revolution);
            steps = int16_t(steps + itemCount);
        }
        for (auto& slot : slots) slot.angle = uint16_t(slot.angle - velocity * turnDirection);
        if (--frames) return;
        motion = Motion::settled;
        settle();
    }

    // 020AD774 and 020B335C
    void settle() {
        frontAngle = quarterTurn;
        pending = rollUp = true;
        for (int i = 0; i < steps % itemCount; ++i) {
            if (turnDirection < 0) {
                next = (next + 1) % slotCount;
                if (!links[next] || links[next] == unused) next = 1;
            } else {
                do next = next <= 1 ? slotCount - 1 : next - 1;
                while (links[next] == unused);
            }
        }
        focused = next;
    }

    // 020AFAEC and 020B56E4
    void commit() {
        const int spacing = 65536 / itemCount;
        for (int i = 0; i < slotCount; ++i) {
            auto& slot = slots[i];
            if (!slot.present) continue;
            int index = (slot.index + turnDirection * steps) % itemCount;
            if (index < 0) index += itemCount;
            slot.index = int16_t(index);
            slot.angle = uint16_t(frontAngle * degree - spacing * index);
            if (index) continue;
            if (front == i) { // It was in front already, so its label stays.
                rolling = none;
                rollUp = false;
            }
            if (frontAngle == quarterTurn) {
                front = i;
                unroll = true;
            }
        }
    }

    // 020AF074 and 020B4C68
    void unrollLabel() {
        if (front == none || !unroll) return;
        slots[front].label.rate = labelSpeed;
        slots[front].label.playing = true;
        unroll = false;
    }
};

// 020AE798, 020AE540 and their helpers. The models come out of the centre and
// the ring under them grows. Both return true when they are done.
struct ListEntrance {
    static constexpr int depthStep = 1177, ringLimit = 1187;

    int32_t depth = 0, ringScale = 0;

    bool appear() {
        const bool ringDone = ringScale + 74 >= ringLimit;
        ringScale = ringDone ? ringLimit : ringScale + 74;
        const bool modelsDone = depth + depthStep >= ListCarousel::restRadius;
        depth = modelsDone ? ListCarousel::restRadius : depth + depthStep;
        return ringDone && modelsDone;
    }

    bool vanish() {
        ringScale = std::max(ringScale - 1184, 0);
        depth = std::max(depth - 16 * depthStep, 0);
        return !ringScale && !depth;
    }
};

} // namespace spectrobes::title
