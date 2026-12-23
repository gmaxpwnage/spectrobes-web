// How the people and things on the map are drawn (overlay 1). What they do is in actors.hpp.
#pragma once

#include <cstdint>
#include <cstdlib>

#include "../core/geometry.hpp"
#include "partner.hpp"
#include "rolling_floor.hpp"

namespace spectrobes::map {

struct ActorView {
    static constexpr int sight = 0x19000;       // 25 tiles along the room
    static constexpr int behind = 14 * 4096;
    static constexpr unsigned fixedModel = 24;  // it has no shadow and does not turn with the room

    int alpha = 31;                    // of the model, or of the materials (+748) of a special one
    bool visible = true, shadow = true;
    bool rare = false;                 // +88: far behind the player, moved on every other frame only
    uint16_t shown = 1;                // +120, the clip of the model
    uint16_t spin = 0;                 // +396, for the second part of a special model

    // 020AA128. The model stays on for one frame at 1.
    void fade(int z, int playerZ, bool castsShadow) {
        const int64_t away = distance(z, playerZ);
        if (away >= sight) {
            if (alpha <= 1) visible = shadow = false;
            else --alpha;
        } else {
            visible = true;
            if (castsShadow) shadow = true;
            if (alpha < 31) ++alpha;
        }
        rare = z < playerZ && away >= behind;
    }
    // 020AB17C, for the models of other files. They have no shadow and stay on for one
    // frame at 0.
    void fadeSpecial(int z, int playerZ) {
        const int64_t away = distance(z, playerZ);
        if (away >= sight) {
            if (alpha <= 0) visible = false;
            else --alpha;
        } else {
            visible = true;
            if (alpha < 31) ++alpha;
        }
        rare = z < playerZ && away >= behind;
    }

    struct Placed {
        Vector3 model{}, shadow{};
    };
    // 020AA210. A sixteenth of its height is below the ground.
    static Placed place(Vector3 at, RollingFloor::Offset floor, int height) {
        const Vector3 model{at.x, at.y + floor.y - (height >> 4), at.z + floor.z};
        return {model, {model.x, model.y - 409, model.z - 409}};
    }
    // The clip changes on odd frames, and for the rare ones on even frames.
    bool change(uint16_t clip, bool evenFrame) {
        if (evenFrame != rare || clip == shown) return false;
        shown = clip;
        return true;
    }

    // 020AB264. Special models only rise with the floor, and their second part spins.
    Vector3 placeSpecial(Vector3 at, RollingFloor::Offset floor) {
        spin = uint16_t(spin - 736);
        return {at.x, at.y + floor.y, at.z};
    }

    // 020AAB48. Someone who is spoken to turns to the player: the directions of the partner less one.
    static uint16_t facePlayer(const RadianTable& table, Vector3 at, Vector3 player) {
        return uint16_t(Partner::direction(table, at, player) - 1);
    }

private:
    static int64_t distance(int a, int b) { return std::abs(int64_t(a) - b); }
};

} // namespace spectrobes::map
