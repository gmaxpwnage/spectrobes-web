#pragma once

#include "effects.hpp"
#include "targeting.hpp"

namespace spectrobes::battle {

// Setup runs after inheritance. At this point the actor has the launch
// position, its owner's target snapshot, and the script's argument.
template<class Host>
struct ActorSetup {
    Host& host;
    Actor& actor;
    const Unit* owner;
    const CameraRig& camera;
    Targeting field;
    const int32_t* scales;
    uint32_t argument;
    uint16_t teamFlags, ownerTicks;

    void sound(unsigned id) { host.playSound(1, id); }
    void align() { faceCamera(actor, camera); }
    void scale(int value) { actor.scale = {value, value, value}; }

    void attack(int power) {
        actor.affinity = 4;
        actor.power = int16_t(power);
    }

    void specialAttack(int power) {
        attack(power);
        actor.force = 0;
        actor.effectValue = 0;
        if (teamFlags & 16) actor.effect = Actor::Effect::none;
    }

    void attach(int padding, unsigned id = 0) {
        actor.flags |= 256;
        actor.radius = owner->radius + padding * 4096;
        if (id) sound(id);
    }

    void atOwner() {
        actor.center = {owner->center.x + owner->offset.x, owner->center.y + owner->offset.z};
        actor.altitude = owner->altitude + owner->offset.y;
    }

    void follow() {
        actor.flags |= 256 | 512;
        actor.offset = {actor.center.x - owner->center.x, actor.altitude - owner->altitude,
                        actor.center.y - owner->center.y};
    }

    void aim() {
        const unsigned i = actor.aim.index;
        int direction = actor.aim.bearing;
        if (i < field.units.size() && field.units[i].present && field.hp(i)) {
            const auto target = field.units[i].center;
            direction = field.tables.direction(target.x - actor.center.x, target.y - actor.center.y) << 18;
        }
        actor.rotation[0].angle = actor.direction = direction;
    }

    void setOffset(int angle, int radius) {
        actor.offset.x = radius * field.tables.sin(angle);
        actor.offset.z = radius * field.tables.sin(angle + 256);
    }

