// How the game asks for sounds (the library at 02033740 to 0203816F and the game's own 0202724C to 0202764B): nine handles, a player
// for each kind of sound, banks that come and go with the scenes, fading, and one stream for the battles.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

#include "sound_archive.hpp"
#include "sound_mixer.hpp"

namespace spectrobes::sound {

// 0203816C to 0203815F: a line from one value to another
struct Fader {
    int32_t from = 0, to = 0, at = 0, length = 0;
    int value() const { return at >= length ? to : from + (to - from) * at / length; }
    void set(int target, int frames) { from = value(), to = target, at = 0, length = frames; }
    void step() { if (at < length) ++at; }
    bool done() const { return at >= length; }
};

class Library {
public:
    static constexpr int handles = 9, players = 16, nothing = -1;
    using Groups = std::array<int16_t, 3>;  // of a scene, at +0x14 of its row

    Library(Bytes archive, const Tables& t) : sounds(archive), tables(t), driver(t) { songs.fill(nothing), owned.fill(nothing); }

    // 020273C8 and 0202724C: a scene with other banks stops all handles and gives up the memory of all sounds. That also ends
    // those whose handle went on to another sound (02034220), such as an endless hum.
    void load(const Groups& wanted) {
        if (wanted == groups || wanted == Groups{-1, -1, -1}) return;
        for (int i = 0; i < handles; ++i) drop(i, 1);
        for (int p = 0; p < players; ++p) end(p, 1);
        groups = wanted;
    }
    bool effect(int handle, int set, int number) {  // 0202752C
        asked.insert(asked.end(), {1, handle, set, number});
        const auto s = sounds.effect(unsigned(set), unsigned(number));
        return s && start(handle, s, true, set, number);
    }
    void music(int handle, int song) {  // 020275C8
        asked.insert(asked.end(), {2, handle, song, 0});
        auto& now = songs[size_t(handle)];
        if (song < 0) return void(drop(handle, 1));
        if (song == now) return;
        if (const auto s = sounds.song(unsigned(song))) start(handle, s, false, song, 0);
        now = song;
    }
    int stop(int handle, int frames = 1) {  // 02027544 and 02027584
        asked.insert(asked.end(), {3, handle, frames, 0});
        return drop(handle, frames);
    }
    void stopEffect(int set, int number, int frames = 0) {  // 0202751C and 02027510
        asked.insert(asked.end(), {4, set, number, frames});
        for (int p = 0; p < players; ++p) {
            const auto& s = playing[size_t(p)];
            if (s.on && s.effect && s.set == set && s.number == number) end(p, frames);
        }
    }
    // Not in the original: a place that was left takes its endless sound along, whoever has the handle now.
    void leaveBehind(int number, int frames) {
        for (int p = 0; p < players; ++p) {
            const auto& s = playing[size_t(p)];
            if (s.on && s.effect && !s.ends && s.set == 0 && s.number == number) end(p, frames);
        }
    }
    void stopAll(int frames) {  // 02034244
        asked.insert(asked.end(), {9, frames, 0, 0});
        for (int p = 0; p < players; ++p) end(p, frames);
    }
    int songOf(int handle) const {  // 020274F8
        const int p = owned[size_t(handle)];
        return p < 0 || playing[size_t(p)].effect ? nothing : playing[size_t(p)].set;
    }
    int effectOf(int handle) const {  // 020274E0
        const int p = owned[size_t(handle)];
        return p < 0 || !playing[size_t(p)].effect ? nothing : playing[size_t(p)].number;
    }
    int playingSongs(int song) const {  // 020341C4
        return int(std::count_if(playing.begin(), playing.end(), [&](const Sound& s) { return s.on && !s.effect && s.set == song; }));
    }
    int playingEffects(int number) const {  // of the first set, for tests
        return int(std::count_if(playing.begin(), playing.end(), [&](const Sound& s) { return s.on && s.effect && s.set == 0 && s.number == number; }));
    }
    void volume(int handle, int v) {  // 02027630
        asked.insert(asked.end(), {7, handle, v, 0});
        if (const int p = owned[size_t(handle)]; p >= 0) playing[size_t(p)].volume = uint8_t(v);
    }
    void moveVolume(int handle, int v, int frames) {  // 0203415C
        asked.insert(asked.end(), {8, handle, v, frames});
        if (const int p = owned[size_t(handle)]; p >= 0 && !playing[size_t(p)].ends) playing[size_t(p)].fader.set(v << 8, frames);
    }

    // 02037E00: a stream needs no bank. The first of its channels is 7.
    void stream(int number) {
        asked.insert(asked.end(), {5, number, 0, 0});
        const auto info = sounds.stream(unsigned(number));
        if (!info.file.data) return;
        flow = {}, flow.samples = unpackStream(info.file, flow.loops, flow.loopStart, flow.rate);
        flow.on = !flow.samples.empty(), flow.volume = uint8_t(info.volume), flow.fader.set(127 << 8, 1);
        if (flow.on) driver.lock(streamChannels);
    }
    void stopStream(int frames = 0) {  // 02037DD4
        asked.insert(asked.end(), {6, frames, 0, 0});
        if (!flow.on) return;
        if (frames) flow.fader.set(0, frames), flow.ends = true;
        else endStream();
    }
    std::vector<int32_t> asked;  // what the scenes asked for since the last frame, four words each: for tests

