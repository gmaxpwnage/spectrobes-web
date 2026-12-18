#pragma once

#include "script.hpp"

namespace spectrobes::battle {

// Coordinates supplied to the spawn routines are whole units in X, Z, Y
// order. The horizontal axes and facing start halfway through a step.
struct Spawn {
    unsigned side;
    int direction, x, z, height;
    int owner = -1;
    uint32_t argument = 0;
};

template<class Host>
struct ActorScript : ScriptCursor {
    Host& host;
    uint32_t definition, update = 0, initializer = 0, predicate = 0, followup = 0;
    uint16_t model = 0, ownerAction = 0;
    uint32_t argument = 0;
    Animation animation;

    ActorScript(ScriptImage image, uint32_t definition, Host& host)
        : ScriptCursor(image), host(host), definition(definition) {}

    // 020A0840. Copy the gameplay portion of the 152-byte definition.
    // Resource binding and the per-type initializer run after this step.
    bool initialize(Actor& actor, const Spawn& spawn) {
        auto field = [&](unsigned offset) { return read(definition + offset); };
        initializer = field(0);
        predicate = field(8);
        followup = field(16);
        update = 0x020A0F30;
        cursor = 0x020C0FFC;
        Actor a;
        a.present = a.hidden = true;
        a.side = spawn.side;
        a.wait = 1;
        a.effects = 2;
        a.customPredicate = predicate != 0x020A0F28;
        a.customFollowup = followup != 0x020A0F24;
        a.filter = filter(field(4));
        a.response = response(field(12));
        a.effect = Actor::Effect(uint16_t(field(20)));
        a.flags = field(20) >> 16;
        a.pending = uint16_t(field(28));
        a.modelFlags = field(28) >> 16;
        a.lifetime = int16_t(field(32));
        model = field(32) >> 16;
        a.friction = int32_t(field(36));
        a.limit = int32_t(field(40));
        a.gravity = int32_t(field(44));
        a.bounce = int32_t(field(48));
        a.radius = int32_t(field(112));
        for (unsigned i = 0; i < a.rotation.size(); ++i) {
            a.rotation[i].damping = int32_t(field(56 + 8*i));
            a.rotation[i].limit = int32_t(field(60 + 8*i));
        }
        animation.speed = int32_t(field(80));
        a.scale = {int32_t(field(84)), int32_t(field(88)), int32_t(field(92))};
        a.impact = uint16_t(field(96));
        a.delay = field(96) >> 16;
        a.power = int16_t(field(100));
        a.recovery = field(100) >> 16;
        a.multiplier = int32_t(field(104));
        a.baseForce = a.force = int32_t(field(116));
        a.reactOnContact = field(148) != 0;

        auto centered = [](int value) { return int32_t((uint32_t(value) << 12) + 2048); };
        a.direction = a.rotation[0].angle = centered(spawn.direction);
        a.center = {centered(spawn.x), centered(spawn.z)};
        a.altitude = int32_t(uint32_t(spawn.height) << 12);
        if (!valid()) return false;
        actor = a;
        return true;
    }

    // 020A0558. Owned actors inherit the source's attack and affinity.
    void inherit(Actor& a, const Spawn& spawn, const Unit& owner) {
        a.owner = spawn.owner;
        a.aim = owner.aim;
        a.affinity = owner.affinity;
        a.power = owner.attack;
        ownerAction = owner.action;
        argument = spawn.argument;
    }

