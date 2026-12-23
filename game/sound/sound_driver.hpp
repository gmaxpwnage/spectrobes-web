// The sound driver of the second processor (037FEE78 to 038026D3): sixteen players with up to sixteen tracks each read their notes,
// and sixteen channels play waves, square waves or noise with envelopes, sweeps and vibrato. One tick lasts 2728 / 523656 seconds.
// Its tables come from the cartridge.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "../core/resources.hpp"

namespace spectrobes::sound {

struct Tables {
    std::array<int8_t, 36> sine{};        // 03807AD8: a quarter, 33 of them
    std::array<int16_t, 128> decibels{};  // 03807AFC: tenths of a decibel for the volumes 0 to 127
    std::array<uint8_t, 19> attack{};     // 03807C10
    std::array<uint8_t, 724> volume{};    // for -72.3 to 0 decibels
    std::array<uint16_t, 768> pitch{};    // an octave
    static constexpr uint32_t sineAt = 0x03807AD8, decibelsAt = 0x03807AFC, attackAt = 0x03807C10;
    // The console's own program has these two.
    Tables() {
        for (int i = 0; i < 724; ++i) {
            const int v = i - 723;
            volume[size_t(i)] = uint8_t(127 * std::pow(10.0, v / 200.0) * (v < -240 ? 16 : v < -120 ? 4 : v < -60 ? 2 : 1));
        }
        for (int i = 0; i < 768; ++i) pitch[size_t(i)] = uint16_t(std::lround((std::exp2(i / 768.0) - 1) * 65536));
    }
};

struct Lfo {
    enum Target : uint8_t { pitch, volume, pan };
    uint8_t target = pitch, speed = 16, depth = 0, range = 1;
    uint16_t delay = 0;
};

struct Wave {
    uint8_t format = 0, loops = 0;  // 8 bits, 16 bits or ADPCM
    uint16_t timer = 0, loopStart = 0;
    uint32_t loopLength = 0;  // both in words
    const uint8_t* data = nullptr;
    size_t size = 0;
};

// What a channel of the hardware is told
struct Voice {
    enum Kind : uint8_t { wave, square, noise };
    bool on = false, started = false;  // started: from the beginning, until the hardware has seen it
    uint8_t kind = wave, duty = 0, volume = 0, shift = 0, pan = 0;
    uint16_t timer = 0;
    Wave sound;
};

struct Instrument {
    uint8_t kind = 0;
    uint16_t wave = 0, archive = 0;
    uint8_t root = 0, attack = 0, decay = 0, sustain = 0, release = 0, pan = 0;
};

struct Bank {
    Bytes file;                      // SBNK
    std::array<Bytes, 4> archives{}; // SWAR

    // 03802550
    bool read(int program, int key, Instrument& out) const {
        if (program < 0 || !file.contains(0x38, 4) || uint32_t(program) >= file.word(0x38)) return false;
        const uint32_t entry = file.word(0x3C + 4 * size_t(program)), kind = entry & 255;
        size_t at = entry >> 8;
        const auto fill = [&](unsigned type, size_t p) {
            if (!file.contains(p, 10)) return false;
            out = {uint8_t(type), file.half(p), file.half(p + 2), file.data[p + 4], file.data[p + 5], file.data[p + 6], file.data[p + 7], file.data[p + 8], file.data[p + 9]};
            return true;
        };
        if (kind >= 1 && kind <= 5) return fill(kind, at);
        if (!file.contains(at, 8)) return false;
        if (kind == 16) {
            const int first = file.data[at], last = file.data[at + 1];
            if (key < first || key > last) return false;
            at += 2 + 12 * size_t(key - first);
        } else if (kind == 17) {
            size_t row = 0;
            while (key > file.data[at + row])
                if (++row == 8) return false;
            at += 8 + 12 * row;
        } else return false;
        return file.contains(at, 12) && fill(file.half(at) & 255, at + 2);
    }
    // 038023A0
    bool wave(const Instrument& i, Wave& out) const {
        if (i.archive >= archives.size()) return false;
        const auto& a = archives[i.archive];
        if (!a.data || !a.contains(0x38, 4) || i.wave >= a.word(0x38) || !a.contains(0x3C + 4 * size_t(i.wave), 4)) return false;
        const size_t at = a.word(0x3C + 4 * size_t(i.wave));
        if (!at || !a.contains(at, 12)) return false;
        out = {a.data[at], a.data[at + 1], a.half(at + 4), a.half(at + 6), a.word(at + 8), a.data + at + 12, 0};
        out.size = 4 * (size_t(out.loopStart) + out.loopLength);
        return a.contains(at + 12, out.size);
    }
};

class Driver {
public:
    static constexpr int channelCount = 16, playerCount = 16, trackCount = 32, tracksEach = 16;
    static constexpr double ticksPerSecond = 33513982.0 / 64 / 2728;
    std::array<Voice, channelCount> voices{};  // what the hardware plays
    std::array<int16_t, 16> shared{};          // variables 16 to 31 of all sequences

