#pragma once

#include "tasks.hpp"
#include "ground.hpp"
#include "actors.hpp"

namespace spectrobes::map {

// 020A13A4 turns a keypad direction (8 is up, 6 is right) into a heading.
// Anything else faces down.
inline uint16_t keypadHeading(unsigned direction) {
    constexpr unsigned turns[] = {0, 7, 0, 1, 6, 0, 2, 5, 4, 3};
    return uint16_t(direction < 10 ? turns[direction] * eighthTurn : 0);
}

// 0209DF44 and 0209E000. The angle lookup uses 128 steps per octant.
struct Walk {
    bool active = false, run = false, ignoreGround = false;
    Vector3 target{};
    uint16_t remaining = 0, facing = 0;

    static uint16_t heading(Vector3 from, Vector3 to) {
        const int64_t x = int64_t(to.x)-from.x, z = int64_t(to.z)-from.z;
        const auto ax = std::abs(x), az = std::abs(z);
        const auto major = std::max(ax, az);
        const auto minor = std::min(ax, az);
        // At index 53, the rounded radian sum 6434+1608 converts to
        // 460807, just past the 112.5-degree cutoff (460800).
        const int boundary = x < 0 && az > ax ? 53 : 54;
        if (!major || (minor*4096 + major/2)/major < boundary*32) {
            if (az > ax) return z > 0 ? 0 : 4*eighthTurn;
            return (x < 0 ? 6 : 2)*eighthTurn;
        }
        return (z > 0 ? (x > 0 ? 1 : 7) : (x > 0 ? 3 : 5))*eighthTurn;
    }

    void start(Save& save, const Field& field, Vector3 destination, uint16_t ticks,
               bool running, uint16_t finalFacing) {
        active = true;
        run = running;
        target = destination;
        remaining = ticks;
        facing = finalFacing;
        save.location.heading = heading(field.position, target);
    }
};

struct Player {
    std::optional<std::vector<InteractionActor>> actors;
    Walk walk;
    Ground* ground = nullptr;
    std::optional<Ground> roomGround;
    Ground::Contact lastContact{};
    Vector3 lastPosition{};
    uint16_t roll = 0;
    Vector3 position{}, correction{}, model{}, shadow{};
    int height = 0, speed = 0;
    uint16_t heading = 0, slide = 0, slideHeading = 0;
    int16_t gait = 0, previousGait = 0;
    uint16_t animation = 0, requested = 0, modelPitch = 0, pitchDegrees = 0;
    uint16_t frame = 0, frameTick = 0, locked = 0;
    bool running = false, reverse = false;
    bool automatic = false, resume = false;
    int minX = INT32_MIN, maxX = INT32_MAX, minZ = INT32_MIN, maxZ = INT32_MAX;
    int trailDelay = 0;
    unsigned trailIndex = 0;
    std::array<Vector3, 16> trail{};
    std::array<bool, 16> valid{};
    bool hazard = false;
    uint8_t hazardTimer = 0;
    int8_t flash = 0;
    std::array<uint16_t, 7> partySlots{};
    Triggers triggers;
    bool triggersEnabled = false;
    bool steadyWalk = false;  // the walks of events go straight on, unlike the original

    // 0209EA6C. The arrival update follows the last interpolation tick.
    // It writes a trail sample even when the player has already stopped.
    template<class Host>
    void scriptedWalk(Save& save, Field& field, Tasks& tasks, Host& host) {
        if (walk.remaining) {
            auto approach = [&](int32_t& current, int32_t target) {
                current += (int64_t(target)-current) / walk.remaining;
            };
            approach(position.x, walk.target.x);
            approach(position.y, walk.target.y);
            approach(position.z, walk.target.z);
            --walk.remaining;
            speed = 1;
            gait = walk.run ? 8 : 0;
            heading = save.location.heading;
            animate(save, host);
            if (!walk.ignoreGround) {
                const auto way = position;
                resolveGround(save, field, tasks, host);
                // Where the ground ends, the original holds the player and makes up for the whole way in the last frames.
                if (steadyWalk && (position.x != way.x || position.z != way.z)) position = way, slide = 0;
            }
        } else {
            heading = save.location.heading = keypadHeading(walk.facing);
            speed = 0;
            animate(save, host);
            walk.active = false;
            if (host.entryEvent() == 618)
                walk.start(save, field, {0x674CC, 0x134CC, -397312}, 90, true, 8);
        }
        publish(field);
        if (speed > 0) {
            if (resume) host.sound(24);
            resume = false;
            host.clearPause();
        }
        recordTrail();
    }