    // The library's work for one frame (02033E44 and 02037C50)
    void frame() {
        if (asked.size() > 0x10000) asked.clear();
        for (int p = 0; p < players; ++p) {
            auto& s = playing[size_t(p)];
            if (!s.on) continue;
            if (!driver.playing(p)) { free(p); continue; }
            s.fader.step();
            const int level = std::clamp(db(s.first) + db(s.volume) + db(127) + db(s.fader.value() >> 8), -723, 0);
            if (level != s.level) driver.setFader(p, s.level = level);
            if (s.ends && s.fader.done()) kill(p);
        }
        if (!flow.on) return;
        flow.fader.step();
        if (flow.ends && flow.fader.done()) endStream();
    }
    // Adds the sound of a time to `out`: pairs of samples, `rate` for a second. The driver ticks in between.
    void play(float* out, unsigned count, double rate) {
        while (count) {
            if (untilTick <= 0) driver.tick([&](int i) { return mixer.ended(i); }), untilTick += rate / Driver::ticksPerSecond;
            const auto now = std::min(count, unsigned(std::max(1.0, std::ceil(untilTick))));
            mixer.play(driver.voices, out, now, rate), flows(out, now, rate);
            out += 2 * now, count -= now, untilTick -= now;
        }
    }

private:
    struct Sound {
        bool on = false, effect = false, ends = false;
        int set = 0, number = 0, handle = nothing, level = 0;
        uint8_t first = 127, volume = 127;
        Fader fader;
    };
    struct Stream {
        bool on = false, loops = false, ends = false;
        Samples samples;
        size_t loopStart = 0;
        double at = 0, rate = 32728;
        uint8_t volume = 127;
        Fader fader;
    };
    static constexpr unsigned streamChannels = 1 << 7;
    Archive sounds;
    Tables tables;
    Driver driver;
    Mixer mixer;
    Groups groups{nothing, nothing, nothing};
    std::array<int, handles> songs, owned;  // the last song and the player of each handle
    std::array<Sound, players> playing{};
    Stream flow;
    double untilTick = 0;

    void endStream() { flow = {}, driver.unlock(streamChannels); }
    int drop(int handle, int frames) {
        if (const int p = owned[size_t(handle)]; p >= 0) end(p, frames);
        const int was = songs[size_t(handle)];
        return songs[size_t(handle)] = nothing, was;
    }
    int db(int v) const { return tables.decibels[size_t(v & 127)]; }
    bool has(unsigned bank) const {  // which banks are there, from the archive's own groups
        static constexpr int group[] = {1, 2, 3, 4, nothing, 5, 0};
        return bank < 7 && std::find(groups.begin(), groups.end(), group[bank]) != groups.end();
    }
    void free(int p) {
        if (auto& s = playing[size_t(p)]; s.handle >= 0) owned[size_t(s.handle)] = nothing;
        playing[size_t(p)] = {};
    }
    void kill(int p) {
        if (!playing[size_t(p)].on) return;
        driver.stop(p), free(p);
    }
    void end(int p, int frames) {  // 02033CC0
        auto& s = playing[size_t(p)];
        if (!s.on) return;
        if (!frames) return kill(p);
        s.fader.set(0, frames), s.ends = true;
    }
    bool start(int handle, const Song& song, bool effect, int set, int number) {
        if (!has(song.bank)) return false;
        auto& own = owned[size_t(handle)];
        if (own >= 0) playing[size_t(own)].handle = nothing, own = nothing;
        const int p = int(song.player);
        kill(p);
        driver.start(p, song.data, song.base, song.offset, sounds.bank(song.bank));
        driver.setPriority(p, int(song.channelPriority));
        auto& s = playing[size_t(p)];
        s = {}, s.on = true, s.effect = effect, s.set = set, s.number = number, s.handle = handle, s.first = uint8_t(song.volume);
        s.fader.set(127 << 8, 1), own = p;
        return true;
    }

    // STRM: blocks of ADPCM, each with a first value of its own
    static Samples unpackStream(Bytes file, bool& loops, size_t& loopStart, double& rate) {
        Samples out;
        if (!file.contains(0, 0x68)) return out;
        const unsigned format = file.data[0x18], tracks = file.data[0x1A];
        loops = file.data[0x19], rate = file.half(0x1C), loopStart = file.word(0x20);
        const uint32_t blocks = file.word(0x2C), size = file.word(0x30), last = file.word(0x38);
        size_t at = file.word(0x28);
        if (tracks != 1 || !rate) return out;  // All streams of the game are mono.
        out.reserve(file.word(0x24));
        for (uint32_t i = 0; i < blocks; ++i) {
            const auto part = file.slice(at, i + 1 < blocks ? size : last);
            if (!part.data) break;
            const auto more = unpackWave(format, part.data, part.size);
            out.insert(out.end(), more.begin(), more.end()), at += part.size;
        }
        out.resize(std::min<size_t>(out.size(), file.word(0x24)));
        if (loopStart >= out.size()) loops = false;
        return out;
    }
    void flows(float* out, unsigned count, double rate) {
        if (!flow.on) return;
        const int level = db(flow.volume) + db(flow.fader.value() >> 8);
        const float gain = 0.5f * float(level <= -723 ? 0 : std::pow(10.0, level / 200.0));
        const double step = flow.rate / rate;
        for (unsigned i = 0; i < count; ++i) {
            const auto n = size_t(flow.at);
            const float part = float(flow.at - double(n)), a = flow.samples[n], b = flow.samples[n + 1 < flow.samples.size() ? n + 1 : flow.loops ? flow.loopStart : n];
            const float v = (a + (b - a) * part) * gain;
            out[2 * i] += v, out[2 * i + 1] += v;
            if ((flow.at += step) < double(flow.samples.size())) continue;
            if (!flow.loops) return endStream();
            flow.at -= double(flow.samples.size() - flow.loopStart);
        }
    }
};

} // namespace spectrobes::sound
