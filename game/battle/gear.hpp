#pragma once

#include <array>
#include <cstdint>

// The models that a fighter wears in battle (Seq_Battle, overlay 4, 020A2038 to 020A3144): the player's equipment and
// the custom parts of the Spectrobes. Each has a script of its own that chooses clips, sounds and effects.
namespace spectrobes::battle {

struct Gear {
    static constexpr uint32_t noUpdate = 0x020A2B60, emptyScript = 0x020C1000;
    static constexpr int32_t middle = 0x100000, half = 0x800;
    enum Flag : uint16_t { takePlace = 256, addOffset = 512, takeAngles = 1024, takeFrames = 2048, takeAction = 4096, takeClip = 8192 };
    enum State : uint16_t { started = 256 };
    enum Life : uint8_t { fresh = 1, leaving = 2 };
    enum Lock : uint16_t { closed = 1, again = 2 };
    struct Clip {
        bool loaded = false;
        uint32_t frame = 0;                   // In 1/4096, of the clip's resource
        bool over = false;                    // +0xC, bit 1
        bool running = false, once = false;   // +0x10, bits 0 and 1
        uint32_t speed = 0;                   // +0x18
    };
    // The fighter it belongs to
    struct Wearer {
        uint16_t species = 0;                 // +0x5A
        int16_t health = 0;                   // +0x64
        uint16_t state = 0, action = 0;       // +0x6C and +0x78
        uint16_t reaction = 0, ending = 0;    // +0x6A and +0x338
        uint32_t left = 0;                    // +0xB4
        std::array<int32_t, 3> offset{}, at{}, angles{};  // +0xC4, +0xD0 and +0x118
        uint16_t clip = 0, clipMode = 0;      // +0x344 and +0x346
        std::array<Clip, 4> clips{};          // +0x2AC
    };

    uint32_t scripts = 0;                     // +0, the template: scripts from +0x18 on, by action. 0: a free place
    uint32_t update = noUpdate, script = emptyScript, back = 0, picture = 0;  // +4 to +0x10
    uint16_t wait = 1;
    uint8_t life = fresh;                     // +0x16. A new one stands still for the rest of its first frame.
    uint16_t side = 0, look = 0;              // +0x1C and +0x1E
    uint16_t state = 0, flags = 0;            // +0x20 and +0x22
    uint16_t lock = again, wanted = 0, action = 0;  // +0x24 to +0x28
    std::array<int32_t, 3> shift{}, at{}, angles{};  // +0x3C, +0x48 and +0x54
    uint16_t clip = 0, clipMode = 0;          // +0x60 and +0x62
    uint32_t speed = 0;                       // +0x64
    std::array<Clip, 4> clips{};              // +0x1EC, 28 bytes each

    // 020A25A8 without the files: a new one at its wearer.
    void begin(uint32_t scriptTable, const Wearer& w, uint16_t whichSide, uint16_t firstLook, uint16_t firstAction, uint32_t clipSpeed) {
        *this = {};
        scripts = scriptTable, side = whichSide, look = firstLook, wanted = firstAction, speed = clipSpeed;
        at = {w.at[0] * 4096 + half, w.at[1] * 4096 + half, w.at[2] * 4096};
        angles = {w.angles[0] * 4096 + half, 0, 0};
    }

    // The updates that a script installs (+4): a model for one of the four weapons shows only while the side has that
    // weapon (+0x332). Look 4 has nothing to see.
    bool tick(uint16_t weapon) {
        unsigned own;
        switch (update) {
        case 0x020A74A8: own = 3; break;
        case 0x020A7520: own = 2; break;
        case 0x020A7598: own = 1; break;
        case 0x020A7610: own = 0; break;
        default: return update == noUpdate;
        }
        look = weapon == own ? 0 : 4;
        return true;
    }

    // The first word of a template (+0), called at the end of 020A2520. Each of the 152 templates has a function of its
    // own, but there are only three kinds: all models go with their wearer, three keep their own frames, and three
    // take over its clips too.
    static uint16_t following(uint32_t setup) {
        constexpr uint16_t all = takePlace | addOffset | takeAngles | takeFrames | takeAction;
        switch (setup) {
        case 0x020A3EF4: case 0x020BA314: case 0x020BA59C: return all & ~takeFrames;
        case 0x020A4BD8: case 0x020A4C24: case 0x020A4C70: return all | takeClip;
        default: return all;
        }
    }

    // Scripts run and places change only then.
    bool active() const { return scripts && !(life & fresh); }

    // 020A24B4, after each frame: new ones begin to move, and those that leave free their place.
    void settle() {
        if (!scripts) return;
        life &= uint8_t(~fresh);
        if (life & leaving) life &= uint8_t(~leaving), scripts = 0;
    }

    // An actor that a script starts (0209F8B0)
    struct Launch {
        uint32_t row = 0, first = 0, second = 0, argument = 0;
        std::array<int32_t, 3> offset{};
        int place = -1;                       // Of the side's fighter where it starts, if that one lives; -1: the wearer
    };

    // 020A3144: a clip for each of the four parts of the model. `host.bind(part, clip)` connects it to its bones.
    template<class Host> void play(uint16_t number, uint16_t mode, Host& host) {
        clip = number, clipMode = mode;
        for (unsigned part = 0; part < clips.size(); ++part) {
            Clip& c = clips[part];
            if (!c.loaded) continue;
            host.bind(part, number);
            c.speed = speed;
            c.once = mode & 1, c.running = !(mode & 2);
        }
    }

