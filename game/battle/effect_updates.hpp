#pragma once

#include "effects.hpp"
#include "unit.hpp"

// The updates of single effects in a battle (overlay 4, 020A8320 to 020B6680): 151 functions that a script of an actor
// installs and that run in each frame before the movement. They are built from a few steps.
namespace spectrobes::battle {

// The host has playSound(bank, number) and burst(definition), which starts an actor at the place of this one (020A0558).
template<class Host>
struct EffectUpdate {
    Actor& actor;
    const Unit* owner;                        // +0x2EC
    bool ownerAlive, parentPresent;           // The latter for +0x2E8
    const Unit* target;                       // +0x14
    bool targetAlive;
    const CameraRig& camera;
    MovementTables tables;
    int definitionRadius;                     // +0x70 of its definition
    Host& host;

    bool run(uint32_t tag) {
        uint32_t& count = actor.effectValue;
        switch (tag) {
        // Straight ahead, at a multiple of the table's sine in whole numbers or with its fraction
        case 0x020AD5D0: case 0x020AD68C: case 0x020AECC0: case 0x020AED7C: glide(7); break;
        case 0x020B149C: ahead(1), turnToPath(); break;
        case 0x020AF404: ahead(8), turnToPath(); break;
        case 0x020B1A88: ahead(4), turnToPath(); break;
        case 0x020B0BA0: ahead(4), turnToPath(), actor.offset.y = 0x2000; break;
        case 0x020AD354: case 0x020AD3AC: ahead(8), actor.offset.y = 0xC000; break;
        case 0x020B2DFC: ahead(8), actor.offset.y = 0x18000; break;
        case 0x020ADB3C: case 0x020ADB94: ahead(8), actor.altitude = 0x8000; break;
        case 0x020AE674: case 0x020AE6CC: ahead(8), actor.altitude = 0x2000; break;
        case 0x020B2194: ahead(32), actor.radius = definitionRadius; break;
        case 0x020B230C: ahead(16); if (actor.vertical < 0) actor.rotation[1].angle = 0x8000000; break;
        case 0x020AF12C: ahead(16), untilIdle(); break;
        case 0x020B5A04: face(), glide(14); break;
        case 0x020AD0D8: case 0x020AD148: case 0x020AE354: case 0x020AE3C4: face(), actor.altitude = 0x9400, glide(17); break;
        case 0x020AEE80: case 0x020AEEF8: face(), actor.altitude = 0x9180, glide(17); break;
        case 0x020AE4FC: case 0x020AE604: case 0x020AE7CC: case 0x020AE8DC: case 0x020B29C4: face(), ahead(16); break;
        case 0x020B220C: case 0x020B5C00: case 0x020B5C6C: case 0x020B5CD8: case 0x020B5D44: case 0x020B5DB0: case 0x020B5E1C: case 0x020B2A48: face(), ahead(8); break;
        case 0x020AB94C: case 0x020AC768: face(), ahead(4); break;

        // Along a curve
        case 0x020B3DB4: case 0x020B3E4C: actor.direction -= 0x1800000, spiral(actor.direction); break;
        case 0x020AC080: actor.direction -= 0xE00000, spiral(actor.direction), actor.offset.y = 0x800; break;
        case 0x020B1C20: actor.direction += 0xB00000, spiral(actor.direction - 0x4000000), actor.offset.y = 0x800; break;
        case 0x020ACB80: case 0x020ACC94: case 0x020ADED0: case 0x020ADFE4:
            actor.direction -= 0x1000000, spiral(actor.direction - 0x4000000), actor.altitude = 0x800;
            break;

        // Towards the target
        case 0x020A8320: case 0x020B5A6C: case 0x020B5B40: face(), ahead(8), seek(2); break;
        case 0x020B23AC: face(), ahead(2), seek(2); break;
        case 0x020AE09C: case 0x020AE158:
            ahead(8);
            if (target) steer(), turnToPath();
            break;
        case 0x020ABD88: ahead(2), seek(3); if (actor.lifetime < 8) grow(-0x200); face(); break;
        case 0x020AFD04: ahead(2); if (count > 10) seek(2); turnToPath(), ++count; break;
        case 0x020B0010: ahead(2); if (count > 8) seek(2); turnToPath(), ++count; break;
        case 0x020AFDEC: ahead(4); if (targetAlive) seek(2); turnToPath(), ++count; break;
        case 0x020AFECC: ahead(count > 16 ? 4 : 2); if (count > 10 && targetAlive) seek(2); turnToPath(), ++count; break;

        // At the owner
        case 0x020AC8F0: case 0x020AC9D4: case 0x020ACA94: case 0x020AD8FC: case 0x020AD9BC: case 0x020B1298: case 0x020B20E0: case 0x020B3274:
        case 0x020B3340: case 0x020B33F0: case 0x020B34A0: case 0x020B3A80: case 0x020B3CA8: case 0x020B3F54: case 0x020B4044:
            withOwner();
            break;
        case 0x020B0D28: withOwner(), actor.offset.y = 0x5000; break;
        case 0x020ADCB4: case 0x020ADDC4: for (unsigned i = 0; i < 3; ++i) actor.rotation[i].angle = owner->rotation[i].angle; break;
        case 0x020AC8B4: case 0x020ADC04: withOwner(); if (!parentPresent) actor.retire = true; break;
        case 0x020B19D8: withOwner(), actor.radius = 0x10000, during(16); break;
        case 0x020B1A04: withOwner(), actor.radius = 0, during(16); break;
        case 0x020B2154: actor.radius = 0, atOwner(0, 0); break;
        case 0x020B356C: case 0x020B3718: withOwner(), atOwner(actor.direction >> 18, 24); break;
        case 0x020B1898: around(actor.direction >> 18, 10), actor.altitude = owner->altitude + 0x8000, during(17); break;
        case 0x020B17AC:
            count += 0x100000;
            around(int(count - 0x1C00000) >> 18, 18), actor.altitude = owner->altitude, during(17);
            break;
        case 0x020B5F54: case 0x020B6020: case 0x020B60EC: case 0x020B61B8: case 0x020B6284: case 0x020B6350: case 0x020B641C:
        case 0x020B64E8: case 0x020B65B4: case 0x020B6680:
            around(owner->rotation[0].angle >> 18, 8), face();
            break;

        // As long as the owner's action lasts
        case 0x020AF248: untilIdle(); break;
        case 0x020AF2C0: if (actor.lifetime < 10) actor.request(0x102); untilIdle(); break;
        case 0x020B07A4: during(19), actor.offset.y = 0x10000; break;
        case 0x020B07C8: during(19); if (actor.lifetime < 10) actor.request(0x102); actor.offset.y = 0x10000; break;
        case 0x020B4298: ailing(3, 0); break;
        case 0x020B433C: ailing(4, 1); break;
        case 0x020B0698: case 0x020B28A0: actor.scale.y = int(++count << 11), untilIdle(); break;
        case 0x020AD6D4: actor.scale.y = int(++count * 0x500), untilIdle(); break;
        case 0x020AEDD8: actor.scale.y = int(++count * 0x5E0), untilIdle(); break;
        case 0x020AF974:
            actor.scale.y = int(++count << 11);
            actor.offset.y = 0xC000, actor.rotation[0].velocity = 0x980000, untilIdle();
            break;

        // Upright, but turned with the camera
        case 0x020AE4DC: case 0x020AE5E4: case 0x020AF8CC: case 0x020B0E38: case 0x020B1E04: upright(), actor.altitude = 0x1000; break;
        case 0x020B1B64: case 0x020B2B8C: upright(), actor.offset.y = 0x1000; break;
        case 0x020B5548: upright(), actor.modelFlags = 0, actor.altitude = 0x10000; break;
        case 0x020B25C4: case 0x020B2990: upright(), actor.radius += 0x2000, actor.altitude = 0x1000; break;
        case 0x020B2FD0: case 0x020B39D4: case 0x020B413C: upright(), actor.radius += 0x1800, actor.altitude = 0x1000; break;
        case 0x020AF7C4: upright(), actor.radius = int(++count * 0x1200); break;
        case 0x020AC72C: face(), actor.offset.z = -0x4000, actor.offset.y = 0x8000; break;

        // Size and place
        case 0x020AC1EC: case 0x020AC288: actor.altitude = 0x800; break;
        case 0x020AD1B8: actor.altitude = 0x1000; break;
        case 0x020AF544: actor.offset.y = 0x10000; break;
        case 0x020B202C: actor.offset.y = 0x1000; break;
        case 0x020AF694: case 0x020B04C8: actor.radius = 0; break;
        case 0x020AB930: case 0x020ABB3C: case 0x020ABBCC: case 0x020ABC4C: case 0x020ABCC4: actor.radius += 0x2000; break;
        case 0x020B0898: actor.offset.y = 0x10000, actor.radius += 0x1000; break;
        case 0x020ABA28: if (count > 8) actor.radius = 0x20000; ++count; break;
        case 0x020B26B4: actor.scale.y = int(++count << 10); break;
        case 0x020ADA34: if (actor.lifetime < 8 && actor.scale.x) grow(-0x600); break;
        case 0x020ADA74: if (actor.lifetime < 8 && actor.scale.x) grow(-0x400); break;
        case 0x020AB78C: swell(0x5000); break;
        case 0x020B37FC: swell(0x4000); break;
        case 0x020B3150: ahead(2), size(int(++count << 11)), actor.radius = int(count << 9) + 0x800; break;
        case 0x020B2738: {
            const int value = int(count++ * 0xC0);
            size(std::min(value, 0xA00)), actor.offset.y = 0x1000, ahead(4);
            break;
        }
        case 0x020B1158:
            if (actor.scale.x < 0x1000) grow(0x100), glide(18);
            else ahead(2);
            turnToPath();
            break;
        case 0x020AF640: case 0x020B0474:
            actor.radius = int(count << 13) + 0x4000;
            if (actor.radius < 0x200000) ++count;
            if (count == 8) host.playSound(1, 91);
            break;
        case 0x020B2D50:
            if (actor.scale.x) {
                grow(-0x400);
                break;
            }
            host.burst(0x020F4508), host.playSound(1, 91);
            actor.retire = true;
            break;

        // Sounds
        case 0x020ABA94: if (++count == 3) host.playSound(1, 85); actor.altitude = 0; break;
        case 0x020ABD40: if (++count == 3) host.playSound(1, 85); break;
        case 0x020ABCF8: if (++count == 3) host.playSound(1, 92); break;
        case 0x020AC5E0: if (++count % 6 == 0) host.playSound(1, 86); break;
        default: return false;
        }
        return true;
    }

private:
    void face() { faceCamera(actor, camera); }
    void upright() { actor.rotation[0].angle = camera.orbit.yaw * 4096; }
    void turnToPath() { actor.rotation[0].angle = actor.direction; }
    void ahead(int speed) {
        const int angle = actor.direction >> 18;
        actor.velocity = {tables.sin(angle) * speed, tables.sin(angle + 256) * speed};
    }
    void glide(int shift) {
        const int angle = actor.direction >> 18;
        actor.velocity = {tables.sine[angle & 1023] >> shift, tables.sine[(angle + 256) & 1023] >> shift};
    }
    // The counter is the speed here. The script sets it.
    void spiral(int direction) {
        const int angle = direction >> 18, speed = int(actor.effectValue);
        actor.velocity = {fixedProduct(tables.sin(angle), speed), fixedProduct(tables.sin(angle + 256), speed)};
    }
    // The angles to the target on both sides, of 65536 for a full turn
    std::pair<uint16_t, uint16_t> gap() const {
        const int to = tables.direction(target->center.x - actor.center.x, target->center.y - actor.center.y) << 6;
        const int own = actor.direction >> 12;
        return {uint16_t(to - own), uint16_t(own - to)};
    }
    void steer() {
        const auto [left, right] = gap();
        actor.direction += left < right ? 0x100000 : -0x100000;
    }
    // By a quarter or an eighth of the angle
    void seek(int shift) {
        if (!target) return;
        const auto [left, right] = gap();
        if (left < right) actor.direction += left << 12 >> shift;
        else actor.direction -= right << 12 >> shift;
    }
    void withOwner() { actor.rotation[0].angle = owner->rotation[0].angle; }
    void atOwner(int angle, int distance) {
        actor.center = {owner->center.x + owner->offset.x + tables.sin(angle) * distance,
                        owner->center.y + owner->offset.z + tables.sin(angle + 256) * distance};
        actor.altitude = owner->altitude + owner->offset.y;
    }
    void around(int angle, int distance) {
        actor.center = {owner->center.x + tables.sin(angle) * distance, owner->center.y + tables.sin(angle + 256) * distance};
    }
    void during(uint16_t action) {
        if (owner->action != action) actor.retire = true;
    }
    void untilIdle() {  // Attacks have the numbers from 16 on.
        if (owner->action < 16) actor.retire = true;
    }
    void ailing(uint16_t action, unsigned timer) {
        if (owner->action != action || !owner->present || !ownerAlive || !owner->timers[timer]) actor.retire = true;
    }
    void size(int value) { actor.scale = {value, value, value}; }
    void grow(int step) { actor.scale.x += step, actor.scale.y += step, actor.scale.z += step; }
    void swell(int most) {
        face(), actor.altitude = 0xA000;
        actor.effectValue += 0x180;
        grow(int(actor.effectValue));
        actor.scale = {std::min(actor.scale.x, most), std::min(actor.scale.y, most), std::min(actor.scale.z, most)};
    }
};

} // namespace spectrobes::battle
