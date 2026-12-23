// The sixteen channels of the sound hardware: waves of 8 or 16 bits or ADPCM, square waves and noise. A sample is held until the next
// one, as on the console, and each of the page's samples is the average over its time.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <vector>

#include "sound_driver.hpp"

namespace spectrobes::sound {

using Samples = std::vector<float>;

// The console's ADPCM: four bits for a sample, after a word with the first value and place in the table
inline Samples unpackAdpcm(const uint8_t* data, size_t size) {
    static constexpr int8_t moves[] = {-1, -1, -1, -1, 2, 4, 6, 8};
    static constexpr int16_t steps[] = {
        7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209,
        230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
        3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086,
        29794, 32767};
    Samples out;
    if (size < 4) return out;
    out.reserve((size - 4) * 2);
    int value = int16_t(data[0] | data[1] << 8), index = std::min(data[2] & 127, 88);
    for (size_t i = 4; i < size; ++i)
        for (int half : {data[i] & 15, data[i] >> 4}) {
            const int step = steps[index];
            const int change = (step >> 3) + (half & 1 ? step >> 2 : 0) + (half & 2 ? step >> 1 : 0) + (half & 4 ? step : 0);
            value = half & 8 ? std::max(value - change, -32767) : std::min(value + change, 32767);
            index = std::clamp(index + moves[half & 7], 0, 88);
            out.push_back(float(value) / 32768);
        }
    return out;
}
inline Samples unpackWave(unsigned format, const uint8_t* data, size_t size) {
    if (format == 2) return unpackAdpcm(data, size);
    Samples out(format ? size / 2 : size);
    for (size_t i = 0; i < out.size(); ++i) out[i] = format ? float(int16_t(data[2 * i] | data[2 * i + 1] << 8)) / 32768 : float(int8_t(data[i])) / 128;
    return out;
}

class Mixer {
public:
    static constexpr double clock = 33513982.0 / 2;

    // Whether a wave that does not repeat is over
    bool ended(int number) const { return !channels[size_t(number)].running; }

    // Adds `count` pairs of samples at `rate` for a second. The hardware takes new orders first.
    void play(std::array<Voice, 16>& voices, float* out, unsigned count, double rate) {
        for (size_t i = 0; i < 16; ++i) {
            auto& v = voices[i];
            auto& c = channels[i];
            if (v.started) begin(c, v), v.started = false;
            if (!v.on) c.running = false;
            if (!c.running) continue;
            static constexpr int shifts[] = {0, 1, 2, 4};
            const float level = float(v.volume) / 128 / float(1 << shifts[v.shift & 3]), right = pan(v.pan), left = 1 - right;
            const double step = clock / (v.timer ? v.timer : 0x10000) / rate;
            for (unsigned n = 0; n < count && c.running; ++n) {
                const float s = next(c, step) * level;
                out[2 * n] += s * left, out[2 * n + 1] += s * right;
            }
        }
    }

private:
    struct State {
        bool running = false, loops = false;
        uint8_t kind = 0, duty = 0;
        std::shared_ptr<const Samples> samples;
        size_t loopStart = 0, at = 0;
        double part = 0;        // of the sample that sounds now, already over
        unsigned noise = 0x7FFF;
        float value = 0;
    };
    std::array<State, 16> channels;
    std::map<const uint8_t*, std::shared_ptr<const Samples>> known;

    static float pan(uint8_t v) { return v == 127 ? 1.0f : float(v) / 128; }
    void begin(State& c, const Voice& v) {
        c = {};
        c.running = true, c.kind = v.kind, c.duty = v.duty;
        if (v.kind == Voice::wave) {
            auto& found = known[v.sound.data];
            if (!found) found = std::make_shared<const Samples>(unpackWave(v.sound.format, v.sound.data, v.sound.size));
            c.samples = found, c.loops = v.sound.loops;
            const size_t start = v.sound.loopStart;
            c.loopStart = v.sound.format == 2 ? (start ? start - 1 : 0) * 8 : v.sound.format ? start * 2 : start * 4;
            if (c.samples->empty() || c.loopStart >= c.samples->size()) c.running = false;
        }
        c.value = c.running ? sample(c) : 0;
    }
    static float sample(State& c) {
        if (c.kind == Voice::wave) return (*c.samples)[c.at];
        if (c.kind == Voice::square) return int(c.at & 7) >= 7 - (c.duty & 7) ? 1.0f : -1.0f;
        const bool carry = c.noise & 1;
        c.noise >>= 1;
        if (carry) c.noise ^= 0x6000;
        return carry ? -1.0f : 1.0f;
    }
    static void advance(State& c) {
        ++c.at;
        if (c.kind == Voice::wave && c.at >= c.samples->size()) {
            if (!c.loops) return void((c.running = false, c.value = 0));
            c.at = c.loopStart;
        }
        c.value = sample(c);
    }
    static float next(State& c, double step) {
        double left = step, sum = 0;
        while (left >= 1 - c.part && c.running) {
            const double now = 1 - c.part;
            sum += now * c.value, left -= now, c.part = 0, advance(c);
        }
        if (c.running) sum += left * c.value, c.part += left;
        return float(sum / step);
    }
};

} // namespace spectrobes::sound