    explicit Driver(const Tables& t) : tables(t) { shared.fill(-1); }

    // --- What the first processor asks for
    // 03802104: `data` is a whole sequence with its commands from `offset` on.
    void start(int number, Bytes data, uint32_t base, uint32_t offset, const Bank* bank) {
        auto& p = players[size_t(number)];
        if (p.active) stop(p);
        p = Player{};
        p.bank = bank;
        const int first = newTrack();
        if (first < 0) return;
        auto& t = tracks[size_t(first)];
        t.begin(data, base, offset);
        p.tracks[0] = int8_t(first);
        if (t.byte() != 0xFE) --t.at;
        else {
            unsigned more = unsigned(t.byte());
            more |= unsigned(t.byte()) << 8;
            for (unsigned i = 1; more >>= 1; ++i)
                if (more & 1) {
                    const int n = newTrack();
                    if (n < 0) break;
                    tracks[size_t(n)].begin({}, 0, 0), p.tracks[i] = int8_t(n);
                }
        }
        p.active = true;
    }
    void stop(int number) {
        if (players[size_t(number)].active) stop(players[size_t(number)]);
    }
    void pause(int number, bool on) {  // 03802024
        auto& p = players[size_t(number)];
        p.paused = on;
        if (on) eachTrack(p, [&](Track& t) { release(t, p, 127), let(t); });
    }
    bool playing(int number) const { return players[size_t(number)].active; }
    void setFader(int number, int v) { players[size_t(number)].fader = int16_t(v); }  // in tenths of a decibel
    void setVolume(int number, int v) { players[size_t(number)].volume = uint8_t(v); }
    void setPriority(int number, int v) { players[size_t(number)].priority = uint8_t(v); }
    void setTempo(int number, int ratio) { players[size_t(number)].tempoRatio = uint16_t(ratio); }
    void setVariable(int number, int index, int v) { players[size_t(number)].variables[size_t(index)] = int16_t(v); }
    void setChannels(int number, unsigned trackMask, unsigned channels) {  // 03801E44
        auto& p = players[size_t(number)];
        for (int i = 0; i < tracksEach; ++i)
            if (trackMask >> i & 1 && p.tracks[size_t(i)] >= 0) trackOf(p, i)->channels = uint16_t(channels);
    }
    // Channels that other sounds use
    void lock(unsigned channels) {
        for (int i = 0; i < channelCount; ++i)
            if (channels >> i & 1 && !(locked >> i & 1)) drop(channelsOf[size_t(i)], i);
        locked |= channels;
    }
    void unlock(unsigned channels) { locked &= ~channels; }