    // 020A22BC for one place. The host also has word(address), of the scripts, level(slot), the wearer's equipment's
    // (bits 20 to 23 at +0x4C) by its place at the side's +8, sound(bank, number), aim(cone, distance) and forget() for the
    // wearer's candidate at +0x3C (0209F1A8 and 0209EFE4), launch(Launch) and command(address, gear, goes on), which runs
    // the others and returns whether it knows the address.
    template<class Host> void step(const Wearer* wearer, Host& host) {
        if (!active()) return;
        if (!(lock & closed) && wanted) {
            const uint16_t next = wanted & 255;
            if (lock & again || action != next) state |= started, choose(next, host);
        }
        if (wearer && flags & takeAction && wearer->state & started) choose(wearer->action, host);
        if (!--wait)
            while (command(host)) {}
        if (flags & takeClip && clip != wearer->clip) play(wearer->clip, wearer->clipMode, host);
    }

    // 020A2038 for one active place, before the drawing. Returns where the model stands; `arena` is where the arena does.
    struct Pose {
        std::array<int32_t, 3> at{};          // Along, across and up
        std::array<uint16_t, 3> angles{};
        uint32_t look = 0;
    };
    Pose follow(const Wearer& w, bool worn, const std::array<int32_t, 3>& arena) {
        if (worn) {
            if (flags & takePlace) at = w.at;
            if (flags & addOffset)
                for (unsigned i = 0; i < 3; ++i) at[i] += w.offset[i];
            if (flags & takeAngles) angles = w.angles;
            if (flags & takeFrames)
                for (unsigned i = 0; i < clips.size(); ++i)
                    if (clips[i].loaded && w.clips[i].loaded)
                        clips[i].frame = w.clips[i].frame, clips[i].running = w.clips[i].running, clips[i].once = w.clips[i].once;
        }
        Pose pose;
        for (unsigned i = 0; i < 3; ++i) {
            pose.at[i] = int32_t(uint32_t(at[i]) + uint32_t(shift[i]) + (uint32_t(arena[i]) << 12)) - (i < 2 ? middle : 0);
            pose.angles[i] = uint16_t(angles[i] >> 12);
        }
        const bool gone = w.species && !w.health && w.ending == 4 && w.reaction == 4 && !w.left;
        pose.look = gone ? 4 : look;
        wanted = 0, state &= uint16_t(~started);
        return pose;
    }

private:
    template<class Host> void choose(uint16_t next, Host& host) {
        action = next;
        script = host.word(scripts + 0x18 + 4 * next);
        wait = 1;
    }
    bool repeat() {  // The same command again in the next frame
        wait = 1, script -= 4;
        return false;
    }

    // Returns whether the next command runs in the same frame.
    template<class Host> bool command(Host& host) {
        const uint32_t code = host.word(script);
        const auto argument = [&](unsigned i = 0) { return host.word(script + 4 * i); };
        if (code >> 31) {  // 020A2D3C
            wait = uint16_t(code), picture = argument(1), script += 8;
            return false;
        }
        script += 4;
        switch (code) {
        case 0x020A2B64: script = back; return true;
        case 0x020A2B74: case 0x020A2BB8: case 0x020A2BFC: case 0x020A2C40: {
            // One of several scripts, by the level of a piece of equipment. It comes back behind the list.
            const unsigned slot = code == 0x020A2B74 ? 3 : code == 0x020A2BB8 ? 2 : code == 0x020A2BFC ? 1 : 0;
            back = script + 4 + 4 * argument();
            script = argument(1 + host.level(slot));
            return true;
        }
        case 0x020A2C84: flags &= uint16_t(~argument()), script += 4; return true;
        case 0x020A2CB4: host.sound(argument(), argument(1)), script += 8; return true;
        case 0x020A2CE4: update = argument(), script += 4; return true;
        case 0x020A2D04: wait = argument() & 255, script += 4; return false;
        case 0x020A2D28: script -= 4; return false;
        case 0x020A2D74: script = host.word(scripts + 0x18 + 4 * (argument() & 255)), state |= started; return true;
        case 0x020A2DA4:
            action = argument() & 255, lock = uint16_t(argument() >> 16);
            update = noUpdate, script += 4;
            return true;
        case 0x020A2DDC: case 0x020A2E0C:
            for (Clip& c : clips) c.running = code == 0x020A2DDC;
            return true;
        case 0x020A2E38:
            for (Clip& c : clips)
                if (c.loaded) c.frame = uint32_t(uint16_t(argument())) << 12;
            script += 4;
            return true;
        case 0x020A2E80:  // Until the clip has come to a time
            if (clips[0].frame < argument()) return repeat();
            script += 4;
            return true;
        case 0x020A2EC0:  // Until it is at a frame
            if (uint32_t(int32_t(clips[0].frame) >> 12) != argument()) return repeat();
            script += 4;
            return true;
        case 0x020A2F04: return clips[0].over || repeat();
        case 0x020A2F34: play(uint16_t(argument()), uint16_t(argument() >> 16), host), script += 4; return true;
        case 0x020A2F74: look = 0; return true;
        case 0x020A2F84: look = 4; return true;
        case 0x020A2F94: case 0x020A3054: {
            const bool other = code == 0x020A2F94;
            const auto length = [&](unsigned i) { return int32_t(argument(i) << 12); };
            host.launch(Launch{argument(), argument(1), argument(2), argument(6), {length(4), length(5), length(3)}, other ? int(argument(7)) : -1});
            script += other ? 32 : 28;
            return true;
        }
        case 0x020A30D4: host.aim(uint16_t(argument()), int32_t(argument(1) << 12)), script += 8; return true;
        case 0x020A3124: host.forget(); return true;
        default: {
            bool goesOn = true;
            if (!host.command(code, *this, goesOn)) return false;
            return goesOn;
        }
        }
    }
};

} // namespace spectrobes::battle
