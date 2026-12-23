// What the two speakers play, in steps of one frame. The page takes the samples of each frame.
#pragma once

#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>

#include "../sound/sound_library.hpp"

namespace app {

class Speaker {
public:
    static constexpr unsigned rate = 48000;

    // The sound of a film has its own channel: mono, or left and right in turn.
    class Stream {
        std::vector<int16_t> samples;
        size_t at = 0;
        unsigned tracks = 1;
        double step = 1, part = 0;
        uint64_t played = 0;
        bool playing = false;
        friend class Speaker;
    public:
        void open(unsigned channels, unsigned sampleRate) { *this = {}, tracks = std::max(1u, channels), step = double(sampleRate) / rate; }
        void put(int16_t sample) { samples.push_back(sample); }
        void start() { playing = true; }
        void close() { *this = {}; }
        uint64_t heard() const { return played; }  // samples of each track
    };
    Stream film;
    std::unique_ptr<spectrobes::sound::Library> game;  // all other sounds

    // The next `count` pairs of samples
    void play(unsigned count) {
        mixed.assign(2 * count, 0);
        if (game) game->frame(), game->play(mixed.data(), count, rate);
        if (film.playing) {
            for (unsigned i = 0; i < count; ++i) {
                if (film.at + film.tracks > film.samples.size()) break;
                for (unsigned side = 0; side < 2; ++side)
                    mixed[2 * i + side] += float(film.samples[film.at + std::min(side, film.tracks - 1)]) * (film.tracks == 1 ? 0.5f : 1.0f) / 32768;
                for (film.part += film.step; film.part >= 1; film.part -= 1) film.at += film.tracks, ++film.played;
            }
            if (film.at > 32768) film.samples.erase(film.samples.begin(), film.samples.begin() + ptrdiff_t(film.at)), film.at = 0;
        }
        for (auto& v : mixed) v = std::clamp(v, -1.0f, 1.0f);
    }
    void frame() {
        due += double(rate) / 59.8261;
        const auto count = unsigned(due);
        due -= count, play(count);
    }
    const std::vector<float>& sound() const { return mixed; }

private:
    std::vector<float> mixed;
    double due = 0;
};

} // namespace app
