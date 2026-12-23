#pragma once

#include <array>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>

#include "../core/angles.hpp"
#include "../core/geometry.hpp"

// The ring of models in three screens of the incubator (ASUE, ARM9 overlay 2):
// the four lights (020A4450), the custom parts of a Spectrobe (020A969C) and
// the four chambers (020AC094). The entry in front is the chosen one.
namespace spectrobes::incubator {

class RingMenu {
public:
    enum class Pen : uint8_t { none, down, move, up };
    enum class Event : uint8_t { none, turned, accepted };
    struct Input {
        Pen pen = Pen::none;
        int x = 0, y = 0, movedX = 0; // Movement since the last frame.
        bool left = false, right = false; // Held.
        bool accept = false;
    };
    // The models turn about the Z axis. Then the ring is tilted away from the
    // viewer, except for the chambers.
    struct Layout {
        Vector3 arm{};
        uint16_t tilt = 0;
    };
    struct Circle {
        uint8_t x, y, radius;
        bool contains(int px, int py) const { return std::abs(px - x) <= radius && std::abs(py - y) <= radius; }
    };

    static constexpr int turnSound = 139;
    std::function<void(int)> sound = [](int) {};

    static constexpr unsigned most = 4;
    static constexpr uint16_t frontAngle = 225 * 182, oneTurn = 0xFFFF;
    static constexpr Layout lights{{0x14C0, 0x14C0, -0x3000}, uint16_t(280 * 182)};
    static constexpr Layout parts{{0x4000, 0x4000, 0x1000}, uint16_t(296 * 182)};
    static constexpr Layout chambers{{0x4000, 0x4000, 0x1000}, 0};

    // The lamp of the chamber that was in front folds up in this time (020AC5EC).
    static constexpr uint8_t lampFrames = 23;

    RingMenu(uint8_t entries, uint8_t turnFrames, uint8_t pauseFrames = 0)
        : entries(entries), turnFrames(turnFrames), pauseFrames(pauseFrames) {
        for (uint8_t i = 0; i < entries; ++i) places[i] = i, angles[i] = restingAngle(i);
    }

    uint8_t front() const { return chosen; }
    bool turning() const { return turnsLeft != 0; }
    std::optional<uint8_t> held() const { return touched; } // The entry under the pen.
    uint16_t angle(unsigned entry) const { return angles[entry]; }

    // 020ABC50. The chambers open with more than a full turn, which ends at the
    // one the player was in.
    void open(uint8_t entry) {
        begin(-1, uint8_t(entries + entry));
        chosen = previous = entry;
    }

    // Once per frame. `hit` names the place under the pen, counted from the front.
    template <class HitTest>
    Event update(const Input& input, HitTest&& hit) {
        const auto event = decide(input, hit);
        advance();
        return event;
    }
    // The first half of a frame, for a scene that draws in between.
    template <class HitTest>
    Event decide(const Input& input, HitTest&& hit) {
        if (turnsLeft) finishTurn();
        else if (pause) --pause;
        else if (entries) return choose(input, hit);
        return Event::none;
    }

    // 020A53C0, 020AAF74 and 020AD510
    void advance() {
        if (!direction) return;
        const bool done = ++frame >= turnFrames;
        for (uint8_t i = 0; i < entries; ++i) {
            if (done) places[i] = uint8_t((places[i] + entries + direction) % entries);
            angles[i] = done ? restingAngle(places[i])
                             : uint16_t(angles[i] + direction * (oneTurn / entries / turnFrames));
        }
        if (done) frame = 0, direction = 0;
    }

