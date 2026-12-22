#pragma once

#include "actor.hpp"
#include "camera.hpp"
#include <optional>

namespace spectrobes::battle {

// Several effects face the camera at a prescribed height. Each handler
// has its own constant, in the same 20.12 units as the actor position.
inline std::optional<int> effectHeight(uint32_t tag) {
    switch (tag) {
        case 0x020B4190: case 0x020B41C0: return 0;
        case 0x020B3128: return 3434;
        case 0x020AD330: return 17408;
        case 0x020AB6B4: return 17933;
        case 0x020AB578: return 21819;
        case 0x020AB68C: return 21997;
        case 0x020ACFEC:
        case 0x020AB49C: return 22528;
        case 0x020AB700: return 22671;
        case 0x020AB4C0: return 24576;
        case 0x020AE8B4:
        case 0x020AE7A4: return 29844;
        case 0x020ADB18: return 32768;
        case 0x020B2D0C: return 36864;
        case 0x020AD534:
        case 0x020AD494: return 40058;
        case 0x020ADAE0:
        case 0x020AB670:
        case 0x020B0C90: return 40960;
        case 0x020AB5B8: return 44610;
        case 0x020AB554: return 46080;
        case 0x020AB598: return 53954;
        case 0x020AB6DC: return 57344;
        case 0x020AB620:
        case 0x020AB5F8: return 59688;
        case 0x020AB530:
        case 0x020B1D6C: return 61440;
        case 0x020AB84C:
        case 0x020AB828:
        case 0x020AB770:
        case 0x020AB74C:
        case 0x020AB728:
        case 0x020AB50C: return 65536;
        case 0x020AB4E4: return 69200;
        case 0x020AB648: return 69839;
        case 0x020AB5D8: return 83016;
        case 0x020B59DC: return 83992;
        default: return {};
    }
}

inline int projectileSpeed(uint32_t tag) {
    switch (tag) {
        case 0x020B3BAC: return 1;
        case 0x020AF804: return 2;
        case 0x020B2C34:
        case 0x020B24F4:
        case 0x020B0398:
        case 0x020B0348:
        case 0x020B01F8: return 4;
        case 0x020B3D60:
        case 0x020B2850:
        case 0x020B2664:
        case 0x020B16F0:
        case 0x020B0C20:
        case 0x020B05E0:
        case 0x020AFC14:
        case 0x020AFB40:
        case 0x020AFA84:
        case 0x020AF900:
        case 0x020AEFEC:
        case 0x020AEF88: return 8;
        case 0x020AC2AC:
        case 0x020AC11C: return 16;
        default: return 0;
    }
}

// 020A1FF0 is used both at spawn time and in per-frame callbacks.
inline void faceCamera(Actor& actor, const CameraRig& camera) {
    actor.rotation[0].angle = camera.orbit.yaw * 4096;
    actor.rotation[1].angle = -camera.orbit.pitch * 4096;
}

// 020B41E4. This attached effect follows the owner's collision radius.
// Its model flags change on the frame the enemy can use a charged action.
inline void updateEnemyRing(Actor& ring, int radius, int hp, unsigned age, const int32_t* scales) {
    if (scales) ring.scale.x = ring.scale.y = scales[(radius >> 12) & 15];
    ring.modelFlags = age == 360 ? 0 : 4;
    if (!hp) ring.retire = true;
}

inline bool updateEffect(uint32_t tag, Actor& actor, const CameraRig& camera, MovementTables tables) {
    if (!tag) return true;
    // Upright sprites follow the camera yaw but keep their own pitch.
    switch (tag) {
        case 0x020ABA70: case 0x020AF7E0: case 0x020AF8D4: case 0x020B0E40:
        case 0x020B1E0C: case 0x020B25D8: case 0x020B29A4: case 0x020B2B94:
        case 0x020B2FE4: case 0x020B39E8: case 0x020B4150: case 0x020B5558:
        case 0x020B5790:
            actor.rotation[0].angle = camera.orbit.yaw * 4096;
            return true;
    }
    const auto height = effectHeight(tag);
    // These three wrappers copy the owner's yaw before tail-calling
    // 020A1FF0, which immediately overwrites it with the camera yaw.
    if (tag == 0x020A1FF0 || tag == 0x020AE9C4 || tag == 0x020AEAA4 ||
        tag == 0x020B1014 || height) {
        faceCamera(actor, camera);
        if (height) actor.altitude = *height;
        return true;
    }
    if (const int speed = projectileSpeed(tag)) {
        const int angle = actor.direction >> 18;
        actor.velocity = {tables.sin(angle) * speed, tables.sin(angle + 256) * speed};
        return true;
    }
    return false;
}

} // namespace spectrobes::battle
