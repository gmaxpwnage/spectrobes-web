// Where the player and the partner stand when the map begins (overlay 1). It depends on the scene before it.
#pragma once

#include <cstdint>
#include <cstdlib>
#include <optional>

#include "camera.hpp"
#include "ground.hpp"

namespace spectrobes::map {

struct Arrival {
    // The part of the save that is read. `before` is +122, in the numbers of `Exit`, and `event` is +4.
    struct Saved {
        unsigned before = 0;
        uint16_t event = 0xfffe;
        uint32_t entrance = 0;         // +128: the number of a material of the ground
        Vector3 position{};            // +132
        uint16_t heading = 0;          // +2172
        Vector3 eye{}, target{};       // +144 and +156, of the camera
        Vector3 partner{};             // +168
    };
    static constexpr uint16_t none = 0xfffe, opening = 618;
    static constexpr Vector3 besideShip{67584, 12697, -225689};  // 020C8A1C

    Vector3 position{};
    std::optional<uint16_t> heading;  // or as it was
    bool settles = false;             // placed on the ground below, 0209EFB8
    bool keepsPartner = false;        // map+0x48BD: the partner comes from the save, too
    bool clearsSurface = false;       // save+0x87F
    bool visible = true;

    // 020959A8. The middle of the line from the first corner to the middle of the other side, for the first
    // face of the material with this number.
    static std::optional<Vector3> entrance(const Ground& ground, uint32_t number) {
        std::size_t material = 0;
        while (material < ground.materials.size() && ground.materials[material].id != number) ++material;
        if (material == ground.materials.size()) return {};
        for (const auto& region : ground.regions)
            for (const auto& face : region.faces) {
                if (face.material != material) continue;
                const auto middle = [](int a, int b, int c) { return (b + (c - b) / 2 - a) / 2; };
                auto at = face.a;
                // 020968E0. A face that covers half a unit of the map or less gives its corner.
                const auto side = [](Vector3 to, Vector3 from) { return Vector3{to.x - from.x, to.y - from.y, to.z - from.z}; };
                const auto turned = vectorCross({0, -4096, 0}, side(face.c, face.a));
                if (std::abs(int64_t(roundedComponent(vectorDot(side(face.b, face.a), turned)))) > 4096) {
                    at.x += middle(face.a.x, face.b.x, face.c.x);
                    at.z += middle(face.a.z, face.b.z, face.c.z);
                }
                return at;
            }
        return {};
    }

    // 020A0094. `ground` is asked for an entrance and may leave the saved place as it is. The saved place
    // itself changes with it. `position` is the one so far.
    template <class Flag>
    static Arrival player(Saved& saved, Vector3 position, const Ground& ground, Flag&& flag, CameraRig& camera,
                          Field& field) {
        constexpr uint16_t away = 0x7ff8;
        constexpr Vector3 ship{62259, 0, -253952};
        Arrival result;
        result.position = position;
        const auto from = [&](bool turn) {
            result.position = saved.position;
            if (turn) result.heading = saved.heading;
        };
        const auto at = [&](Vector3 place, std::optional<uint16_t> turn) {
            result.position = place, result.heading = turn, result.settles = true;
        };
        // 0209C894. The camera goes to where it was in a single frame.
        const auto restoreView = [&] {
            camera.pan = true;
            camera.remaining = 1;
            camera.destination = {saved.target.x, saved.target.y, saved.target.z + (camera.distance + 4) / 4 * 4096};
        };
        const auto story = [&](unsigned begun, unsigned done) { return flag(begun) && !flag(done); };

        switch (saved.before) {
        case 0: case 1: case 13:
            at(ship, away);
            result.clearsSurface = true;
            break;
        case 3: case 26:  // through an entrance
            if (const auto place = entrance(ground, saved.entrance)) saved.position = *place;
            saved.position.y = 0;
            if (saved.before == 26 && flag(228)) saved.position.z += 7 * 4096;
            at(saved.position, {});
            result.clearsSurface = true;
            break;
        case 14:
            at(saved.position, saved.heading);
            result.clearsSurface = true;
            break;
        case 15:
            if (flag(604)) restoreView();
            from(true);
            break;
        case 16:
            restoreView();
            from(true);
            break;
        case 6: case 7: case 30:
            from(true);
            result.keepsPartner = true;
            break;
        case 4: case 8: case 18: case 19: case 21: case 22: case 23: case 24: case 28: case 29:
            from(true);
            break;
        case 9:
            if (story(161, 162)) at({74547, 0, -150323}, away);
            else at({40960, 0, saved.event == 267 ? -114688 : -98304}, 0);
            break;
        case 10: from(false); break;
        case 11:  // 0209C8E8: back at the shop's view
            from(true);
            field.eye = saved.eye;
            field.shopFocus = saved.target;
            camera.alternate = true;
            result.clearsSurface = true;
            break;
        case 12:
            if (story(196, 197) || story(229, 230) || story(621, 240)) at(ship, away);
            else at({73728, 0, -233472}, {});
            break;
        }
        result.visible = saved.event != opening;
        return result;
    }

    // The game begins with a walk of 240 frames to this place.
    static constexpr Vector3 openingWalk{423116, 79052, -327680};

    // 0209EFB8. Up to the ground, plus a quarter of the model's height, then down if it is more than two tiles
    // below. False if no part of the ground covers the place: the original then takes an old number for the
    // distance.
    static bool settle(Vector3& at, int height, const Ground& ground) {
        if (const auto above = ground.probe(at, true)) at.y += above->coordinates.y + (height >> 2);
        constexpr int unknown = INT32_MIN;
        int depth = unknown;
        if (ground.probe(at, false, &depth)) return true;
        if (depth == unknown) return false;
        at.y += (height >> 2) - depth;
        return true;
    }

    // 020A6B34. Beside the ship in the middle of some parts of the story, else with the player.
    template <class Flag>
    static Vector3 partner(const Saved& saved, Vector3 player, bool kept, Flag&& flag) {
        if (saved.event != none) {
            constexpr uint16_t parts[][2] = {{167, 168}, {181, 182}, {187, 188}, {196, 197}, {207, 208},
                                             {226, 228}, {229, 230}, {621, 240}, {257, 622}};
            for (const auto& [begun, done] : parts)
                if (flag(begun) && !flag(done)) return besideShip;
        }
        return kept ? saved.partner : player;
    }
};

} // namespace spectrobes::map