    // 020A52E8, 020AAE9C and 020AD448
    Vector3 position(unsigned entry, const Layout& layout, const AngleTables& tables) const {
        auto mix = [](int64_t a, int b, int64_t c, int d) { return int32_t((a * b + c * d) >> 12); };
        const int16_t* turned = tables.sinCos + 2 * (angles[entry] >> 4);
        const int16_t* tilted = tables.sinCos + 2 * (layout.tilt >> 4);
        const Vector3 arm = layout.arm;
        const int32_t height = mix(arm.x, turned[0], arm.y, turned[1]);
        return {mix(arm.x, turned[1], arm.y, -turned[0]), mix(height, tilted[1], arm.z, -tilted[0]),
                mix(height, tilted[0], arm.z, tilted[1])};
    }

    // The places of the lights on the touch screen (020A474C).
    static std::optional<uint8_t> lightAt(int x, int y) {
        static constexpr Circle circles[] = {{128, 108, 32}, {184, 86, 24}, {128, 46, 16}, {72, 86, 24}};
        return circleAt(circles, 4, x, y);
    }
    // Those of up to three parts (020A9A30).
    static std::optional<uint8_t> partAt(uint8_t parts, int x, int y) {
        static constexpr Circle circles[3][3] = {{{128, 136, 32}},
                                                 {{128, 136, 24}, {128, 64, 24}},
                                                 {{128, 136, 32}, {192, 72, 24}, {64, 72, 24}}};
        if (!parts || parts > 3) return {};
        return circleAt(circles[parts - 1], parts, x, y);
    }

private:
    uint8_t entries, turnFrames, pauseFrames;
    std::array<uint8_t, most> places{}; // 0 is the front.
    std::array<uint16_t, most> angles{};
    uint8_t chosen = 0, previous = 0, turnsLeft = 0, pause = 0;
    uint16_t frame = 0;
    int8_t direction = 0, way = 0; // `way` stays the same between the steps of a longer turn.
    std::optional<uint8_t> touched;
    int swipe = 0;

    uint16_t restingAngle(unsigned place) const { return uint16_t(frontAngle + oneTurn / entries * place); }

    static std::optional<uint8_t> circleAt(const Circle* circles, uint8_t count, int x, int y) {
        for (uint8_t i = 0; i < count; ++i)
            if (circles[i].contains(x, y)) return i;
        return {};
    }

    // 020A4690, 020A9978 and 020AC30C
    Event begin(int towards, uint8_t times) {
        turnsLeft = times;
        direction = way = int8_t(towards);
        previous = chosen;
        sound(turnSound);
        return Event::turned;
    }

    // 020A43B0, 020A95FC and 020ABF8C
    void finishTurn() {
        if (direction) return;
        if (--turnsLeft) {
            direction = way;
            return;
        }
        chosen = uint8_t((entries - places[0]) % entries);
        if (chosen != previous) pause = pauseFrames;
    }

    template <class HitTest>
    Event choose(const Input& input, HitTest&& hit) {
        auto event = Event::none;
        switch (input.pen) {
        case Pen::none:
            if (input.right) event = begin(1, 1);
            else if (input.left) event = begin(-1, 1);
            if (input.accept) event = Event::accepted;
            break;
        case Pen::down:
            if (const auto place = hit(input.x, input.y)) touched = uint8_t((chosen + *place) % entries);
            break;
        case Pen::move:
            if (touched) swipe = input.movedX;
            break;
        case Pen::up:
            if (touched) event = release(*touched);
            touched.reset();
            swipe = 0;
            break;
        }
        return event;
    }

    // 020A4534, 020A97AC and 020AC1A0. Another entry comes to the front on the
    // shorter way. A swipe counts by the speed of the pen when it leaves.
    Event release(uint8_t entry) {
        if (entry == chosen) {
            if (std::abs(swipe) <= 4) return Event::accepted;
            return begin(swipe < 0 ? -1 : 1, 1);
        }
        const auto distance = uint8_t((entry + entries - chosen) % entries);
        const bool near = distance <= entries / 2;
        return begin(near ? -1 : 1, near ? distance : uint8_t(entries - distance));
    }
};

} // namespace spectrobes::incubator
