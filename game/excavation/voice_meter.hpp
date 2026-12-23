#pragma once

#include <algorithm>
#include "../sound/microphone.hpp"

namespace spectrobes::excavation {

using spectrobes::VoiceSamples;

struct VoiceMeter : MicrophoneMeter {
    void sample(const VoiceSamples& samples, bool timed) {
        push(peak(samples));
        if (timed && level < 9) level = 0;
    }

    int band() const { return std::min(15, level / 12); }

    // 020A4E9C maps the bottom five and top four bands to variants 1 and 2.
    int variant() const { return band() < 5 ? 1 : band() < 12 ? 0 : 2; }

    // 020A5018 covers the unfilled portion with six 32-pixel sprites.
    // Fully uncovered sprites are parked beyond the right screen edge.
    struct Segment { int x, frame; };
    Segment segment(int i) const {
        const int covered = 192 - level - 32 * i;
        if (covered <= 0) return {384, -1};
        return {224 - 32 * i, std::max(0, 32 - covered)};
    }
};

struct VoiceChallenge {
    enum class Mode : uint16_t { sustain, timed };
    enum class Prompt { none, shortHold, longHold, hide };
    struct Outcome {
        bool success = false;
        bool stop = false;
        Prompt prompt = Prompt::none;
    };

    VoiceMeter meter;
    Mode mode = Mode::sustain;
    uint16_t low = 0, high = 0;
    int16_t duration = 0;
    uint16_t held = 0, elapsed = 0, variant = 0;
    uint16_t profile = 0, variantGroup = 0;

    // 020A50E4 reads the packed halfword from the selected fossil's
    // descriptor. The eight profiles live at 020B33BC.
    void configure(uint16_t descriptor) {
        struct Window { uint16_t min, max; int16_t ticks; };
        constexpr Window windows[] = {
            {1, 7, 90}, {4, 11, 90}, {3, 17, 60}, {7, 17, 60},
            {11, 17, 60}, {15, 17, 60}, {11, 17, 90}, {15, 17, 90}
        };
        profile = (descriptor >> 6) & 7;
        variantGroup = (descriptor >> 2) & 15;
        const auto window = windows[profile];
        low = window.min;
        high = window.max;
        duration = window.ticks;
        mode = Mode::sustain;
    }

    void start() {
        meter = {};
        held = elapsed = 0;
    }

    // 020A4EE0. Moving outside the inclusive window loses all progress.
    Outcome sustain() {
        const int band = meter.band();
        if (band < low || band > high) {
            const auto prompt = held ? Prompt::hide : Prompt::none;
            held = 0;
            return {false, false, prompt};
        }
        Prompt prompt = Prompt::none;
        if (held == 0) prompt = duration == 90 ? Prompt::longHold : Prompt::shortHold;
        if (++held < duration) return {false, false, prompt};
        variant = 0;
        return {true, false, Prompt::hide};
    }

    // 020A47D4 and 020A4594 test success before processing a simultaneous
    // stop tap. The caller still runs the success sequence in that case.
    Outcome update(const VoiceSamples& samples, bool stopTapped) {
        const bool timed = mode == Mode::timed;
        meter.sample(samples, timed);
        Outcome out;
        if (timed) {
            if (++elapsed >= 300) {
                if (meter.level) {
                    variant = uint16_t(meter.variant());
                    out.success = true;
                } else {
                    out.stop = true;
                }
            }
        } else {
            out = sustain();
            out.stop = ++elapsed >= 1800;
        }
        out.stop |= stopTapped;
        return out;
    }
};

} // namespace spectrobes::excavation
