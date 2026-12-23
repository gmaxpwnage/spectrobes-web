#pragma once

#include <cstdint>

namespace spectrobes {

// Model clip time is measured in 20.12 frames. The script observes the
// edge flags from the preceding tick, even for a clip held at its end.
struct AnimationTrack {
    bool present = false, playing = false, loop = false;
    int frame = 0, speed = 0, threshold = 0;
    uint16_t length = 0;
    bool finished = false, crossed = false;
    bool atEnd = false, atThreshold = false;

    void start(uint16_t frames) {
        length = frames;
        frame = 0;
        finished = crossed = atEnd = atThreshold = false;
    }

    // 020198A4. A loop discards the fractional overrun. Compare against
    // the threshold after wrapping or clamping to the last subframe.
    void advance() {
        if (!present) return;
        bool end = false, reached = false;
        if (playing) {
            frame = int32_t(uint32_t(frame) + uint32_t(speed));
            const int limit = int(length) << 12;
            end = frame >= limit;
            if (end) frame = loop ? 0 : limit - 1;
            reached = frame >= threshold;
        }
        finished = end && !atEnd;
        crossed = reached && !atThreshold;
        atEnd = end;
        atThreshold = reached;
    }
};

} // namespace spectrobes