    // 0209F890, 0209FA40. Acceleration tests the previous speed. Both
    // acceleration and braking can overshoot their target for one frame.
    void steer(unsigned held, bool active) {
        if (!active) return;
        running = !(held & 2);
        gait = running ? 8 : 0;
        constexpr int directions[] = {-1, 2, 6, -1, 4, 3, 5, -1, 0, 1, 7, -1, -1, -1, -1, -1};
        const int facing = directions[(held >> 4) & 15];
        if (facing < 0) {
            speed = speed > 0 ? speed - 168 : 0;
            return;
        }
        heading = facing * eighthTurn;
        const int limit = running ? 675 : 337;
        speed = speed < limit ? speed + (running ? 84 : 42) : limit;
    }

    // 0209EEC4. The leader's equipment can suppress the field effect.
    // Slots 1 and 255 are excluded. Zero-HP partners stay knocked out.
    bool damage(Party& party) const {
        auto reduce = [](uint16_t& hp) { hp = hp < 8 ? 1 : hp - hp / 8; };
        bool hit = party.equipment != 36 && party.equipment != 42;
        if (hit) reduce(party.hp);
        for (unsigned i = 0; i < party.members.size(); ++i) {
            if (partySlots[i] == 1 || partySlots[i] == 255 || !party.members[i]) continue;
            reduce(party.members[i]);
            hit = true;
        }
        return hit;
    }

    // 0209E284. The player task owns an intermediate pose. Only publish
    // it to the field after collision checks and event-trigger movement.
    template<class Host>
    void tick(Save& save, Field& field, Tasks& tasks, bool& showLayers, uint32_t& layers, Host& host) {
        if (walk.active) {
            scriptedWalk(save, field, tasks, host);
            return;
        }
        const auto pressed = host.pressed();
        if ((pressed & 0x600) && !field.scripted && field.request == Exit::idle &&
            save.mapId == 0xfffe && host.flag(159) && save.location.scene == 2)
            field.request = pressed & 0x400 ? Exit::mobile : Exit::mobileStatus;
        if (field.request != Exit::idle) {
            animate(save, host);
            return;
        }

        const auto flags = save.location.flags;
        if (flags == 0x2400 || flags == 0x2408) hazard = true;
        if (speed > 0) {
            if (host.entryEvent() != 618 && frameTick == 1) {
                const unsigned first = running ? 2 : 1;
                if (frame == first) host.sound(21);
                if (frame == first + 4) host.sound(22);
            }
            if (hazard && !hazardTimer) {
                if (damage(save.party)) {
                    flash = 8;
                    host.sound(35);
                }
                hazard = false;
            }
            hazardTimer = (hazardTimer + 1) & 63;
        }
        if (!automatic) input(save, field, tasks, host);
        else if (!field.scripted) automatic = backAway(save, host);
        else {
            speed = 0;
            steer(0, tasks.fieldActive);
            animate(save, host);
        }
        move();
        resolveGround(save, field, tasks, host);
        if (!automatic && triggersEnabled) {
            if (auto* trigger = triggers.contact(position, heading)) {
                if (trigger->flags & 1) advance(trigger->impulse);
                if (trigger->flags & 8) trigger->enabled = false;
                if (trigger->event != -1) {
                    tasks.queue(field, trigger->event);
                    if (showLayers) {
                        showLayers = false;
                        layers &= ~12u;
                    }
                    if (trigger->flags & 1) automatic = true;
                }
            }
        }
        if (field.heading != heading) trailDelay = 0;
        publish(field);
        host.finishPlayer();
        if (tasks.ready && !field.scripted) {
            tasks.top = tasks.bottom = std::clamp(int(flash), -16, 16);
            if (flash > 0) --flash;
        }
    }

