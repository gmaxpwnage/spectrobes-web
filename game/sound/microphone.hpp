#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

using VoiceSamples = std::array<int16_t, 128>;

// Overlay 5 at 020AF124 and overlay 6 at 0209CBB4 ignore negative
// excursions and clipped samples. Calibration also applies a noise gate.
struct MicrophoneMeter {
    std::array<int32_t, 8> peaks{};
    uint16_t next = 0;
    uint16_t level = 0;

    static int peak(const VoiceSamples& samples) {
        int highest = 1024;
        for (int sample : samples)
            if (sample > highest && sample < 6144) highest = sample;
        return highest - 1024;
    }

    // 020A4958 and 0209CC0C include the zeroes at startup. The mean
    // is truncated before scaling the level to the 192-pixel meter.
    void push(int value) {
        peaks[next] = value;
        next = (next + 1) % peaks.size();
        int sum = 0;
        for (int sample : peaks) sum += sample;
        level = uint16_t((sum / 8) * 192 / 5120);
    }
};

} // namespace spectrobes