    // 037FF5EC. `ended(channel)` tells whether the hardware is through with a wave that does not repeat.
    template<class Ended> void tick(Ended&& ended) {
        for (int i = 0; i < channelCount; ++i) update(i);
        for (auto& p : players)
            if (p.active) {
                if (!p.paused) play(p);
                eachTrack(p, [&](Track& t) { apply(t, p, true); });
            }
        for (int i = 0; i < channelCount; ++i) run(i, ended);
        random();
    }

private:
    static constexpr int silence = -723;
    enum Stage : uint8_t { attack, decay, sustain, releasing };
    enum Change : uint8_t { startNow = 1, stopNow = 2, newTimer = 4, newVolume = 8, newPan = 16 };
    struct Track;
    struct Channel {
        uint8_t kind = 0, stage = 0, changes = 0;
        bool active = false, begins = false, slides = false;
        uint8_t panRange = 127, root = 60, key = 60, velocity = 127;
        int16_t level = 0, faded = 0, pitch = 0;  // from the track
        int8_t firstPan = 0, pan = 0;
        int32_t envelope = 0, slid = 0, slideLength = 0;
        uint8_t attack = 0, sustain = 0;
        uint16_t decay = 0, release = 0, volume = 0, timer = 0;
        uint8_t priority = 0, shownPan = 0;
        Lfo lfo;
        uint16_t waited = 0, phase = 0;
        int16_t slide = 0;
        int32_t length = 0;
        Wave wave;
        uint8_t duty = 0;
        Track* owner = nullptr;
    };
    struct Track {
        bool active = false, noteWait = true, muted = false, tied = false, waitsForNote = false, glides = false, answer = true;
        uint8_t panRange = 127, volume = 127, expression = 127, bendRange = 2, priority = 64, lastKey = 60, glideTime = 0;
        uint16_t program = 0, channels = 0xFFFF;
        int8_t bend = 0, pan = 0, addedPan = 0, transpose = 0;
        int16_t fader = 0, addedPitch = 0, slide = 0;
        std::array<uint8_t, 4> envelope{255, 255, 255, 255};
        Lfo lfo;
        int32_t wait = 0;
        Bytes data;
        uint32_t base = 0, at = 0;
        std::array<uint32_t, 3> places{};
        std::array<uint8_t, 3> counts{};
        uint8_t depth = 0;
        std::vector<int> notes;  // its channels, newest first

        void begin(Bytes d, uint32_t from, uint32_t offset) { *this = {}, active = true, data = d, base = from, at = from + offset; }
        int byte() { const auto p = at++; return p < data.size ? data.data[p] : 0xFF; }
        uint32_t offset() { uint32_t v = uint32_t(byte()); v |= uint32_t(byte()) << 8; return v | uint32_t(byte()) << 16; }
        int half() { const int v = byte(); return v | byte() << 8; }
        int number() {
            int v = 0, b;
            do b = byte(), v = int(uint32_t(v) << 7 | uint32_t(b & 127));
            while (b & 128 && at <= data.size);
            return v;
        }
    };
    struct Player {
        bool active = false, paused = false;
        uint8_t priority = 64, volume = 127;
        int16_t fader = 0;
        std::array<int8_t, tracksEach> tracks;
        uint16_t tempo = 120, tempoRatio = 256, counter = 240;
        const Bank* bank = nullptr;
        std::array<int16_t, 16> variables;
        Player() { tracks.fill(-1), variables.fill(-1); }
    };

    Tables tables;
    std::array<Channel, channelCount> channelsOf{};
    std::array<Player, playerCount> players{};
    std::array<Track, trackCount> tracks{};
    unsigned locked = 0;
    uint32_t seed = 0x12345678;

    unsigned random() { return seed = seed * 0x19660D + 0x3C6EF35F, seed >> 16; }
    int newTrack() {
        for (int i = 0; i < trackCount; ++i)
            if (!tracks[size_t(i)].active) return tracks[size_t(i)].active = true, i;
        return -1;
    }
    Track* trackOf(Player& p, int i) { return p.tracks[size_t(i)] < 0 ? nullptr : &tracks[size_t(p.tracks[size_t(i)])]; }
    template<class Use> void eachTrack(Player& p, Use&& use) {
        for (int i = 0; i < tracksEach; ++i)
            if (auto* t = trackOf(p, i)) use(*t);
    }
    void close(Track& t, Player& p) { release(t, p, -1), let(t); }
    void stop(Player& p) {
        for (auto& number : p.tracks)
            if (number >= 0) close(tracks[size_t(number)], p), tracks[size_t(number)].active = false, number = -1;
        p.active = false;
    }

