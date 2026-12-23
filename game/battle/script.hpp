#pragma once

#include "actor.hpp"
#include "../graphics/animation_track.hpp"
#include <cstddef>

namespace spectrobes::battle {

// A borrowed view of overlay data. Original addresses are identifiers within
// the image, including the handler tags in the action streams.
struct ScriptImage {
    const uint8_t* data;
    size_t length;
    uint32_t base;

    bool word(uint32_t address, uint32_t& result) const {
        if (address < base || (address & 3)) return false;
        const size_t offset = address - base;
        if (offset > length || length - offset < 4) return false;
        const auto* p = data + offset;
        result = p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24;
        return true;
    }
};

struct ScriptCursor {
    enum class Error { none, badAddress, unknownCommand, runaway, missingActor };
    ScriptImage image;
    uint32_t cursor = 0, command = 0;
    Error error = Error::none;
    uint8_t repeats = 0;

    explicit ScriptCursor(ScriptImage image) : image(image) {}

    uint32_t read(uint32_t address) {
        uint32_t result = 0;
        if (!image.word(address, result)) error = Error::badAddress;
        return result;
    }

    uint32_t take() {
        const auto result = read(cursor);
        if (valid()) cursor += 4;
        return result;
    }

    bool valid() const { return error == Error::none; }

    bool stop(Error reason) {
        if (valid()) error = reason;
        cursor = command;
        return false;
    }

    // The game trusts its data. Bound a single burst so a corrupt branch
    // cannot lock up the host. Polling and delays start a fresh burst.
    uint32_t fetch() {
        command = cursor;
        if (++burst > 4096) error = Error::runaway;
        return valid() ? take() : 0;
    }

    bool suspend() {
        burst = 0;
        return false;
    }

    bool retry(MovingObject& body) {
        body.wait = 1;
        cursor = command;
        return suspend();
    }

    Instruction timedFrame(uint32_t duration) {
        const auto value = take();
        suspend();
        if (!valid()) return {Instruction::Op::external};
        return {Instruction::Op::wait, uint16_t(duration), value};
    }

private:
    unsigned burst = 0;
};

// 0209DD70..0209E0C8. An attack may originate at a different unit
// from the one that owns it. In particular, targeting keeps the attacker's
// stats but uses the target's translation and orientation for placement.
struct Launch {
    enum class Source { self, target, oppositePartner, teammate, opponent };
    uint32_t definition = 0, argument = 0;
    int facing = 0, distance = 0;
    Vector3 angles{};
    Source source = Source::self;
    unsigned teammate = 0;
    bool attach = false;

    // 0209F9B0. The three rotations are applied in stages. Preserve
    // the rounding at each product, especially for negative offsets.
    void place(Actor& actor, const MovingObject& anchor, const MovementTables& tables,
               bool includeOffset = true) const {
        const auto offset = includeOffset ? anchor.offset : Vector3{};
        auto angle = [&](unsigned axis, int delta) {
            return int32_t(uint32_t(anchor.rotation[axis].angle) + uint32_t(delta)) >> 18;
        };
        const int yaw = angle(0, angles.z);
        const int pitch = angle(1, angles.x);
        const int roll = angle(2, angles.y);
        const int flat = fixedProduct(tables.sin(pitch + 256), distance);
        const int rise = fixedProduct(tables.sin(pitch), distance);
        const int lateral = fixedProduct(tables.sin(yaw), flat);
        const int sine = tables.sin(roll), cosine = tables.sin(roll + 256);
        actor.center.x = anchor.center.x + offset.x
            + fixedProduct(cosine, lateral) + fixedProduct(sine, rise);
        actor.center.y = anchor.center.y + offset.z + fixedProduct(tables.sin(yaw + 256), flat);
        actor.altitude = anchor.altitude + offset.y
            + fixedProduct(sine, lateral) - fixedProduct(cosine, rise);
    }
};

struct Animation {
    using Track = AnimationTrack;

    void advance() {
        for (auto& track : tracks) track.advance();
    }
    std::array<Track, 4> tracks{};
    uint16_t index = 0, options = 0;
    int speed = 4096;

    void play(bool enabled) {
        for (auto& track : tracks) track.playing = enabled;
    }

    void seek(uint16_t frame) {
        for (auto& track : tracks)
            if (track.present) track.frame = frame << 12;
    }

    // 0209F2F8, 020A1F40. Each animation row selects up to four model clips.
    // The model service resolves the clip index and duration.
    template<class Host>
    void select(uint32_t packed, Host& host) {
        index = uint16_t(packed);
        options = packed >> 16;
        for (unsigned i = 0; i < tracks.size(); ++i) {
            auto& track = tracks[i];
            if (!track.present) continue;
            host.bindClip(index, i, track);
            track.speed = speed;
            track.loop = options & 1;
            track.playing = !(options & 2);
        }
    }
};

} // namespace spectrobes::battle
