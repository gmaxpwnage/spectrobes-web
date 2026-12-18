#pragma once

#include "actor_script.hpp"
#include "contacts.hpp"
#include <optional>

namespace spectrobes::battle {

// These checks are additional to the definition's first target filter.
inline std::optional<bool> checkContact(uint32_t tag, const Actor& actor, const Unit& target) {
    switch (tag) {
        case 0x020A0F28: return true;
        case 0x020AC714: return actor.owner == target.index;
        case 0x020AB880: return !target.timers[1] && actor.owner == target.index;
        case 0x020AF730:
            return !target.timers[1] && actor.side == target.side && actor.owner != target.index;
        default: return {};
    }
}

// Status effects occupy the two long-duration timers. Outside variant
// mode, the opposing leader in a boss encounter is immune.
template<class Host>
void inflictStatus(Host& host, Actor& actor, Unit& target, unsigned encounter, Mode mode,
                   unsigned timer, int duration, bool consume, int sound) {
    if (consume) actor.retire = true;
    if (target.timers[2] || target.timers[3] || (target.flags & 64)) return;
    if (encounter >= 33 && !target.slot && mode != Mode::variant) return;
    target.timers[timer] = int16_t(duration);
    target.request(timer == 2 ? 0xF03 : 0xF04);
    if (sound && !consume) host.playSound(1, sound);
    host.statusEffect(target.index, timer == 2 ? 0x020F2888 : 0x020F17E8);
    if (sound && consume) host.playSound(1, sound);
}

// Post-contact handlers run after damage and knockback. The order of
// sound and child creation matters when the child also plays a sound.
template<class Host>
bool finishContact(uint32_t tag, Actor& actor, Unit& target, const Unit* owner,
                   int16_t& hp, unsigned encounter, Mode mode, uint16_t teamFlags, Host& host) {
    auto emit = [&](const MovingObject& origin, uint32_t child, int sound = 0,
                    bool soundLast = false, bool transfer = false) {
        if (sound && !soundLast) host.playSound(1, sound);
        host.spawn(child, Spawn{actor.side, actor.rotation[0].angle, origin.center.x >> 12,
                               origin.center.y >> 12, origin.altitude >> 12,
                               transfer ? target.index : actor.owner});
        if (sound && soundLast) host.playSound(1, sound);
        return true;
    };
    auto hide = [&](int height) {
        actor.modelFlags = 0;
        actor.altitude = height;
        return true;
    };
    auto status = [&](unsigned timer, int duration, bool consume, int sound) {
        inflictStatus(host, actor, target, encounter, mode, timer, duration, consume, sound);
        return true;
    };
    switch (tag) {
        case 0: case 0x020A0F24: return true;
        case 0x020B595C: case 0x020B591C: case 0x020B58DC: case 0x020B589C:
        case 0x020B585C: case 0x020B581C: case 0x020ABEE0: case 0x020AB8A4:
        case 0x020B599C: case 0x020AF6C0: case 0x020AF57C:
            return hide(actor.altitude);
        case 0x020B687C: case 0x020B6858: case 0x020B6834: case 0x020B6810:
        case 0x020B67EC: case 0x020B67C8: case 0x020B67A4: case 0x020B6780:
        case 0x020B675C: case 0x020B6738:
            return hide(0xD5AB);
        case 0x020B666C: case 0x020B65A0: case 0x020B64D4: case 0x020B6408:
        case 0x020B633C: case 0x020B6270: case 0x020B61A4: case 0x020B60D8:
        case 0x020B600C: case 0x020B5F40:
            return hide(32768);
        case 0x020ADB04: case 0x020ADACC: case 0x020B37E8: case 0x020B0C7C:
            return hide(40960);
        case 0x020B1D58:
            return hide(61440);
        case 0x020B57BC:
            if (target.timers[2]) target.timers[2] = 1;
            if (target.timers[3]) target.timers[3] = 1;
            return hide(actor.altitude);
        case 0x020B2D3C:
            actor.velocity = {};
            actor.radius = 0;
            return true;
        case 0x020B1410:
            host.playSound(1, 71);
            return true;
        case 0x020B3010: return status(2, 240, true, 71);
        case 0x020B2E70: return status(3, 240, true, 71);
        case 0x020B0E6C: return status(3, 240, true, 0);
        case 0x020B0248: return status(3, 240, true, 69);
        case 0x020B00F8: return status(2, 240, true, 69);
        case 0x020B08DC: return status(2, 120, false, 0);
        case 0x020B2AB0: case 0x020B14EC: case 0x020B0A10:
            return status(2, 240, false, 0);
        case 0x020B04F4: return status(3, 240, false, 69);
        case 0x020ACEB0: {
            const int amount = actor.flags & 4 ? 0 : uint16_t(hp) / 16;
            hp = int16_t(std::max(0, hp - amount));
            target.timers[2] = target.timers[3] = 0;
            if (amount) host.number(target, Actor::Effect::damage, amount);
            return emit(target, 0x020F4D58);
        }
        case 0x020ABF20: {
            const auto tables = host.movementTables();
            const int force = fixedProduct(actor.baseForce, target.knockbackScale);
            const int angle = actor.rotation[0].angle >> 18;
            target.velocity.x += fixedProduct(tables.sin(angle), force);
            target.velocity.y += fixedProduct(tables.sin(angle+256), force);
            target.rotation[0].angle = tables.direction(actor.center.x-target.center.x,
                                                        actor.center.y-target.center.y) << 18;
            target.rotation[1].angle = target.rotation[1].velocity = 0;
            target.timers[1] = int16_t(actor.delay);
            return emit(target, 0x020F4C28, 71);
        }
        case 0x020B5578: case 0x020B52A8: case 0x020B5038: case 0x020B4DC8:
        case 0x020B4B58: case 0x020B48E8: case 0x020B4678: case 0x020B4408: {
            const bool unrestricted = tag == 0x020B5578;
            if (!unrestricted && (teamFlags & 16)) return true;
            if (!owner) return false;
            const int facing = owner->rotation[0].angle;
            applyImpact(actor, target, owner, host.movementTables(), Actor::Response::directional);
            if (target.flags & 64) return true;
            target.rotation[0].angle = uint16_t((facing >> 12) + 32768) << 12;
            emit(target, unrestricted ? 0x020F4A60 : 0x020F4930);
            if (++actor.effectValue) actor.force = 32768;
            host.playSound(1, 72);
            return true;
        }
        case 0x020AD074: case 0x020AD010:
            return emit(actor, 0x020EE0B0);
        case 0x020B342C: case 0x020B1F04: case 0x020B1E38: case 0x020B1D90:
            return emit(actor, 0x020F37F8, 71);
        case 0x020B337C:
            return emit(actor, 0x020F37F8, 72);
        case 0x020B1BC4:
            return emit(actor, 0x020F3928);
        case 0x020B3FD0: case 0x020B3EE0:
            return emit(actor, 0x020F3928, 71);
        case 0x020B1224:
            return emit(actor, 0x020F3D50, 71);
        case 0x020B131C:
            return emit(actor, 0x020F3D50, 71, true);
        case 0x020B2BC8: case 0x020B10EC:
            return emit(actor, 0x020F3D50, 72, true);
        case 0x020B0CB4:
            return emit(actor, 0x020F3E80, 71);
        case 0x020B1390:
            return emit(actor, 0x020F3E80, 71, true);
        case 0x020B1430:
            return emit(actor, 0x020F4470, 90, true);
        case 0x020B26DC: case 0x020AEC64:
            return emit(actor, 0x020F4930);
        case 0x020B27E4: case 0x020B25F8:
            return emit(actor, 0x020F4930, 70, true);
        case 0x020AFC64:
            return emit(actor, 0x020F4930, 71);
        case 0x020ACC20: case 0x020ACB0C: case 0x020ADF70: case 0x020ADE5C:
            return emit(actor, 0x020F4930, 72);
        case 0x020AD618: case 0x020AD55C:
            return emit(actor, 0x020F4930, 89);
        case 0x020AED08:
            return emit(actor, 0x020F4930, 92);
        case 0x020B0400:
            return emit(actor, 0x020F4A60, 71);
        case 0x020AFBA8: case 0x020AFAD4: case 0x020AFA18:
            return emit(actor, 0x020F52B0, 72, true);
        case 0x020B5EBC:
            return emit(target, 0x020EFDC8);
        case 0x020AF768:
            return emit(target, 0x020F16B8);
        case 0x020B40E0: case 0x020B3978:
            return emit(target, 0x020F37F8);
        case 0x020B1620: case 0x020B0DC0: case 0x020AF854: case 0x020AF45C:
        case 0x020B3A08:
            return emit(target, 0x020F37F8, 71);
        case 0x020B1AF8:
            return emit(target, 0x020F37F8, 72, true);
        case 0x020AF398:
            return emit(target, 0x020F37F8, 91, true);
        case 0x020B3C30:
            return emit(target, 0x020F3928, 71);
        case 0x020B196C:
            return emit(target, 0x020F3928, 71, true);
        case 0x020B1740:
            return emit(target, 0x020F3928, 72, true);
        case 0x020B32C8: case 0x020B31FC: case 0x020B2068:
            return emit(target, 0x020F3D50, 71);
        case 0x020B3908:
            return emit(target, 0x020F3D50, 73, true);
        case 0x020AF1D0:
            return emit(target, 0x020F3E80, 71);
        case 0x020B3898:
            return emit(target, 0x020F3E80, 74, true);
        case 0x020B2488:
            return emit(target, 0x020F4048, 72, true, true);
        case 0x020B2F74:
            return emit(target, 0x020F4210);
        case 0x020AB9BC:
            return emit(target, 0x020F4210, 71, true);
        case 0x020B3B34:
            return emit(target, 0x020F4340, 71);
        case 0x020AD804: case 0x020AD784:
            return emit(target, 0x020F4470, 91);
        case 0x020B2568: case 0x020B1FD0: case 0x020AF0D0:
            return emit(target, 0x020F4800);
        case 0x020AD4BC: case 0x020AD41C:
            return emit(target, 0x020F4800, 89);
        case 0x020B2CB0: case 0x020B2934: case 0x020B2288: case 0x020B0B44:
            return emit(target, 0x020F4930);
        case 0x020B0820:
            return emit(target, 0x020F4930, 71);
        case 0x020AE83C: case 0x020AE72C:
            return emit(target, 0x020F4930, 90);
        case 0x020AE56C: case 0x020AE464: case 0x020AE2C4: case 0x020AE22C:
            return emit(target, 0x020F4930, 91);
        case 0x020B0F9C: case 0x020AF5C8:
            return emit(target, 0x020F4A60, 71);
        case 0x020ABC68: case 0x020ABBF0: case 0x020ABB70: case 0x020ABAE0:
            return emit(target, 0x020F4C28);
        case 0x020AC658: case 0x020AC55C: case 0x020AC4B4: case 0x020AC3F8:
        case 0x020AC350: case 0x020AC82C: case 0x020AC208:
            return emit(target, 0x020F4C28, 72);
        case 0x020AB8C4:
            return emit(target, 0x020F4C28, 77, true);
        case 0x020AC16C:
            return emit(target, 0x020F4C28, 80);
        case 0x020ADD4C: case 0x020ADC3C:
            return emit(target, 0x020F50E8, 71);
        case 0x020B34F4: case 0x020B36A0:
            return emit(target, 0x020F52B0, 71);
        case 0x020ACDEC: case 0x020ACD4C: case 0x020AEBAC: case 0x020AEB0C:
            return emit(target, 0x020F55A8, 71);
        case 0x020AEA2C: case 0x020AE94C:
            return emit(target, 0x020F55A8, 76);
        case 0x020AD944: case 0x020AD884: case 0x020ACA1C: case 0x020AC95C:
            return emit(target, 0x020F5770, 71);
        case 0x020AD27C: case 0x020AD1C8:
            return emit(target, 0x020F59D0, 71);
        default: return false;
    }
}

} // namespace spectrobes::battle