    bool initialize(uint32_t tag) {
        switch (tag) {
            case 0: return true;
            case 0x020A1FF0: align(); break;
            case 0x020ACD28: case 0x020ACC14: case 0x020AE078: case 0x020ADF64:
                actor.effectValue = 32768;
                break;
            case 0x020AC10C: case 0x020B3ED4: case 0x020B3E3C:
                actor.effectValue = 40960;
                break;
            case 0x020B556C: case 0x020ABD7C: case 0x020ABD34: case 0x020B27D8:
            case 0x020B26D0: case 0x020B00EC: case 0x020B0004: case 0x020AFDE0:
                actor.effectValue = 0;
                break;
            case 0x020B5974: case 0x020B5934: case 0x020B58F4: case 0x020B58B4:
            case 0x020B5874: case 0x020B5834: case 0x020B57F4: case 0x020ABEF8:
            case 0x020B59B4: case 0x020AF6D8: case 0x020AF594:
                align();
                actor.flags |= 256;
                actor.offset.y = 31563;
                break;
            case 0x020B4164: case 0x020ABCD4: case 0x020ABC5C: case 0x020AB940:
            case 0x020B39FC: case 0x020B2FF8: case 0x020B29B8: case 0x020B25EC:
                actor.radius = 40960;
                break;
            case 0x020B5E74:
                attack(10);
                break;
            case 0x020B5E08: case 0x020B5C58:
                attack(20);
                break;
            case 0x020B5D9C:
                attack(30);
                break;
            case 0x020B5D30: case 0x020B5B2C:
                attack(40);
                break;
            case 0x020B5CC4:
                attack(60);
                break;
            case 0x020B54CC: specialAttack(400); break;
            case 0x020B525C: specialAttack(420); break;
            case 0x020B4FEC: specialAttack(440); break;
            case 0x020B4D7C: specialAttack(460); break;
            case 0x020B4B0C: specialAttack(480); break;
            case 0x020B489C: specialAttack(500); break;
            case 0x020B462C: specialAttack(520); break;
            case 0x020AC8DC: case 0x020AC1F8: case 0x020ABA84: case 0x020AB8B4:
            case 0x020B0810: case 0x020ADC2C:
                actor.flags |= 256;
                break;
            case 0x020AD1A0: case 0x020AD130: case 0x020AE41C: case 0x020AE3AC:
                align();
                actor.altitude = 37888;
                break;
            case 0x020B5E94:
                align();
                actor.altitude = 49152;
                break;
            case 0x020B2D24:
                align();
                actor.altitude = 36864;
                break;
            case 0x020B22F0:
                align();
                actor.altitude = 31807;
                break;
            case 0x020AEF54: case 0x020AEEDC:
                align();
                actor.altitude = 37248;
                break;
            case 0x020B3F98: case 0x020B2388: case 0x020AF378: case 0x020B3FB8:
            case 0x020AF1B8: case 0x020B3110: case 0x020B4178: case 0x020B10BC:
                sound(75);
                break;
            case 0x020B2C80: case 0x020AF038: case 0x020AEFD4:
                sound(87);
                break;
            case 0x020B0F5C: case 0x020B0F84:
                sound(70);
                break;
            case 0x020AF8E8: case 0x020B1E20: case 0x020B0E54:
                sound(84);
                break;
            case 0x020AEDC0:
                sound(86);
                break;
            case 0x020B3C18:
                sound(78);
                break;
            case 0x020B5A54: case 0x020B2368: case 0x020AE934: case 0x020AE824:
            case 0x020AE65C: case 0x020AE554:
                actor.flags |= 1;
                actor.vertical = int32_t(argument);
                break;
            case 0x020AC810: case 0x020ABEC4: case 0x020ABE9C:
                actor.flags |= 256 | 512;
                break;
            case 0x020A83F8:
                actor.altitude = 49152;
                break;
            case 0x020AC294:
                actor.altitude = 2048;
                break;
            case 0x020B21EC:
                actor.offset.y = 49152;
                break;
            case 0x020B0BFC:
                actor.offset.y = 8192;
                break;
            case 0x020B3880: case 0x020AB810:
                align();
                actor.effectValue = 0;
                break;
            case 0x020B5524:
                align();
                sound(67);
                break;
            case 0x020B1A64:
                align();
                sound(81);
                break;
            case 0x020ACE68: case 0x020AEC28: case 0x020ACDC8: case 0x020AEB88:
            case 0x020B1A30:
                actor.flags |= 256;
                sound(84);
                break;
            case 0x020B188C:
                actor.effectValue = actor.direction;
                break;
            case 0x020ABAD0: case 0x020AF7F4:
                actor.effectValue = actor.altitude = 0;
                break;
            case 0x020ABA48:
                actor.effectValue = actor.radius = 0;
                break;
            case 0x020ABBDC:
                actor.altitude = 0;
                actor.radius = 40960;
                break;
            case 0x020B43EC:
                align();
                actor.offset.y = 31563;
                break;
            case 0x020B57A4:
                actor.flags |= 256;
                actor.offset.y = 16384;
                break;
            case 0x020B2048:
                align();
                host.audioControl(0, 81);
                break;
            case 0x020B5F24:
                actor.altitude = 16384;
                attack(40);
                break;
            case 0x020B5770:
                attack(60);
                actor.effectValue = actor.force = 0;
                break;
            case 0x020AF190:
                actor.effectValue = 0;
                sound(99);
                break;
            case 0x020AF6A0: case 0x020B04D4:
                actor.effectValue = 0;
                sound(97);
                break;
            case 0x020B31DC:
                actor.effectValue = 0;
                sound(87);
                break;
            case 0x020B2A1C:
                align();
                actor.flags |= 1;
                actor.vertical = int32_t(argument);
                break;
            case 0x020ABB4C:
                actor.flags |= 256 | 512;
                actor.radius = 40960;
                break;
            case 0x020AF550:
                actor.flags |= 256;
                actor.offset.y = 65536;
                sound(95);
                break;
            case 0x020B08B0:
                actor.flags |= 256;
                actor.offset.y = 65536;
                sound(84);
                break;
            case 0x020AEE10:
                actor.effectValue = 0;
                sound(86);
                actor.flags |= 256 | 512;
                actor.offset.y = 73728;
                break;
            case 0x020B1B80:
                scale(int32_t((argument+1) << 11));
                actor.radius = int32_t((argument+1) << 15);
                break;
            case 0x020B062C:
                aim();
                break;
            case 0x020AC900:
                actor.flags |= 256;
                actor.offset = {};
                host.childEffect(actor, 0x020EF9A0, -20);
                break;
            case 0x020AC750:
                actor.flags |= 256;
                align();
                break;
            case 0x020B2BA8:
                actor.altitude = 4096;
                sound(84);
                break;
            case 0x020B2E50:
                actor.offset.y = 98304;
                sound(84);
                break;
            case 0x020B1CB4:
                actor.effectValue = 16384;
                setOffset((actor.direction >> 18) - 256, 4);
                break;
            case 0x020AC2F8:
                actor.effectValue = argument;
                if (argument < 3) actor.lifetime = int16_t(4 + argument*3);
                sound(74);
                break;
            default: return initializeOwned(tag);
        }
        return true;
    }

private:
    // These effects need a live source for their starting position,
    // radius or technique state. Detached particles cannot use them.
    bool initializeOwned(uint32_t tag) {
        if (!owner) return false;
        switch (tag) {
            case 0x020B102C:
                atOwner();
                attach(2, 84);
                actor.flags |= 512;
                align();
                break;
            case 0x020B1F7C: case 0x020B1EB0: case 0x020B169C: case 0x020B15CC:
            case 0x020B0AF0: case 0x020B09BC: case 0x020AF4D8:
                atOwner();
                actor.altitude = 4096;
                sound(84);
                break;
            case 0x020AD2F8: case 0x020AD244: case 0x020ACAA4: case 0x020AC9E4:
                attach(2, 84);
                break;
            case 0x020AC638: case 0x020AC53C: case 0x020AC3D8: case 0x020AFCDC:
                attach(2);
                break;
            case 0x020B3F64: case 0x020B3400: case 0x020B3350:
                attach(2);
                actor.flags |= 512;
                break;
            case 0x020AD70C: case 0x020B28D4: case 0x020AF9B8:
                actor.effectValue = 0;
                follow();
                break;
            case 0x020B4054: case 0x020B3A90: case 0x020B12A8:
                atOwner();
                attach(2, 84);
                actor.flags |= 512;
                break;
            case 0x020AD9CC: case 0x020AD90C:
                attach(3, 84);
                break;
            case 0x020AEABC: case 0x020AE9DC:
                attach(2, 84);
                align();
                break;
            case 0x020B4380: case 0x020B42DC:
                if (!scales) return false;
                actor.flags |= 256;
                actor.offset.y = 16384;
                scale(scales[(owner->radius >> 12) & 31]);
                break;
            case 0x020ADDE4: case 0x020ADCD4:
                attach(2, 84);
                host.childEffect(actor, 0x020FC418, 0);
                break;
            case 0x020B425C:
                if (!scales) return false;
                actor.flags |= 256;
                actor.offset.y = 4096;
                actor.scale.x = actor.scale.y = scales[(owner->radius >> 12) & 15];
                break;
            case 0x020B37A8:
                atOwner();
                break;
            case 0x020B34B0:
                attach(2, 84);
                actor.flags |= 512;
                break;
            case 0x020AC7C4:
                align();
                host.audioControl(0, 81);
                if (!(ownerTicks & 3)) {
                    actor.radius = 32768;
                    scale(8192);
                }
                break;
            case 0x020B3284:
                attach(4, 84);
                actor.flags |= 512;
                break;
            case 0x020B20F0:
                attach(3, 84);
                actor.flags |= 512;
                break;
            case 0x020AC6E0: case 0x020AC480:
                attach(2, 86);
                break;
            case 0x020AF264:
                follow();
                break;
            case 0x020B0D40:
                atOwner();
                attach(2, 84);
                break;
            case 0x020AF300:
                sound(84);
                follow();
                break;
            case 0x020B3CB8:
                atOwner();
                attach(2, 95);
                actor.flags |= 512;
                break;
            case 0x020B35FC:
                atOwner();
                sound(84);
                setOffset(actor.direction >> 18, -16);
                actor.offset.y = 0;
                break;
            case 0x020B06CC:
                aim();
                sound(84);
                actor.effectValue = 0;
                follow();
                break;
            default: return false;
        }
        return true;
    }
};

} // namespace spectrobes::battle