    // --- Channels
    int calmed(int v) const {  // 037FFA90, for decay and release
        return v == 127 ? 0xFFFF : v == 126 ? 0x3C00 : v < 50 ? v * 2 + 1 : 0x1E00 / (126 - v);
    }
    int climbing(int v) const { return v < 109 ? 255 - v : tables.attack[size_t(127 - v)]; }
    void let(Track& t) {  // 038017B0
        for (int c : t.notes) channelsOf[size_t(c)].owner = nullptr;
        t.notes.clear();
    }
    void release(Track& t, Player& p, int speed) {  // 038017EC
        apply(t, p, false);
        for (int n : t.notes) {
            auto& c = channelsOf[size_t(n)];
            if (!c.active) continue;
            if (speed >= 0) c.release = uint16_t(calmed(speed));
            c.priority = 1, c.stage = releasing;
        }
    }
    static void forget(Channel& c, int number) {
        auto& notes = c.owner->notes;
        notes.erase(std::remove(notes.begin(), notes.end(), number), notes.end()), c.owner = nullptr;
    }
    void drop(Channel& c, int number) {
        if (c.owner) forget(c, number);
        voices[size_t(number)].on = false;
        c.priority = 0, c.changes = 0, c.active = false;
    }
    static int loudness(const Channel& c) {
        static constexpr int shifts[] = {0, 1, 2, 4};
        return (c.volume & 255) << 4 >> shifts[c.volume >> 8 & 3];
    }
    int allocate(unsigned mask, int priority) {  // 037FFE90
        static constexpr uint8_t order[] = {4, 5, 6, 7, 2, 0, 3, 1, 8, 9, 10, 11, 14, 12, 15, 13};
        mask &= ~locked;
        int best = -1;
        for (int i : order) {
            if (!(mask >> i & 1)) continue;
            const auto& c = channelsOf[size_t(i)];
            if (best >= 0) {
                const auto& b = channelsOf[size_t(best)];
                if (c.priority > b.priority || (c.priority == b.priority && loudness(b) <= loudness(c))) continue;
            }
            best = i;
        }
        if (best < 0 || priority < channelsOf[size_t(best)].priority) return -1;
        auto& c = channelsOf[size_t(best)];
        if (c.owner) forget(c, best);
        const auto kept = c;
        c = {};
        c.changes = stopNow, c.priority = uint8_t(priority), c.volume = 127, c.slides = true;
        c.attack = uint8_t(climbing(127)), c.sustain = 127, c.decay = c.release = 0xFFFF;
        c.kind = kept.kind, c.stage = kept.stage, c.envelope = kept.envelope, c.timer = kept.timer, c.shownPan = kept.shownPan;
        c.phase = kept.phase, c.waited = kept.waited, c.wave = kept.wave, c.duty = kept.duty;
        return best;
    }
    // 038023E0
    bool sound(int number, int key, int velocity, int length, const Bank& bank, const Instrument& i) {
        auto& c = channelsOf[size_t(number)];
        int ending = i.release;
        if (ending == 255) length = -1, ending = 0;
        switch (i.kind) {
        case 1: case 4: {
            Wave w;
            if (!bank.wave(i, w)) return false;
            c.kind = Voice::wave, c.wave = w, c.wave.timer = w.timer;
            break;
        }
        case 2:
            if (number < 8 || number > 13) return false;
            c.kind = Voice::square, c.duty = uint8_t(i.wave), c.wave.timer = 0x1F46;
            break;
        case 3:
            if (number < 14) return false;
            c.kind = Voice::noise, c.wave.timer = 0x1F46;
            break;
        default: return false;
        }
        c.envelope = -92544, c.stage = attack, c.length = length, c.phase = c.waited = 0, c.begins = c.active = true;
        c.key = uint8_t(key), c.root = i.root, c.velocity = uint8_t(velocity);
        c.attack = uint8_t(climbing(i.attack)), c.decay = uint16_t(calmed(i.decay)), c.sustain = i.sustain, c.release = uint16_t(calmed(ending));
        c.firstPan = int8_t(i.pan - 64);
        return true;
    }
    int fade(Channel& c) const {  // 03800048
        switch (c.stage) {
        case attack:
            c.envelope = -(-c.envelope * c.attack >> 8);
            if (!c.envelope) c.stage = decay;
            break;
        case decay: {
            const int level = tables.decibels[c.sustain & 127] * 128;
            c.envelope -= c.decay;
            if (c.envelope <= level) c.envelope = level, c.stage = sustain;
            break;
        }
        case releasing: c.envelope -= c.release; break;
        default: break;
        }
        return c.envelope >> 7;
    }
    static int slideOf(Channel& c) {  // 037FF8C8
        if (!c.slide || c.slid >= c.slideLength) return 0;
        const int v = int(int64_t(c.slide) * (c.slideLength - c.slid) / c.slideLength);
        if (c.slides) ++c.slid;
        return v;
    }
    int sineOf(unsigned i) const {
        return i < 32 ? tables.sine[i] : i < 64 ? tables.sine[64 - i] : i < 96 ? int8_t(-tables.sine[i - 64]) : int8_t(-tables.sine[128 - i]);
    }
    int shake(Channel& c) const {  // 037FF82C
        const auto& l = c.lfo;
        int64_t v = l.depth && c.waited >= l.delay ? sineOf(c.phase >> 8 & 127) * l.depth * l.range : 0;
        if (v) v = (l.target == Lfo::volume ? v * 60 : l.target <= Lfo::pan ? v * 64 : v) >> 14;
        if (c.waited < l.delay) ++c.waited;
        else c.phase = uint16_t((c.phase + (l.speed << 6)) & 0x7FFF);
        return int(v);
    }
    int volumeOf(int v) const {  // 037FF3F4
        v = std::clamp(v, silence, 0);
        return tables.volume[size_t(v - silence)] | (v < -240 ? 3 : v < -120 ? 2 : v < -60 ? 1 : 0) << 8;
    }
    int timerOf(int timer, int pitch) const {  // 037FF478
        int octave = 0, v = -pitch;
        while (v < 0) --octave, v += 768;
        while (v >= 768) ++octave, v -= 768;
        const uint64_t t = uint64_t(tables.pitch[size_t(v)] + 0x10000) * uint32_t(timer);
        const int shift = octave - 16;
        if (shift > 0) return shift < 31 ? int(std::clamp<uint64_t>(t << shift, 16, 0xFFFF)) : 0xFFFF;
        return int(std::clamp<uint64_t>(-shift < 64 ? t >> -shift : 0, 16, 0xFFFF));
    }
    template<class Ended> void run(int number, Ended&& ended) {  // 038001D8
        auto& c = channelsOf[size_t(number)];
        if (!c.active) return;
        const auto finish = [&] {
            if (c.owner) forget(c, number);
            c.priority = 0, c.volume = 0, c.active = false;
        };
        if (c.begins) c.changes |= startNow, c.begins = false;
        else if (!voices[size_t(number)].started && ended(number)) return finish();
        int level = tables.decibels[c.velocity & 127], pitch = (c.key - c.root) * 64, pan = 0;
        level += fade(c), pitch += slideOf(c);
        level += c.level, level += c.faded, pitch += c.pitch;
        const int v = shake(c);
        if (c.lfo.target == Lfo::pitch) pitch += v;
        else if (c.lfo.target == Lfo::volume) level += level > -32768 ? v : 0;
        else if (c.lfo.target == Lfo::pan) pan += v;
        pan += c.firstPan;
        if (c.panRange != 127) pan = (pan * c.panRange + 64) >> 7;
        pan += c.pan;
        if (c.stage == releasing && level <= silence) return c.changes = stopNow, finish();
        const int volume = volumeOf(level);
        int timer = timerOf(c.wave.timer, pitch);
        if (c.kind == Voice::square) timer &= 0xFFFC;
        pan = std::clamp(pan + 64, 0, 127);
        if (volume != c.volume) c.volume = uint16_t(volume), c.changes |= newVolume;
        if (timer != c.timer) c.timer = uint16_t(timer), c.changes |= newTimer;
        if (pan != c.shownPan) c.shownPan = uint8_t(pan), c.changes |= newPan;
    }
    void update(int number) {  // 038004F0
        auto& c = channelsOf[size_t(number)];
        auto& v = voices[size_t(number)];
        if (!c.changes) return;
        if (c.changes & stopNow) v.on = false;
        const auto level = [&] { v.volume = uint8_t(c.volume), v.shift = uint8_t(c.volume >> 8); };
        if (c.changes & startNow) v = {true, true, c.kind, c.duty, 0, 0, c.shownPan, c.timer, c.wave}, level();
        else {
            if (c.changes & newTimer) v.timer = c.timer;
            if (c.changes & newVolume) level();
            if (c.changes & newPan) v.pan = c.shownPan;
        }
        c.changes = 0;
    }

