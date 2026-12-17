#pragma once

#include "tasks.hpp"
#include "triggers.hpp"

namespace spectrobes::map {

struct Player {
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
        if (!automatic) input(save, tasks, host);
        else if (!field.scripted) automatic = backAway(save, host);
        else {
            speed = 0;
            steer(0, tasks.fieldActive);
            animate(save, host);
        }
        move();
        host.resolveGround();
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
        field.position = model = shadow = position;
        if (field.heading != heading) trailDelay = 0;
        field.heading = heading;
        model.y -= height >> 4;
        shadow.y = model.y - 409;
        shadow.z -= 409;
        host.finishPlayer();
        if (tasks.ready && !field.scripted) {
            tasks.top = tasks.bottom = std::clamp(int(flash), -16, 16);
            if (flash > 0) --flash;
        }
    }

private:
    // 0209F55C. Capture the trail before moving this frame.
    template<class Host>
    void input(const Save& save, const Tasks& tasks, Host& host) {
        const bool enabled = host.entryEvent() == 0xfffe && !locked && save.location.scene != 5;
        if (enabled && (host.pressed() & 1)) host.interact();
        steer(enabled ? host.held() : 0, tasks.fieldActive);
        animate(save, host);
        if (speed > 0) {
            if (resume) host.sound(24);
            resume = false;
            host.clearPause();
        }
        if (resume) return;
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
