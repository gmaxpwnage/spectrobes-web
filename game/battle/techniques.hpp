#pragma once

#include "targeting.hpp"

namespace spectrobes::battle {

// Unit-specific handlers reached directly from action streams. Distinct
// techniques often share a movement but differ in takeoff or recovery.
struct Techniques {
    int savedFacing = 0, returnFacing = 0;
    unsigned arcTicks = 0;
    bool special = false;
    // The per-species work area is reused by unrelated techniques.
    uint16_t ticks = 0, previous = 0, phase = 0, stage = 0;
    uint8_t repetitions = 0, healthPhase = 0;
    bool returnEffectShown = false;
    uint8_t rounds = 0, steps = 0;  // +0x469 and +0x46A

    static int heading(int angle, bool reverse = false) {
        return uint16_t((angle >> 12) + (reverse ? 32768 : 0)) << 12;
    }

    template<class Host>
    bool execute(uint32_t tag, Unit& unit, Host& host, int normalGravity) {
        auto& yaw = unit.rotation[0].angle;
        auto& pitch = unit.rotation[1];
        auto& roll = unit.rotation[2];
        auto faceTarget = [&] { yaw = unit.direction = heading(unit.aim.bearing); };
        auto propel = [&](int angle, int force) {
            const auto tables = host.targeting().tables;
            unit.velocity.x += fixedProduct(tables.sin(angle), force);
            unit.velocity.y += fixedProduct(tables.sin(angle + 256), force);
        };
        auto impulse = [&](int speed) {
            faceTarget();
            propel(unit.direction >> 18, speed * 4096);
        };
        auto accelerate = [&](int direction, int speed) {
            unit.speed = speed * 4096;
            propel(direction >> 18, unit.speed);
        };
        auto dash = [&](int speed) {
            faceTarget();
            accelerate(unit.direction, speed);
        };
        auto startDash = [&](int speed) {
            unit.velocity = {};
            dash(speed);
        };
        auto retreat = [&](int speed) {
            unit.velocity = {};
            unit.direction = heading(unit.aim.bearing, true);
            accelerate(unit.direction, speed);
        };
        auto jump = [&](int velocity) {
            unit.vertical = velocity;
            unit.state |= 1;
        };

        switch (tag) {
            case 0x020A5D6C: case 0x020A3BCC: case 0x020A3BC4:
            case 0x020A3BB4: case 0x020A3BAC: break;
            case 0x020A3D70: special = true; break;
            case 0x020AADF8: case 0x020AA0E8:
                host.targeting().earlierTeammate(unit);
                break;
            case 0x020AAF74: case 0x020A9FD4: case 0x020AAA84: case 0x020AA264:
                faceTarget();
                break;
            case 0x020A55AC: case 0x020A54E4: dash(1); break;
            case 0x020AA7B8: dash(3); break;
            case 0x020AAD40: dash(4); break;
            case 0x020A501C: case 0x020A4D1C: startDash(8); break;
            case 0x020A4B00: startDash(10); break;
            case 0x020A5B28: dash(8); host.sound(1, 82); break;
            case 0x020A443C: dash(6); host.sound(1, 95); break;
            case 0x020AA480: startDash(3); host.sound(1, 95); break;
            case 0x020A9F00: dash(5); host.sound(1, 81); break;
            case 0x020A4068: case 0x020A3F70: case 0x020A51E4: case 0x020A52C4:
                unit.offset.y = 10 * 4096;
                if (tag == 0x020A51E4 || tag == 0x020A52C4) unit.velocity = {};
                dash(tag == 0x020A52C4 ? 4 : 6);
                break;
            case 0x020AA394: case 0x020AA688:
                dash(6);
                unit.gravity *= tag == 0x020AA394 ? 6 : 3;
                break;
            case 0x020AB2FC:
                pitch.velocity = unit.thrust = 0;
                startDash(3);
                break;
            case 0x020AA9DC:
                pitch.velocity = unit.thrust = 0;
                unit.velocity = {};
                accelerate(yaw, 4);
                break;
            case 0x020A4778:
                unit.velocity = {};
                accelerate(yaw, 10);
                host.sound(1, 94);
                break;
            case 0x020A46A8:
                unit.altitude = unit.offset.y;
                unit.offset.y = 0;
                yaw = unit.direction = heading(yaw, true);
                accelerate(yaw, 2);
                break;
            case 0x020A5A40:
                pitch.angle = unit.offset.y = 0;
                retreat(4);
                break;
            case 0x020AAC8C: retreat(4); break;
            case 0x020A437C: jump(12288); retreat(2); break;
            case 0x020A4510: jump(12288); break;
            case 0x020AA75C: faceTarget(); jump(10240); break;
            case 0x020A9D90:
                unit.direction += unit.slot == 1 ? -(1 << 25) : 1 << 25;
                yaw = unit.direction;
                savedFacing = 0;
                arcTicks = 0;
                break;
            case 0x020A9DE4:
                unit.direction = heading(unit.direction, true);
                accelerate(unit.direction, 2);
                unit.vertical = 12288;
                host.audioControl(0, 81);
                break;
            case 0x020A5908:
                savedFacing = yaw;
                host.sound(1, 81);
                break;
            case 0x020A58E4:
                returnFacing = yaw;
                yaw = savedFacing;
                break;
            case 0x020A57EC:
                yaw = returnFacing;
                jump(12288);
                host.audioControl(0, 81);
                host.sound(1, 95);
                dash(3);
                break;
            case 0x020A4830:
                unit.vertical = 0;
                unit.offset.y = unit.altitude;
                unit.altitude = 0;
                break;
            case 0x020A467C:
                unit.vertical = unit.altitude = unit.offset.y = 0;
                host.audioControl(0, 94);
                break;
            case 0x020A57CC: unit.vertical = unit.altitude = 0; break;
            case 0x020A436C: unit.vertical = 0; break;
            case 0x020A4558: pitch.angle = 0; break;
            case 0x020A559C: case 0x020A54D4: case 0x020AA7A8:
                pitch.velocity = 0;
                break;
            case 0x020AA660: case 0x020AA378: case 0x020A4048:
            case 0x020A3F50: case 0x020A52A8: case 0x020A51C8:
                pitch.angle = pitch.acceleration = pitch.velocity = unit.offset.y = 0;
                if (tag == 0x020AA660) unit.gravity = normalGravity;
                break;
            case 0x020A5B0C:
                unit.velocity = {};
                unit.offset.y = 6 * 4096;
                break;
            case 0x020A4858: unit.velocity = {}; break;
            case 0x020AA468: case 0x020AA9C4: case 0x020AB2E4:
                unit.velocity = {};
                pitch.velocity = 0;
                break;
            case 0x020AA9A0: host.sound(1, 78); break;
            case 0x020AA980: host.audioControl(0, 78); break;
            case 0x020AB0B8: host.sound(1, 88); break;
            case 0x020AB108: case 0x020AB098: host.audioControl(0, 88); break;
            case 0x020B6D14: case 0x020B70F4: case 0x020B7458: case 0x020B7550:
            case 0x020B7558: case 0x020B7560: case 0x020B86CC: case 0x020B86D4:
            case 0x020B86E4: case 0x020B86EC: case 0x020B8ADC: case 0x020B8AE4:
            case 0x020B8AF4: case 0x020B8AFC: case 0x020BA468: case 0x020BA470:
            case 0x020BA480: case 0x020BA488: case 0x020BC04C: case 0x020BC054:
            case 0x020BD330: case 0x020BD338: case 0x020BE740: case 0x020BEC78:
            case 0x020BEC80:
                // Empty technique steps still advance the script.
                break;
            case 0x020B71F8:
                roll.angle = 0;
                break;
            case 0x020B73A0:
                yaw = 0;
                break;
            case 0x020B9F04:
                unit.rotation[0].velocity = 1 << 25;
                break;
            case 0x020BA444: case 0x020BA6CC:
                pitch.angle = 0;
                break;
            case 0x020BD18C: case 0x020BE730: case 0x020BE748: case 0x020BEC68:
            case 0x020BEC88:
                unit.offset.y = 0;
                break;
            case 0x020BB810:
                repetitions = 0;
                break;
            case 0x020B70CC: case 0x020B71E8: case 0x020B73C0:
                stage = 1;
                break;
            case 0x020B7AD0: case 0x020B7EE4: case 0x020B7FDC: case 0x020B8AB4:
            case 0x020B8EC4: case 0x020B92F4: case 0x020B98F8: case 0x020B9EF4:
            case 0x020BA6F0: case 0x020BA7E8:
                yaw = unit.direction;
                break;
            case 0x020BC00C:
                phase = 0;
                break;
            case 0x020BEAD4: case 0x020BFBC4: case 0x020BFE04: case 0x020C0B6C:
                ticks = 0;
                break;
            case 0x020BF948:
                pitch.angle = unit.offset.y = 0;
                break;
            case 0x020B73D0:
                roll.velocity = unit.rotation[0].velocity = roll.angle = 0;
                break;
            case 0x020B83C8: case 0x020B84CC: case 0x020B9A18: case 0x020B9B10:
                pitch.angle = pitch.acceleration = pitch.velocity = 0;
                break;
            case 0x020BD7C8:
                unit.velocity = {};
                unit.vertical = 0;
                break;
            case 0x020B7408: case 0x020B7440:
                ++ticks;
                break;
            case 0x020B70DC:
                yaw = previous << 12;
                break;
            case 0x020BE880: case 0x020BECF4: case 0x020BF2BC: case 0x020BF81C:
            case 0x020BF834: case 0x020BFA98: case 0x020BFAB0: case 0x020C0144:
            case 0x020C015C: case 0x020C0268: case 0x020C0280: case 0x020C038C:
            case 0x020C0498: case 0x020C0730:
                yaw = unit.direction = unit.aim.bearing;
                break;
            case 0x020BC3B4:
                unit.velocity = {};
                unit.friction = 3840;
                break;
            case 0x020BC810:
                unit.flags |= 1;
                unit.vertical = 6144;
                break;
            case 0x020B88E4: case 0x020B8CF4:
                unit.vertical = unit.speed = 0;
                unit.velocity = {};
                break;
            case 0x020B7528: case 0x020B779C: case 0x020BF7FC: case 0x020BC07C:
            case 0x020BBCE8:
                host.audioControl(0, 81);
                break;
            case 0x020B7420: case 0x020B7460: case 0x020B76B8: case 0x020BB278:
            case 0x020BBA1C: case 0x020BBA3C: case 0x020BBB60: case 0x020BBBC4:
            case 0x020BBD2C: case 0x020BC05C: case 0x020BC1DC: case 0x020BC674:
            case 0x020BC788: case 0x020BC8F4: case 0x020BD340: case 0x020BD890:
            case 0x020BC1B4:
                faceTarget();
                break;
            case 0x020BC09C: case 0x020BBD08:
                host.sound(1, 81);
                break;
            case 0x020BC1FC:
                host.sound(1, 87);
                break;
            case 0x020B77C4: case 0x020B78D0: case 0x020B8FE8: case 0x020B90F4:
                pitch.angle = pitch.acceleration = pitch.velocity = 0;
                yaw = unit.direction;
                break;
            case 0x020BF318:
                unit.offset.y = savedFacing = ticks = previous = 0;
                break;
            case 0x020BF4C8:
                unit.offset.y = unit.parameter = ticks = previous = 0;
                break;
            case 0x020BEA80: case 0x020BEB18: case 0x020C0748:
                yaw = unit.direction = unit.aim.bearing;
                ticks = 0;
                break;
            case 0x020BBFE8:
                unit.rotation[0].acceleration = unit.rotation[0].velocity = 0;
                unit.center = {savedFacing, returnFacing};
                break;
            case 0x020BF95C:
                yaw = unit.direction = unit.aim.bearing;
                pitch.angle = 0;
                unit.offset.y = 16 * 4096;
                break;
            case 0x020BC020:
                savedFacing = unit.center.x;
                returnFacing = unit.center.y;
                ticks = phase = 0;
                previous = 1;
                break;
            case 0x020BBBA0: case 0x020BF2F4:
                host.sound(1, 98);
                break;
            case 0x020BFBD8: case 0x020BFE18: case 0x020BF388:
                {
                    const int divisor = tag == 0x020BFBD8 ? 2 : 3;
                    unit.velocity.x = -(unit.velocity.x / divisor);
                    unit.velocity.y = -(unit.velocity.y / divisor);
                    unit.thrust = unit.parameter = 0;
                    if (tag == 0x020BF388) {
                        previous = ticks;
                        ticks = 0;
                    }
                }
                break;
            case 0x020BF338:
                savedFacing = 32768 + (15 - int(previous)) * 32768 / 15;
                ticks = 0;
                break;
            case 0x020BBB80: case 0x020BF2D4:
                host.audioControl(0, 98);
                break;
            case 0x020BD090: case 0x020BE99C:
                host.audioControl(0, tag == 0x020BD090 ? 81 : 88);
                break;
            case 0x020BE9BC:
                host.sound(1, 88);
                break;
            case 0x020B760C:
                accelerate(unit.aim.bearing, 8);
                break;
            case 0x020B7EF4: case 0x020B7FEC: case 0x020B9A30: case 0x020B9B28:
            case 0x020BA700: case 0x020BA7F8: case 0x020BEE00:
                dash(4);
                break;
            case 0x020B83E0: case 0x020B84E4:
                dash(6);
                break;
            case 0x020BEF34: case 0x020BF074:
                dash(3);
                break;
            case 0x020B77E4: case 0x020B78F0: case 0x020B9008: case 0x020B9114:
                dash(4);
                unit.rotation[0].velocity = 1 << 26;
                break;
            case 0x020B8820: case 0x020B8900: case 0x020B8C30: case 0x020B8D10:
                unit.vertical = 5120;
                dash(2);
                break;
            case 0x020BCC4C: case 0x020BCE64: case 0x020BCF7C:
                dash(6);
                if (tag != 0x020BCC4C) unit.offset.y = 10 * 4096;
                host.sound(1, 81);
                break;
            case 0x020BD19C:
                unit.friction = 3328;
                dash(8);
                unit.offset.y = 8192;
                break;
            case 0x020BC3D0:
                impulse(9);
                unit.friction = 2048;
                break;
            case 0x020BC494:
                impulse(6);
                unit.parameter = 15;
                break;
            case 0x020BCB78:
                faceTarget();
                unit.speed = 6 * 4096;
                propel((yaw + (32767 << 12)) >> 18, unit.speed);
                break;
            case 0x020BD264:
                faceTarget();
                unit.friction = 4096;
                propel((yaw + (32767 << 12)) >> 18, 1280);
                break;
            case 0x020BD7E0:
                unit.velocity = {};
                propel(yaw >> 18, 20480);
                jump(8192);
                break;
            case 0x020BFC14: case 0x020BFE60:
                startDash(4);
                ticks = 0;
                unit.parameter = 20;
                host.sound(1, 95);
                break;
            case 0x020BF3E0:
                dash(5);
                ticks = previous = 0;
                unit.parameter = 15;
                host.sound(1, 95);
                break;
            case 0x020C0888: case 0x020C09F8:
                yaw = unit.direction = uint16_t((unit.aim.bearing >> 12) + (tag == 0x020C0888 ? -12288 : 12288)) << 12;
                accelerate(yaw, 2);
                break;
            case 0x020BCA18:
                unit.rotation[0].acceleration = unit.rotation[0].velocity = 0;
                unit.center = {savedFacing, returnFacing};
                host.audioControl(0, 81);
                break;
            case 0x020BCE34: case 0x020BCF4C:
                roll.angle = roll.acceleration = roll.velocity = unit.offset.y = 0;
                host.audioControl(0, 81);
                break;
            case 0x020BCB38:
                faceTarget();
                unit.rotation[0].acceleration = unit.rotation[0].velocity = 0;
                host.audioControl(0, 81);
                break;
            case 0x020BCAF0:
                savedFacing = unit.center.x;
                returnFacing = unit.center.y;
                ticks = 0;
                previous = 5;
                host.sound(1, 81);
                break;
            case 0x020C05A4:
                unit.aim.center = {unit.home.x, unit.home.z};
                unit.aim.altitude = unit.home.y;
                unit.aim.bearing = host.targeting().tables.direction(unit.home.x - unit.center.x,
                                                                   unit.home.z - unit.center.y) << 6;
                dash(3);
                break;
            case 0x020BB298:
                host.targeting().preferPartners(unit, 32768);
                break;
            case 0x020BE780:
                host.targeting().faceLeader(unit);
                break;
            case 0x020B7208: {
                // Turn toward the opposite point on the arena ring.
                previous += 32768;
                const auto tables = host.targeting().tables;
                const int angle = previous >> 6;
                const int x = 416 * 4096 + 120 * tables.sin(angle);
                const int z = 416 * 4096 + 120 * tables.sin(angle + 256);
                yaw = unit.direction = tables.direction(x-unit.center.x, z-unit.center.y) << 18;
                break;
            }
            default: return false;
        }
        return true;
    }
};

} // namespace spectrobes::battle