    // 0209F7AC, 0209F8B0. Targeted launches borrow the target's
    // transform only. Teammate launches change the owner as well.
    template<class Health>
    bool launch(Actor& actor, const Launch& request, unsigned caster, int target,
                const std::vector<Unit>& units, Health hp, const MovementTables& tables) {
        if (caster >= units.size() || request.definition != definition) return false;
        unsigned owner = caster, anchor = caster;
        switch (request.source) {
            case Launch::Source::self: break;
            case Launch::Source::target: anchor = unsigned(target); break;
            case Launch::Source::oppositePartner:
                owner = anchor = units[caster].side * 3 + (3 - caster % 3) % 3;
                break;
            case Launch::Source::opponent:
                if (request.teammate >= 3) return false;
                owner = anchor = (1 - units[caster].side) * 3 + request.teammate;
                break;
            case Launch::Source::teammate:
                if (request.teammate >= 3) return false;
                owner = anchor = units[caster].side * 3 + request.teammate;
                break;
        }
        if (anchor >= units.size()) return false;
        if (request.source != Launch::Source::self && (!units[anchor].present || !hp(anchor)))
            return false;
        const auto& unit = units[owner];
        const auto facing = uint16_t(uint32_t(request.facing) + (unit.rotation[0].angle >> 12));
        Spawn spawn{unit.side, facing, 0, 0, 0, int(owner), request.argument};
        if (!initialize(actor, spawn)) return false;
        request.place(actor, units[anchor], tables);
        inherit(actor, spawn, unit);
        return true;
    }

    void restart(uint16_t action) {
        if (action >= 8) {
            error = Error::badAddress;
            return;
        }
        cursor = read(definition + 120 + action * 4);
    }

    Instruction next() {
        const auto tag = fetch();
        if (tag >> 31) return timedFrame(tag);
        return {Instruction::Op::external, 0, tag};
    }

    // 020A0F34..020A1220. Unlike units, the actor has a distinct
    // termination command and can create children with the same owner.
    bool execute(Actor& actor, Instruction instruction) {
        if (!valid()) return stop(error);
        auto& track = animation.tracks.front();
        switch (instruction.value) {
            case 0x020A0F34: {
                const auto bank = take();
                const auto sound = take();
                if (valid()) host.sound(bank, sound);
                break;
            }
            case 0x020A0F64: update = take(); break;
            case 0x020A0F84: cursor = take(); break;
            case 0x020A0F98:
                actor.wait = uint8_t(take());
                return suspend();
            case 0x020A0FBC:
                cursor = command;
                return suspend();
            case 0x020A0FD0:
                actor.retire = true;
                return suspend();
            case 0x020A101C: {
                const auto packed = take();
                actor.action = uint8_t(packed);
                actor.effects = packed >> 16;
                update = 0x020A0F30;
                break;
            }
            case 0x020A1054: {
                const auto range = take();
                if (track.frame == (uint16_t(range) << 12)) animation.seek(range >> 16);
                return retry(actor);
            }
            case 0x020A10C0: animation.seek(uint16_t(take())); break;
            case 0x020A1108:
                if ((track.frame >> 12) != int32_t(take())) return retry(actor);
                break;
            case 0x020A114C:
                if (!track.finished) return retry(actor);
                break;
            case 0x020A117C: {
                const auto clip = take();
                if (valid()) animation.select(clip, host);
                break;
            }
            case 0x020A11B8: {
                const auto child = take();
                const auto parameter = take();
                if (valid()) host.spawn(child, Spawn{actor.side, actor.rotation[0].angle, actor.center.x >> 12,
                    actor.center.y >> 12, actor.altitude >> 12, actor.owner, parameter});
                break;
            }
            case 0x020B2134: host.audioControl(0, 81); break;
            case 0x020B3BF4: host.audioControl(0, 78); break;
            default: return stop(Error::unknownCommand);
        }
        return valid();
    }

private:
    static Actor::Filter filter(uint32_t tag) {
        using Filter = Actor::Filter;
        switch (tag) {
            case 0x020A0F28: return Filter::any;
            case 0x020A18DC: return Filter::enemy;
            case 0x020A18B4: return Filter::ally;
            case 0x020A18A0: return Filter::owner;
            case 0x020A1878: return Filter::firstTimer;
            case 0x020A1850: return Filter::secondTimer;
            default: return Filter::external;
        }
    }

    static Actor::Response response(uint32_t tag) {
        using Response = Actor::Response;
        switch (tag) {
            case 0x020A0F24: return Response::none;
            case 0x020A16C4: return Response::consume;
            case 0x020A1224: return Response::secondTimer;
            case 0x020A1234: return Response::directional;
            case 0x020A13B4: return Response::radial;
            case 0x020A1548: return Response::faceActor;
            case 0x020A16D0: return Response::faceOwner;
            default: return Response::external;
        }
    }
};

} // namespace spectrobes::battle