    // 0209F0EC. A second probe after an edge correction only validates
    // the position. It does not fire the surface action or adjust height.
    template<class Host>
    void resolveGround(Save& save, Field& field, Tasks& tasks, Host& host) {
        auto* mesh = ground ? ground : (roomGround ? &*roomGround : nullptr);
        if (!mesh) {
            host.resolveGround();
            return;
        }
        const auto hit = mesh->probe(position);
        if (!hit) {
            const auto d = direction(heading);
            // 02039484 drops the fraction, unlike the rounded step of the walk itself.
            auto part = [&](int v) { return int(int64_t(v) * speed >> 12); };
            const Vector3 step{part(d.x), 0, part(d.z)};
            position = mesh->deflect(lastContact, lastPosition, step, position);
            if (const auto next = mesh->probe(position)) {
                lastPosition = position;
                lastContact = next->contact;
                slide = 0;
            } else {
                position = lastPosition;
                if (++slide > 8) slide = 1;
            }
            return;
        }
        slide = 0;
        position.y += (height >> 2)-hit->coordinates.y;
        lastPosition = position;
        lastContact = hit->contact;
        if (lastContact.material >= mesh->materials.size()) return;
        auto& material = mesh->materials[lastContact.material];
        // 0209F3D4
        roll = 0;
        switch (material.effect) {
            case 1: correction = {-hit->normal.x, -hit->normal.y, -hit->normal.z}; break;
            case 2: roll = mesh->tilt(hit->normal); break;
            case 4: save.surfaceFlag = true; break;
            case 6: hazard = true; break;
        }
        if (material.action == 1) transfer(material, save, field, tasks, host);
        if (material.action == 2) tasks.queue(field, uint16_t(material.argument-1));
    }

    // 020A0700. Some destinations are rewritten in the live material
    // table. The departure walk is chosen before the rewrite.
    template<class Host>
    void transfer(Ground::Material& surface, Save& save, Field& field, Tasks& tasks, Host& host) {
        auto& target = surface.argument;
        auto& source = save.location.flags;
        if ((surface.effect == 5 || surface.effect == 7) && !save.surfaceFlag) return;
        if (surface.effect == 5 && !walk.ignoreGround)
            departure(target, save, field, tasks, host);
        if (target == 0x4118 && host.flag(228)) return;
        unsigned sound = 19;
        bool play = true;
        const bool late = host.flag(228);
        if (source >= 0x1000 && source < 0x8000) {
            if (!late && target == 0x100) {
                save.display = source;
                sound = 13;
            } else if (late && target == 0x4408) {
                save.display = source;
                sound = 17;
                play = false;
            }
        }
        if (target == 0x4400 && host.flag(220)) target = 0x4408;
        if (target == 0x7400 && host.flag(253)) target = 0x7408;
        if ((target == 0x100 && source == 0x108) || (target == 0x108 && source == 0x100)) {
            save.transferDelay = 60;
            sound = 16;
        }
        if (target == 0x1218 || target == 0x1200 || target == 0x1208 || target == 0x1210)
            sound = 14;
        field.exitSound = uint8_t(sound);
        if (play) host.sound(sound);
        source = target;
        save.status = surface.destination;
        save.dug.fill(0);
        field.request = Exit::move;
        if (host.entryEvent() == 618) {
            source = 0x1218;
            save.location.position = {0x45CCC, 0, -253952};
            save.location.heading = 4*eighthTurn;
            field.request = Exit::reload;
            save.mapId = 169;
            walk.active = false;
        }
    }

private:
    // 020A0A04. Selected exits continue walking during the fade delay.
    template<class Host>
    void departure(unsigned target, Save& save, Field& field, Tasks& tasks, Host& host) {
        struct Path { unsigned map; int x, z; bool gated; };
        constexpr Path paths[] = {
            {0x1100,651264,-344064,true}, {0x2200,675840,-147456,true},
            {0x3100,811008,-245760,true}, {0x3300,278528,-581632,true},
            {0x4100,188416,-208896,true}, {0x4108,970752,-385024,true},
            {0x4128,532480,-548864,false}, {0x4208,266240,-217088,true},
            {0x4300,688128,-602112,false}, {0x4308,294912,-491520,false},
            {0x4400,221184,-110592,false}, {0x4408,221184,-110592,false},
            {0x5100,577536,-22528,false}, {0x5200,1024000,-421888,false},
            {0x5300,1130496,-667648,false}, {0x6100,516096,-401408,false},
            {0x6108,233472,-614400,false}, {0x6110,233472,-614400,false},
            {0x6200,589824,-319488,false}, {0x6208,147456,-319488,false},
            {0x7100,364544,-544768,true}
        };
        for (auto path : paths) {
            if (path.map != save.location.flags) continue;
            if (path.gated && !host.flag(228)) return;
            if (path.map == 0x7100 && target != 0x4408) return;
            walk.start(save, field, {path.x, field.position.y, path.z}, 40, false, 2);
            walk.ignoreGround = true;
            tasks.exitDelay = 70;
            return;
        }
    }

