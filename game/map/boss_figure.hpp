#pragma once

#include <functional>
#include <optional>

#include "../graphics/animation_track.hpp"
#include "actors.hpp"
#include "transition.hpp"

namespace spectrobes::map {

// A boss that stands on the map before and after its battle, named "fBoss" in
// the game (ASUE, ARM9 overlay 1). It uses the model of the battle.
struct BossFigure {
    enum class Action : uint16_t { none = 0, collapse = 1, wait = 3 }; // Rows of the model record.
    enum class Sound : uint16_t { none = 0, husk = 55, vanish = 58 };

    static constexpr uint16_t firstModel = 35;
    static constexpr uint16_t huskOwner = 39;                // B501 leaves a body behind.
    static constexpr uint16_t huskModel = 110, huskTexture = 109; // B501_death
    static constexpr uint16_t huskFlag = 609, finalEvent = 253;
    static constexpr int32_t scale = 0x333;
    static constexpr int32_t sight = 25 * 4096;
    static constexpr int32_t collapseEnd = 20 * 4096;
    static constexpr uint8_t opaque = 31;

    // What the figure reads from the cartridge.
    struct Files {
        std::function<Bytes(uint16_t enemy)> modelRecord;
        std::function<std::optional<uint16_t>(uint16_t file, int16_t clip)> clipLength;
        std::function<uint16_t(uint16_t model)> diffuse; // Color of the first material.
    };

    Action action = Action::none;
    uint16_t enemyNumber = 0, model = 0, texture = 0, clipFile = 0;
    int16_t clipNumber = 0;
    AnimationTrack clip;
    uint16_t diffuse = 0;                // Five bits for each channel.
    uint8_t alpha = opaque, opacity = 0; // As drawn, and by distance.
    uint16_t ticks = 0;                  // Since the boss event began.
    bool drawn = true, gone = false;
    Vector3 displayed{};

    // 1 to 7 for B101 to B701.
    static uint16_t enemy(uint16_t model) { return uint16_t((model - firstModel + 1) * 100 + 1); }

    // 020AF86C. `story` tells whether a flag of the story is set.
    template<class Flag>
    static BossFigure place(const InteractionActor& actor, uint16_t model, uint32_t behavior, const Save& save,
                            const Field& field, const Files& files, Flag&& story) {
        BossFigure boss;
        if (behavior == 0) boss.action = Action::wait;
        if (behavior == 1) boss.action = Action::collapse;
        if (model == huskOwner && !field.bossEvent && story(huskFlag)) {
            boss.becomeHusk(files);
        } else if (model >= firstModel && model < firstModel + 7) {
            boss.load(enemy(model), files);
            // Without an event to wait for, the husk replaces the boss at once.
            if (model == huskOwner && field.bossEvent && boss.action == Action::collapse && save.mapId == 0xFFFE)
                boss.clip.frame = collapseEnd;
        }
        boss.look(actor, field);
        return boss;
    }

    // The end of 020AF86C, for a host that places the player after it read the room
    void look(const InteractionActor& actor, const Field& field) {
        drawn = near(actor, field);
        opacity = drawn ? opaque : 0;
        if (actor.hidden) drawn = false;
    }

    // 020AF41C. `offset` is where the rolling floor moves the figure. The clip
    // advances elsewhere, with all others.
    Sound tick(InteractionActor& actor, Vector3 offset, const Save& save, Field& field, const Files& files) {
        walk(actor);
        displayed = {actor.position.x, actor.position.y + offset.y, actor.position.z + offset.z};
        if (!field.bossEvent) {
            if (!gone && !actor.hidden) fadeByDistance(actor, field);
            return Sound::none;
        }
        auto sound = !ticks && save.mapId != finalEvent ? Sound::vanish : Sound::none;
        if (action == Action::collapse) {
            clip.playing = true;
            if (clip.frame >= collapseEnd) {
                becomeHusk(files);
                field.bossEvent = false;
                sound = Sound::husk;
            }
        } else if (action == Action::wait) {
            dissolve(field);
        }
        ++ticks;
        return sound;
    }

private:
    static bool near(const InteractionActor& actor, const Field& field) {
        const int distance = actor.position.z - field.position.z;
        return (distance < 0 ? -distance : distance) < sight;
    }

    // 020AFE10 and 020B0028. The clip of the collapse waits for its event.
    void load(uint16_t enemy, const Files& files) {
        const auto record = files.modelRecord ? files.modelRecord(enemy) : Bytes{};
        if (!record.data) return;
        enemyNumber = enemy;
        model = record.half(0);
        texture = record.half(2);
        diffuse = files.diffuse ? files.diffuse(model) : 0;
        clipFile = record.half(16);
        clipNumber = int16_t(record.half(24 + 8 * unsigned(action)));
        clip.present = clipFile != 0;
        clip.playing = clip.loop = action != Action::collapse;
        clip.speed = 2048;
        if (clipFile && files.clipLength) clip.start(files.clipLength(clipFile, clipNumber).value_or(0));
    }

    // 020AFC48, 020AFBE0 and 020AFCE4
    void becomeHusk(const Files& files) {
        model = huskModel;
        texture = huskTexture;
        diffuse = files.diffuse ? files.diffuse(model) : 0;
        alpha = opaque;
        clipFile = 0;
        clipNumber = 0;
        clip = {};
    }

    static void walk(InteractionActor& actor) {
        if (!actor.remaining) {
            actor.scripted = false;
            return;
        }
        auto approach = [&](int32_t& value, int32_t target) { value += (target - value) / actor.remaining; };
        approach(actor.position.x, actor.destination.x);
        approach(actor.position.y, actor.destination.y);
        approach(actor.position.z, actor.destination.z);
        --actor.remaining;
    }

    // 020AF740
    void fadeByDistance(const InteractionActor& actor, const Field& field) {
        if (near(actor, field)) {
            if (opacity < opaque) ++opacity;
            drawn = true;
        } else if (opacity) {
            --opacity;
        } else {
            drawn = false;
        }
        alpha = opacity;
    }

    // Every second tick the figure grows darker. Once black, it turns clear.
    void dissolve(Field& field) {
        const bool step = ticks % 2 == 0;
        unsigned red = diffuse & 31, green = diffuse >> 5 & 31, blue = diffuse >> 10 & 31;
        if (step) red -= red > 0, green -= green > 0, blue -= blue > 0;
        diffuse = uint16_t(red | green << 5 | blue << 10);
        if (diffuse) return;
        if (!alpha) {
            field.bossEvent = false;
            gone = true;
        } else if (step) {
            --alpha;
        }
    }
};

} // namespace spectrobes::map
