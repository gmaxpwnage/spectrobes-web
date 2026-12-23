#pragma once

#include "transition.hpp"
#include "../core/geometry.hpp"

namespace spectrobes::map {

// The Jet Pack takes the player out of a dig site (overlay 1, 020A1508 to 020A1718). In a field that starts with
// save+0x878, this stands where the player would, without a partner, enemies, people or weather. The player puts on the
// Jet Pack, rises out of the picture after a second and lands where the planet was entered.
struct Flight {
    static constexpr int size = 4 * 4096, sound = 26;
    int velocity = 0, frame = 0;
    uint16_t base = 0;     // +0x50, the last sequence is ten further
    uint16_t shown = 1;    // +0x9E
    Vector3 position{};
    int shadowSize = size;
    Vector3 body{}, shadow{};
    uint16_t pitch = 0;
    bool stops = false;    // the last picture stays

    // 020A17FC. The view starts from here, too.
    void start(const Save& save, Field& field) {
        position = field.position = save.location.position;
        field.focus = {position.x, position.y, position.z - 40960};
        body = lifted();
        const int drop = 409;
        shadow = {position.x, position.y - drop - (size >> 4), position.z - drop};
    }
    // 020A1588. `step` and `time` are those of the picture on show. Returns the sequence to begin, if any.
    template <class Host>
    int tick(Save& save, Field& field, unsigned pitchDegrees, bool evenFrame, unsigned step, unsigned time, Host& host) {
        const uint16_t wanted = velocity > 0 ? uint16_t(base + 10) : 2;
        int begins = 0;
        if ((save.location.scene == 5 || evenFrame) && wanted != shown) begins = shown = wanted, step = time = 0;
        pitch = uint16_t(0xFFFF - 182 * pitchDegrees);
        if (frame == 20) base = 15, velocity = 1;
        if (frame == 60) host.sound(sound);
        if (frame > 60) {
            position.y += velocity, velocity += 204;
            if (shadowSize > 0) shadowSize = int(shadowSize - 0.05 * 4096);
        }
        if (frame == 120) {
            save.location.flags = save.display, save.status = 88, save.flies = 0;
            field.request = Exit::transfer;
        }
        ++frame;
        stops = step == 8 && time == 14;
        body = lifted();
        return begins;
    }

private:
    Vector3 lifted() const { return {position.x, position.y - (size >> 4), position.z}; }
};

} // namespace spectrobes::map