    // --- Sequences
    void play(Player& p) {  // 038016F0
        int beats = 0;
        for (; p.counter >= 240; ++beats) p.counter = uint16_t(p.counter - 240);
        for (; beats; --beats)
            if (!step(p, true)) return stop(p);
        p.counter = uint16_t(p.counter + (p.tempo * p.tempoRatio >> 8));
    }
    bool step(Player& p, bool audible) {  // 038007C4
        bool any = false;
        for (int i = 0; i < tracksEach; ++i) {
            auto* t = trackOf(p, i);
            if (!t || !t->data.data) continue;
            if (read(*t, p, audible)) any = true;
            else close(*t, p), t->active = false, p.tracks[size_t(i)] = -1;
        }
        return any;
    }
    int16_t* variable(Player& p, int i) { return i >= 32 ? nullptr : i >= 16 ? &shared[size_t(i - 16)] : &p.variables[size_t(i)]; }
    enum Kind { byteKind, halfKind, numberKind, randomKind, variableKind };
    int argument(Track& t, Player& p, Kind kind) {  // 03801A14
        switch (kind) {
        case byteKind: return t.byte();
        case halfKind: return t.half();
        case numberKind: return t.number();
        case variableKind: {
            const auto* v = variable(p, t.byte());
            return v ? *v : 0;
        }
        default: {
            const int low = int16_t(t.half()), high = int16_t(t.half());
            return low + (int(random() * unsigned(high - low + 1)) >> 16);
        }
        }
    }
    bool read(Track& t, Player& p, bool audible) {  // 03800844
        for (int n : t.notes) {
            auto& c = channelsOf[size_t(n)];
            if (c.length > 0) --c.length;
            if (!c.slides && c.slid < c.slideLength) ++c.slid;
        }
        if (t.waitsForNote) {
            if (!t.notes.empty()) return true;
            t.waitsForNote = false;
        }
        if (t.wait > 0 && --t.wait > 0) return true;
        while (!t.wait && !t.waitsForNote) {
            if (t.at >= t.data.size) return false;
            bool doIt = true, other = false;
            Kind kind = byteKind;
            int command = t.byte();
            if (command == 0xA2) command = t.byte(), doIt = t.answer;
            if (command == 0xA0) command = t.byte(), kind = randomKind, other = true;
            if (command == 0xA1) command = t.byte(), kind = variableKind, other = true;
            const auto value = [&](Kind usual) { return argument(t, p, other ? kind : usual); };
            if (!(command & 128)) {
                const int velocity = t.byte(), length = value(numberKind);
                if (!doIt) continue;
                const int key = std::clamp(command + t.transpose, 0, 127);
                if (!t.muted && audible) note(t, p, key, velocity, length > 0 ? length : -1);
                t.lastKey = uint8_t(key);
                if (t.noteWait) t.wait = length, t.waitsForNote = !length;
                continue;
            }
            switch (command >> 4) {
            case 8: {
                const int v = value(numberKind);
                if (doIt && command == 0x80) t.wait = v;
                if (doIt && command == 0x81 && v < 0x10000) t.program = uint16_t(v);
                break;
            }
            case 9:
                if (command == 0x93) {
                    const int i = t.byte();
                    const auto to = t.offset();
                    if (!doIt || i >= tracksEach) break;
                    auto* opened = trackOf(p, i);
                    if (opened && opened != &t) close(*opened, p), restart(*opened, t.data, t.base, to);
                } else if (command == 0x94 || command == 0x95) {
                    const auto to = t.offset();
                    if (!doIt || (command == 0x95 && t.depth >= 3)) break;
                    if (command == 0x95) t.places[t.depth++] = t.at;
                    t.at = t.base + to;
                }
                break;
            case 11: {
                const int i = t.byte(), v = int16_t(value(halfKind));
                if (auto* to = variable(p, i); to && doIt) calculate(t, command, *to, v);
                break;
            }
            case 12: case 13: {
                const int v = value(byteKind);
                if (doIt) set(t, p, command, uint8_t(v));
                break;
            }
            case 14: {
                const int v = int16_t(value(halfKind));
                if (!doIt) break;
                if (command == 0xE0) t.lfo.delay = uint16_t(v);
                if (command == 0xE1) p.tempo = uint16_t(v);
                if (command == 0xE3) t.slide = int16_t(v);
                break;
            }
            case 15:
                if (!doIt) break;
                if (command == 0xFF) return false;
                if (command == 0xFD && t.depth) t.at = t.places[--t.depth];
                if (command == 0xFC && t.depth) {
                    auto& left = t.counts[size_t(t.depth - 1)];
                    if (left && !--left) { --t.depth; break; }
                    t.at = t.places[size_t(t.depth - 1)];
                }
                break;
            default: break;
            }
        }
        return true;
    }
    // 0380190C only sets the place: a track keeps what it had.
    static void restart(Track& t, Bytes data, uint32_t base, uint32_t offset) { t.data = data, t.base = base, t.at = base + offset; }
    void calculate(Track& t, int command, int16_t& to, int v) {
        switch (command) {
        case 0xB0: to = int16_t(v); break;
        case 0xB1: to = int16_t(to + v); break;
        case 0xB2: to = int16_t(to - v); break;
        case 0xB3: to = int16_t(to * v); break;
        case 0xB4: if (v) to = int16_t(to / v); break;
        case 0xB5: to = int16_t(v >= 0 ? (v < 32 ? int(uint32_t(int32_t(to)) << v) : 0) : to >> std::min(-v, 31)); break;
        case 0xB6: {
            const bool below = v < 0;
            const int r = int(random() * unsigned(int16_t(std::abs(v)) + 1)) >> 16;
            to = int16_t(below ? -r : r);
            break;
        }
        case 0xB8: t.answer = to == v; break;
        case 0xB9: t.answer = to >= v; break;
        case 0xBA: t.answer = to > v; break;
        case 0xBB: t.answer = to <= v; break;
        case 0xBC: t.answer = to < v; break;
        case 0xBD: t.answer = to != v; break;
        default: break;
        }
    }
    void set(Track& t, Player& p, int command, uint8_t v) {
        switch (command) {
        case 0xC0: t.pan = int8_t(v - 64); break;
        case 0xC1: t.volume = v; break;
        case 0xC2: p.volume = v; break;
        case 0xC3: t.transpose = int8_t(v); break;
        case 0xC4: t.bend = int8_t(v); break;
        case 0xC5: t.bendRange = v; break;
        case 0xC6: t.priority = v; break;
        case 0xC7: t.noteWait = v & 1; break;
        case 0xC8: t.tied = v & 1, close(t, p); break;
        case 0xC9: t.lastKey = uint8_t(v + t.transpose), t.glides = true; break;
        case 0xCA: t.lfo.depth = v; break;
        case 0xCB: t.lfo.speed = v; break;
        case 0xCC: t.lfo.target = v; break;
        case 0xCD: t.lfo.range = v; break;
        case 0xCE: t.glides = v & 1; break;
        case 0xCF: t.glideTime = v; break;
        case 0xD0: case 0xD1: case 0xD2: case 0xD3: t.envelope[size_t(command - 0xD0)] = v; break;
        case 0xD4: if (t.depth < 3) t.places[t.depth] = t.at, t.counts[t.depth++] = v; break;
        case 0xD5: t.expression = v; break;
        default: break;
        }
    }
    void note(Track& t, Player& p, int key, int velocity, int length) {  // 038011F8
        int number = -1;
        if (t.tied && !t.notes.empty()) number = t.notes.front(), channelsOf[size_t(number)].key = uint8_t(key), channelsOf[size_t(number)].velocity = uint8_t(velocity);
        if (number < 0) {
            Instrument i;
            if (!p.bank || !p.bank->read(t.program, key, i)) return;
            const unsigned fits = i.kind == 1 || i.kind == 4 ? 0xFFFF : i.kind == 2 ? 0x3F00 : i.kind == 3 ? 0xC000 : 0;
            if (!fits) return;
            number = allocate(fits & t.channels, p.priority + t.priority);
            if (number < 0) return;
            auto& c = channelsOf[size_t(number)];
            c.owner = &t;
            if (!sound(number, key, velocity, t.tied ? -1 : length, *p.bank, i)) return void((c.priority = 0, c.owner = nullptr));
            t.notes.insert(t.notes.begin(), number);
        }
        auto& c = channelsOf[size_t(number)];
        if (t.envelope[0] != 255) c.attack = uint8_t(climbing(t.envelope[0]));
        if (t.envelope[1] != 255) c.decay = uint16_t(calmed(t.envelope[1]));
        if (t.envelope[2] != 255) c.sustain = t.envelope[2];
        if (t.envelope[3] != 255) c.release = uint16_t(calmed(t.envelope[3]));
        c.slide = t.slide;
        if (t.glides) c.slide = int16_t(c.slide + int16_t((t.lastKey - key) * 64));
        if (!t.glideTime) c.slideLength = length, c.slides = false;
        else c.slideLength = t.glideTime * t.glideTime * std::abs(int(c.slide)) >> 11;
        c.slid = 0;
    }
    void apply(Track& t, Player& p, bool ending) {  // 03801448
        const auto db = [&](uint8_t v) { return int(tables.decibels[v & 127]); };
        const auto level = int16_t(std::max(db(p.volume) + db(t.volume) + db(t.expression), -32768));
        const auto faded = int16_t(std::max(t.fader + p.fader, -32768));
        const auto pitch = int16_t(t.addedPitch + (t.bend * (t.bendRange << 6) >> 7));
        int pan = t.pan;
        if (t.panRange != 127) pan = (pan * t.panRange + 64) >> 7;
        pan = std::clamp(pan + t.addedPan, -128, 127);
        for (int n : t.notes) {
            auto& c = channelsOf[size_t(n)];
            c.faded = faded;
            if (c.stage == releasing) continue;
            c.level = level, c.pitch = pitch, c.pan = int8_t(pan), c.panRange = t.panRange, c.lfo = t.lfo;
            if (!c.length && ending) c.priority = 1, c.stage = releasing;
        }
    }
};

} // namespace spectrobes::sound
