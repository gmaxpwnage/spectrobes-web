// What stands in the rooms besides their own models (overlay 1): the beam that takes the player away, the
// rings around it, and the older device. 0209C5C4 finds a room's three routines in the tables at 020D4764.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "../core/geometry.hpp"
#include "rolling_floor.hpp"

namespace spectrobes::map {

struct RoomScenery {
    static constexpr unsigned newDevices = 228;  // the event after which rings replace the devices
    static constexpr unsigned gateOpened = 0x269;

    enum class Kind : uint8_t {
        device,  // 020AEE44, 020AE9E0 and 020AEB24
        gate,    // 020AF098; the rest as above
        rings,   // 020AEB70, 020AEAE4 with 020AE910, and 020AEA64
        beam     // 020AE6D4, 020AE638 with 020AE5A4, and 020AE51C
    };
    enum class When : uint8_t { always, before, after };
    struct Piece {
        Kind kind;
        When when;
        Vector3 at;
        uint16_t turn = 0;
    };
    // Parts of the room's own model that are not drawn, by their materials
    struct Hidden {
        uint8_t material;
        uint16_t event;
        bool set;  // hidden once the event has happened, or until then
    };

    std::vector<Piece> pieces;
    std::vector<Hidden> hidden;
    // Room 3300 frees the rings but forgets the beam's memory (020ADF34).
    bool leaksBeam = false;

    // `room` holds the planet, the area from 1 and eight times the room. Overlay 2's display uses the room it
    // stands for (planet 8).
    static RoomScenery of(uint16_t room) {
        constexpr auto device = Kind::device, gate = Kind::gate, rings = Kind::rings, beam = Kind::beam;
        constexpr auto always = When::always, before = When::before, after = When::after;
        // The usual three: a device before the event, the rings and their beam after it
        const auto replaced = [&](Vector3 old, uint16_t turn, Vector3 ring, int lower = 8192) {
            RoomScenery room;
            room.pieces = {{device, before, old, turn}, {rings, after, ring},
                           {beam, after, {ring.x, ring.y - lower, ring.z}}};
            return room;
        };
        const auto only = [&](Vector3 at) { return RoomScenery{{{beam, always, at}}, {}}; };
        switch (room & 0xFFF8) {
        case 0x1100: return replaced({741376, 73728, -425984}, 0x9F40, {651264, 77824, -344064});  // 020AE2D0
        case 0x1108: return {{}, {{12, 191, true}}};                                               // 020AE218
        case 0x2200: return replaced({669696, 20480, -155648}, 0x7FF8, {675840, 28672, -147456});  // 020AE1A0
        case 0x3100: return replaced({835584, 24576, -229376}, 0x7FF8, {811008, 28672, -245760});  // 020AE0BC
        case 0x3300: {                                                                             // 020ADFA0
            auto scenery = replaced({204800, 118784, -581632}, 0, {278528, 122880, -581632});
            scenery.hidden = {{10, 241, true}}, scenery.leaksBeam = true;
            return scenery;
        }
        case 0x3308:  // 020ADE8C
            return {{}, {{7, 243, true}, {8, 243, true}, {15, 243, true}, {9, 244, true}, {10, 244, true}, {16, 244, true}}};
        case 0x3400:  // 020ADDC4
            return {{}, {{11, 497, true}, {12, 501, true}, {13, 505, true}, {10, 616, true}, {14, 616, true}}};
        case 0x4100: return replaced({170123, 57286, -238153}, 0, {188416, 61440, -208896});       // 020ADD48
        case 0x4108: return replaced({975388, 60104, -439013}, 0x7FF8, {970752, 63488, -385024});  // 020ADC5C
        case 0x4128: return only({532480, 94208, -548864});                                        // 020ADBCC
        case 0x4208: return replaced({278528, 122880, -229376}, 0x7FF8, {266240, 131072, -217088});  // 020ADB34
        case 0x4300: return only({688128, 40960, -602112});                                        // 020ADAA4
        case 0x4308: return only({294912, 32768, -491520});                                        // 020ADA60
        case 0x4400: return only({221184, 40960, -110592});                                        // 020ADA1C
        case 0x4408:                                                                               // 020AD968
            return {{{device, after, {221184, 40960, -483328}, 0xC004}, {beam, always, {221184, 40960, -110592}}}, {{1, 542, true}}};
        case 0x5100: return replaced({643072, 61440, -22528}, 0x7FF8, {577536, 63488, -22528}, 0);   // 020AD864
        case 0x5200: return replaced({1097728, 60211, -409600}, 0x7FF8, {1024000, 65536, -421888});  // 020AD77C
        case 0x5300: return replaced({1218560, 61440, -663552}, 0x7FF8, {1130496, 65536, -667648});  // 020AD694
        case 0x6100:                                                                                 // 020AD5E4
            return {{{rings, always, {516096, 167936, -401408}}, {beam, always, {516096, 167936, -401408}}}, {}};
        case 0x6108:                                                                                 // 020AD58C
        case 0x6110: return only({233472, 59392, -614400});                                          // 020AD548
        case 0x6200: return only({589824, 104448, -319488});                                         // 020AD504
        case 0x6208: return only({147456, 104448, -319488});                                         // 020AD404
        case 0x6300:                                                                                 // 020AD43C
            return {{{gate, always, {380928, 73728, -1091584}}}, {{9, 591, false}, {10, 594, false}, {7, 232, true}}};
        case 0x7100:                                                                                 // 020AD3A0
            return {{{rings, always, {364544, 104448, -544768}}, {beam, always, {364544, 96256, -544768}}}, {}};
        default: return {};
        }
    }