    void publish(Field& field) {
        field.position = model = shadow = position;
        field.heading = heading;
        model.y -= height >> 4;
        shadow.y = model.y - 409;
        shadow.z -= 409;
    }

public:
    // 020A9628..020A9718. Script commands address the first live
    // instance with this ID. Hiding an actor leaves it in the list.
    InteractionActor* findActor(uint16_t id) {
        if (actors)
            for (auto& actor : *actors)
                if (!actor.removed && actor.id == id) return &actor;
        return nullptr;
    }

    void walkActor(uint16_t id, Vector3 target, uint16_t ticks, uint16_t facing) {
        if (auto* actor = findActor(id)) {
            actor->destination = target;
            actor->remaining = ticks;
            actor->finalFacing = facing;
            actor->scripted = true;
            actor->heading = Walk::heading(actor->position,target);
        }
    }

    // 0209FD64 / 0209FEB8. The reach box is centered 1.5 units
    // ahead. Its vertical reference is the field's last published Y.
    void interact(const Field& field) {
        if (!actors) return;
        const auto step = direction(heading);
        const int64_t x = int64_t(position.x) + step.x*3/2;
        const int64_t z = int64_t(position.z) + step.z*3/2;
        for (auto& actor : *actors) {
            if (actor.removed || std::abs(actor.position.x-x) > 6144 ||
                std::abs(actor.position.z-z) > 6144 ||
                std::abs(int64_t(actor.position.y)-field.position.y) > 20480) continue;
            if (actor.target == 0xffff) actor.requested = actor.pending = true;
            else if (auto* target = findActor(actor.target)) target->requested = target->pending = true;
            // Even an unresolved redirect consumes this press.
            return;
        }
    }

private:
    // 0209F55C. Capture the trail before moving this frame.
    template<class Host>
    void input(const Save& save, const Field& field, const Tasks& tasks, Host& host) {
        const bool enabled = host.entryEvent() == 0xfffe && !locked && save.location.scene != 5;
        if (enabled && (host.pressed() & 1)) {
            if (actors) interact(field);
            else host.interact();
        }
        steer(enabled ? host.held() : 0, tasks.fieldActive);
        animate(save, host);
        if (speed > 0) {
            if (resume) host.sound(24);
            resume = false;
            host.clearPause();
        }
        if (!resume) recordTrail();
    }

    void recordTrail() {
        if (trailDelay > 0) {
            --trailDelay;
            return;
        }
        trail[trailIndex] = position;
        valid[trailIndex] = true;
        trailIndex = (trailIndex + 1) % trail.size();
        trailDelay = gait == 8 ? 8 : 16;
    }

    // 0209F734. When a contact event is released, reverse the facing
    // once and keep walking until the 32-frame lock has counted down.
    template<class Host>
    bool backAway(const Save& save, Host& host) {
        if (reverse) {
            reverse = false;
            if (!(heading % eighthTurn) && heading < 8 * eighthTurn)
                heading = (heading + 4 * eighthTurn) % (8 * eighthTurn);
            gait = 0;
            speed = 337;
            locked = 32;
        } else {
            if (!locked) return false;
            --locked;
            animate(save, host);
        }
        return true;
    }

    // 0209FA8C. Direction changes within the same gait keep the current
    // animation frame. Scripted dialogue always restarts the clip.
    template<class Host>
    void animate(const Save& save, Host& host) {
        constexpr int idle[] = {2, 3, 5, 8, 7, 6, 4, 1};
        if (!(heading % eighthTurn) && heading < 8 * eighthTurn) {
            requested = idle[heading / eighthTurn];
            if (speed > 0) requested += 8 + gait;
            else gait = -1;
        }
        const bool dialogue = save.location.scene == 5;
        if (requested != animation && (dialogue || host.animationTick())) {
            host.clip(requested, dialogue || gait != previousGait);
            animation = requested;
            if (!dialogue) previousGait = gait;
        }
        modelPitch = 0xffff - pitchDegrees * 182;
    }

    void advance(Vector3 direction) {
        position.x += fixedProduct(direction.x, speed);
        position.z += fixedProduct(direction.z, speed);
    }

    void move() {
        if (slide == 1) slideHeading = heading;
        if (slide && slide <= 8) slideHeading += (slide & 1 ? 1 : -1) * slide * eighthTurn;
        advance(direction(slide ? slideHeading : heading));
        if (slide) return;
        position.x = std::clamp(position.x + correction.x / 10, minX, maxX);
        position.y += correction.y / 10;
        position.z = std::clamp(position.z + correction.z / 10, minZ, maxZ);
        correction = {};
    }
};

} // namespace spectrobes::map