    // 020AE380, for room 0108: parts of its model by name, each with the event that shows or hides it.
    struct Named {
        const char* material;
        uint16_t event;
        bool shown;  // after the event, or before it
    };
    static constexpr Named machines[] = {{"P0A1b_mac_y", 0x271, true}, {"P0A1b_mac_x", 0x26F, true},
                                         {"P0A1b_mac_z", 160, true}, {"P0A1b_mac_w", 624, true},
                                         {"P0A1b_man", 158, false}};
};

// The pieces of a room while the player is there
struct Scenery {
    using Kind = RoomScenery::Kind;
    // Files of the archive at 020D4970: the models, what moves them and the picture
    static constexpr std::array<uint16_t, 3> ringFiles{167, 167, 165}, beamFiles{166, 163, 164};
    static constexpr std::array<uint16_t, 2> deviceFiles{125, 122}, gateFiles{126, 123}, openGateFiles{127, 124};
    static constexpr int beamSound = 10, firstScale = 0x333;  // frames before the end; a fifth of the size

    struct Standing {
        bool present = false;
        Vector3 at{}, shown{};   // on the flat map, and where it is drawn on the rolling floor
        uint16_t turn = 0;
    };
    Standing device, rings, beam;
    std::array<Vector3, 2> ringPlaces{};
    std::array<uint16_t, 2> ringTurns{};
    Vector3 foot{};           // +0x4780, where the floor carries a device: 25 tiles behind it
    int beamFrame = 4;        // the beam's clip stands on its fourth frame until it opens
    int beamScale = firstScale;
    uint16_t beamTilt = 0;

    // `sine` is the table at 0206F47C, sine and cosine by turns, for 4,096 directions.
    template <class Flag>
    void enter(const RoomScenery& room, const int16_t* sine, Flag&& flag, std::vector<unsigned>& hidden) {
        *this = {};
        for (const auto& part : room.hidden)
            if (flag(part.event) == part.set) hidden.push_back(part.material);
        for (const auto& piece : room.pieces) {
            if (piece.when != RoomScenery::When::always && flag(RoomScenery::newDevices) != (piece.when == RoomScenery::When::after))
                continue;
            const Standing standing{true, piece.at, piece.at, piece.turn};
            if (piece.kind == Kind::beam) beam = standing;
            else if (piece.kind == Kind::rings) {
                rings = standing;
                ringPlaces = {piece.at, Vector3{piece.at.x, piece.at.y + 8192, piece.at.z}};
            } else {
                device = standing;
                const auto* turned = sine + 2 * (piece.turn >> 4);
                foot = {piece.at.x + fixedProduct(turned[1], -102400), piece.at.y, piece.at.z + fixedProduct(turned[0], -102400)};
            }
        }
    }

    // `floor(z)` is RollingFloor::offset. `leaving` is the time until the player is gone, once the beam has
    // taken hold and no text is open. The result tells when the beam's sound starts.
    template <class Floor>
    bool update(std::optional<int> leaving, Floor&& floor) {
        if (device.present) {
            const auto offset = floor(foot.z);
            device.shown = {device.at.x, device.at.y + offset.y, device.at.z + offset.z};
        }
        if (rings.present) {
            ringTurns[0] = uint16_t(ringTurns[0] + 91), ringTurns[1] = uint16_t(ringTurns[1] - 91);
            const auto offset = floor(rings.at.z);
            for (int i = 0; i < 2; ++i)
                ringPlaces[unsigned(i)] = {rings.at.x, rings.at.y + offset.y + 8192 * i, rings.at.z + offset.z};
            rings.shown = ringPlaces[0];
        }
        if (!beam.present) return false;
        if (leaving && *leaving <= beamSound) {
            beamFrame = 0;
            if (beamScale < 4096) beamScale += 204;
        }
        const auto offset = floor(beam.at.z);
        beam.shown = {beam.at.x, beam.at.y + offset.y, beam.at.z - offset.z};  // the other way than the rest
        beamTilt = offset.angle;
        return leaving == beamSound;
    }
};

} // namespace spectrobes::map
