#pragma once

#include "../core/resources.hpp"
#include "../core/scene_manager.hpp"
#include <algorithm>
#include <array>
#include <functional>

namespace spectrobes::ultimate {

constexpr uint32_t base = 0x020957E0;
constexpr unsigned sequences = 18;

enum class Handler { idle, begin, frame, close };

// 02095804. Preview parameters occupy the high bytes of the step.
constexpr Handler route(uint32_t step) {
    if (step == shutdownStep) return Handler::close;
    switch (step & 255) {
        case 0: return Handler::begin;
        case 1: return Handler::frame;
        case 2: return Handler::close;
        default: return Handler::idle;
    }
}

struct Selection {
    unsigned sequence = 0, stage = 0;
    bool preview = false;

    // 02095934. The first seven sequences use equipment. Eleven more
    // use a pair of Spectrobes. A nonzero argument selects a preview.
    static std::optional<Selection> decode(uint32_t step, uint16_t combo) {
        Selection s;
        if (step) {
            s.preview = true;
            s.sequence = step >> 8 & 255;
            s.stage = step >> 16 & 255;
        } else if ((combo >> 8) == 1) s.sequence = combo & 255;
        else if ((combo >> 8) == 2) s.sequence = 7 + (combo & 255);
        if (s.sequence >= sequences || s.stage >= 25) return {};
        return s;
    }
};

struct Transition {
    enum class Action { stay, replace, resume };
    Action action = Action::stay;
    uint32_t descriptor = 0, argument = 0;
};

struct Scene {
    Selection current, next;
    bool finished = false, interrupted = false;
    uint16_t held = 0, pressed = 0, released = 0, repeated = 0;
    uint16_t previous = 0, lifted = 0;

    // 02095F04 keeps its own release mask across scene updates.
    void sample(uint16_t down, uint16_t press, uint16_t release, uint16_t repeat) {
        previous = held;
        held = down;
        pressed = press;
        released = release;
        repeated = repeat;
        lifted = previous & ~held;
    }

    // 0209631C. Preview navigation modifies the next scene argument.
    // Each input is relative to the current sequence and stage, even
    // when the user presses multiple buttons during the same tick.
    template<class Host>
    void previewControls(uint32_t& first, uint32_t& second, Host& host) {
        if (!current.preview || (held & 2)) return;
        auto select = [&](unsigned sequence, unsigned stage) {
            next = {sequence % sequences, stage % 25, true};
            host.finishTask();
        };
        if (pressed & 512) select(current.sequence + sequences-1, current.stage);
        if (pressed & 256) select(current.sequence + 1, current.stage);
        if (pressed & 8) select(7, next.stage);
        if (pressed & 32) select(current.sequence, current.stage + 24);
        if (pressed & 16) select(current.sequence, current.stage + 1);
        if (pressed & 4) host.change(0x02074740);
        if (!(held & 0xC00)) return;
        auto& level = (held & 0x800) ? first : second;
        if (pressed & 64) {
            if (level < 16) ++level;
        } else if ((pressed & 128) && level) --level;
    }

    Transition leave(uint32_t battleDescriptor) const {
        using Action = Transition::Action;
        if (!finished) return {};
        if (current.preview)
            return {Action::replace, 0x0207468C, 0xFF000000 | next.sequence << 8 | next.stage << 16};
        if (interrupted) return {Action::replace, 0x02074614, 0};
        return {Action::resume, battleDescriptor, 2};
    }

    // 0209694C and 02096894 preserve every bit above the five-bit
    // brightness level. Both screens must have arrived before the tick.
    static bool fade(uint16_t& top, uint16_t& bottom, bool out) {
        const int target = out ? 31 : 0;
        const bool done = (top & 31) == target && (bottom & 31) == target;
        if ((top & 31) != target) top += out ? 1 : -1;
        if ((bottom & 31) != target) bottom += out ? 1 : -1;
        return done;
    }
};

// 02096028. Draw the first two objects before the camera change. The
// remaining objects use the active flags in the sorted display list.
struct FrameScheduler {
    uint32_t frame = 0, progress = 0, status = 0;

    template<class Host>
    void tick(Scene& scene, Host& host) {
        const uint32_t before = host.vblanks();
        if (!scene.current.preview || !(scene.held & 2)) host.controls();
        // 02096A38 copies 276-byte records in stable, unsigned key order.
        // Keep indices so the renderer can resolve the original resources.
        std::array<unsigned, 24> order{};
        for (unsigned i = 0; i < order.size(); ++i) {
            unsigned j = i;
            while (j && host.priority(order[j-1]) > host.priority(i)) {
                order[j] = order[j-1];
                --j;
            }
            order[j] = i;
        }
        host.draw(order[0]);
        host.draw(order[1]);
        host.flush();
        host.applyLights();
        host.applyCamera();
        for (unsigned i = 2; i < 24; ++i)
            if (host.active(order[i])) host.draw(order[i]);
        host.flush();

        // VCOUNT wraps at 263. Convert to a fraction of the 192 visible
        // lines starting at VBlank, then account for whole frames spent.
        const unsigned lines = ((host.scanline() + 71u) % 263) * 192 / 263;
        const unsigned period = scene.current.sequence < 7 ? 3 : 2;
        const unsigned elapsed = std::min<uint32_t>(host.vblanks() - before, period-1);
        progress = (lines + elapsed*192) / period;
        for (unsigned i = elapsed+1; i < period; ++i) {
            host.waitVBlank();
            host.delay(10);
        }
        if (scene.current.preview && (scene.held & 1))
            for (unsigned i = 0; i < 9; ++i) host.waitVBlank();
        ++frame;
        host.swapBuffers(3);
        status = host.poll();
        scene.interrupted = status != 0;
        if (status == 1) scene.finished = true;
    }
};

// 020971D0, 02097230 and 020972CC. Each channel gets a packed word
// containing a mode, hold duration, final value and initial value.
struct Channel {
    uint32_t command = 0, remaining = 0, value = 0;

    template<class Host>
    bool tick(Host& host) {
        const unsigned mode = command >> 24;
        if (mode > 2) return false;
        if (remaining) {
            if (mode) --remaining;
            return true;
        }
        const unsigned start = command & 255;
        const unsigned end = command >> 8 & 255;
        if (mode == 0) {
            value = start;
            remaining = 0xFFFFFFFF;
            return true;
        }
        if (mode == 2) {
            if (end < start) return false;
            value = start + host.random(end-start+1);
        } else if (value < std::min(start, end) || value > std::max(start, end)) {
            value = start;
        } else if (value < end) ++value;
        else if (value > end) --value;
        remaining = ((command >> 16) & 255) - 1;
        return true;
    }
};

// Each table contains absolute pointers into overlay 9. The cursors
// below are offsets in the borrowed image and never function pointers.
struct Timeline {
    Bytes image;
    uint32_t visualStart = 0, audioStart = 0, visual = 0, audio = 0;
    Channel first, second;

    static std::optional<Timeline> open(Bytes overlay, unsigned sequence) {
        if (sequence >= sequences) return {};
        Timeline t;
        t.image = overlay;
        t.visualStart = t.visual = overlay.word(0x99CC8-0x957E0 + 4*sequence) - base;
        t.audioStart = t.audio = overlay.word(0x99BF0-0x957E0 + 4*sequence) - base;
        if (!overlay.contains(t.visual, 4) || !overlay.contains(t.audio, 4)) return {};
        return t;
    }

    // 020970D8. Rewinding the stream leaves the current pair active.
    // The frame counter is maintained by the scene, so a repeated
    // timestamp can advance a channel without consuming another row.
    template<class Host>
    bool visuals(uint32_t frame, Host& host) {
        if (!image.contains(visual, 4)) return false;
        const auto time = image.word(visual);
        if (time == 0xFFFFFFFE) return true;
        if (time == frame) {
            if (!image.contains(visual, 16)) return false;
            first.command = image.word(visual+4);
            second.command = image.word(visual+8);
            first.remaining = second.remaining = 0;
            visual += 12;
        }
        if (image.word(visual) == 0xFFFFFFFF) visual = visualStart;
        return first.tick(host) && second.tick(host);
    }

    // 02096F0C. Several cues may share a frame. The audio stream uses
    // the opposite end markers from the two visual channels.
    template<class Host>
    bool sounds(uint32_t frame, Host& host) {
        while (image.contains(audio, 4)) {
            const auto time = image.word(audio);
            if (time == 0xFFFFFFFF || time != frame) return true;
            if (!image.contains(audio, 16)) return false;
            const auto event = int32_t(image.word(audio+4));
            const auto argument = image.word(audio+8);
            audio += 12;
            switch (event) {
                case -3: host.playSound(1, argument); break;
                case -4: host.audioControl(0, argument); break;
                case -5: host.sequence(argument, 0); break;
                case -6: host.sequence(argument & 65535, argument >> 16); break;
                case -7: host.playClip(argument); break;
                case -8: host.fadeSound(argument); break;
                default: audio = audioStart; return false;
            }
            if (image.word(audio) == 0xFFFFFFFE) {
                audio = audioStart;
                return true;
            }
        }
        return false;
    }

    template<class Host>
    bool tick(uint32_t frame, Host& host) {
        return visuals(frame, host) && sounds(frame, host);
    }
};

// Sequence 12 uses 02098F14 and 02098C38 to scatter models on the XZ
// plane. The initial radius differs, but both grow to 90 on restart.
struct Scatter {
    uint16_t radius = 0;
    int32_t x = 0, z = 0;

    template<class Host>
    void tick(uint32_t callback, bool initial, bool ended, uint16_t frame,
              uint32_t& position, uint32_t& second, Host& host) {
        if (initial || ended) {
            radius = initial ? (callback == 0x02098F14 ? 60 : 90)
                             : std::min<unsigned>(90, uint16_t(radius+30));
            auto coordinate = [&]() {
                return (int32_t(host.random(65536)) - 32768) * radius / 8;
            };
            x = coordinate();
            z = coordinate();
            if (!initial) position = second = 0;
        }
        if (!initial && position == 4096 && frame < 100) {
            host.playSound(1, 192);
            if (frame > 90) host.sequence(127*(130-frame)/40, 0);
        }
    }
};

// 020972EC. The loader can get one group ahead of the animation player.
// The host owns animation resources and reports completion on each tick.
struct ModelStream {
    struct Track {
        uint32_t ready = 1, callback = 0, position = 0;
        uint32_t flags = 0, mode = 0, threshold = 0, speed = 0;
        uint16_t length = 0;

        // 02098968. Bits 1 and 2 pulse on rising edges. Bits 3 and 4
        // retain the corresponding levels for the next update.
        void advance(bool allowLoop, bool& finished) {
            bool end = false, reached = false;
            if (mode & 1) {
                position += speed;
                const uint32_t limit = uint32_t(length) << 12;
                if (int32_t(position) >= int32_t(limit)) {
                    position = (mode & 2) && allowLoop ? 0 : limit-1;
                    finished = end = true;
                }
                reached = int32_t(position) >= int32_t(threshold);
            }
            const unsigned levels = (end ? 8 : 0) | (reached ? 16 : 0);
            flags = (flags & ~30u) | levels | ((levels & ~flags) >> 2);
        }
    };
    struct Model {
        uint32_t id = 0;
        Track tracks[4];
        Scatter scatter;
    };
    Model models[24]{};
    Bytes image;
    uint32_t start = 0, play = 0, load = 0, played = 0, loaded = 0;
    uint32_t randomPosition = 0;
    static constexpr uint32_t group = -3u, stop = -2u, loop = -1u;

    // Models 28–30 may wrap only when their corresponding model 25–27
    // has reached its end earlier in this same traversal.
    template<class Host>
    void advance(uint32_t frame, Host& host) {
        bool finished[3]{};
        for (auto& model : models) {
            if (!model.id) continue;
            const unsigned index = (model.id >> 16) - 25;
            const bool paired = !(model.id & 65535) && index < 6;
            for (auto& track : model.tracks) {
                if (!track.length) continue;
                bool ended = false;
                track.advance(!paired || index < 3 || finished[index-3], ended);
                if (paired && index < 3 && ended) finished[index] = true;
                if (track.callback == 0x02098F14 || track.callback == 0x02098C38)
                    model.scatter.tick(track.callback, false, track.flags & 2, uint16_t(frame),
                                       track.position, model.tracks[1].position, host);
            }
        }
    }

    static std::optional<ModelStream> open(Bytes overlay, unsigned sequence) {
        if (sequence >= sequences) return {};
        ModelStream s;
        s.image = overlay;
        s.start = s.play = s.load = overlay.word(0x02099C80-base + sequence*4) - base;
        if (!overlay.contains(s.start, 4)) return {};
        return s;
    }

    // 020977E8 prefers an existing model over the first vacant slot.
    Model* find(uint32_t id) {
        Model* empty = nullptr;
        for (auto& m : models) {
            if (m.id == id) return &m;
            if (!empty && !m.id) empty = &m;
        }
        if (empty) empty->id = id;
        return empty;
    }

    // 020977E8 without the implicit ID write. 02097C38 marks every track
    // of a newly claimed slot ready before binding any of them.
    Model* claim(uint32_t id) {
        Model* empty = nullptr;
        for (auto& m : models) {
            if (m.id == id) return &m;
            if (!empty && !m.id) empty = &m;
        }
        if (!empty) return nullptr;
        empty->id = id;
        for (auto& track : empty->tracks) track.ready = 1;
        return empty;
    }

    // 020978EC queues the entire first group at priority 10. A busy
    // worker leaves the cursor on the next item for the caller to retry.
    template<class Host>
    bool prime(Host& host) {
        while (image.contains(load, 4)) {
            const auto code = image.word(load);
            if (code == stop) return true;
            if (code == group) {
                load += 4;
                ++loaded;
                if (!image.contains(load, 4)) return false;
                if (image.word(load) == loop) load = start;
                return true;
            }
            if (code == loop || !image.contains(load, 24) ||
                !host.preload(image.word(load+12), 10)) return false;
            load += 20;
        }
        return false;
    }

    template<class Host>
    bool tick(uint32_t& frame, bool preview, Host& host) {
        host.update();
        advance(frame, host);
        if (!image.contains(load, 4)) return false;
        if (loaded == played && image.word(load) < group) {
            if (!image.contains(load, 24)) return false;
            if (host.preload(image.word(load+12), 20)) {
                load += 20;
                if (image.word(load) == group) {
                    load += 4;
                    ++loaded;
                    if (!image.contains(load, 4)) return false;
                    if (image.word(load) == loop) load = start;
                }
            }
        }
        bool waiting = false;
        for (auto& m : models) if (m.id) {
            for (unsigned i = 0; i < 4; ++i) {
                if ((m.tracks[i].flags & 2) || host.complete(m.id, i)) m.tracks[i].ready = 1;
                if (!m.tracks[i].ready) waiting = true;
            }
        }
        if (waiting) return true;
        if (!image.contains(play, 4)) return false;
        if (image.word(play) >= stop) {
            host.finishTask();
            return true;
        }
        while (image.word(play) != group) {
            if (!image.contains(play, 24)) return false;
            if (play == start) frame = 0;
            const auto delay = image.word(play), id = image.word(play+4);
            const auto channel = image.word(play+8), resource = image.word(play+12);
            const auto action = image.word(play+16);
            if (!id || channel >= 4 || delay >= group) return false;
            play += 20;
            auto* model = find(id);
            if (!model) return false;
            if (!host.available(id)) continue;
            auto& track = model->tracks[channel];
            track.ready = action ? loop : 0;
            track.callback = action == loop ? 0 : action;
            const auto length = host.bind(id, channel, resource, bool(action));
            if (!length) return false;
            track.length = *length;
            track.mode = action ? 3 : 1;
            track.flags = track.threshold = 0;
            track.speed = 4096;
            if (track.callback) host.invoke(track.callback, id, channel);
            if (track.callback == 0x02098F14 || track.callback == 0x02098C38)
                model->scatter.tick(track.callback, true, false, uint16_t(frame),
                                    track.position, model->tracks[1].position, host);
            switch (delay >> 28) {
                case 1: {
                    const auto low = delay & 4095, high = (delay >> 16) & 4095;
                    if (low > high) return false;
                    randomPosition = 0u - ((low + host.random(high-low+1)) << 12);
                    track.position = randomPosition;
                    break;
                }
                case 2: track.position = randomPosition; break;
                default: track.position = 0u - (delay << 12); break;
            }
            host.seek(id, channel, track.position);
        }
        play += 4;
        ++played;
        if (!image.contains(play, 4)) return false;
        if (preview && image.word(play) == loop) play = start;
        return true;
    }
};

// 020979B0 and 02097A50. The original worker reads a 32-entry ring
// and publishes into the first free cache slot. Identical resource IDs
// can occur more than once and 02097B98 consumes just the first match.
struct AnimationQueue {
    struct Entry {
        uint32_t id = ~0u;
        std::vector<uint8_t> data;
    };
    std::array<Entry, 32> cache;
    std::array<uint32_t, 32> requests{};
    unsigned head = 0, tail = 0, count = 0;
    bool busy = false;

    bool submit(uint32_t id) {
        if (busy || count == cache.size() || id == ~0u) return false;
        requests[tail] = id;
        tail = (tail+1) & 31;
        busy = true;
        return true;
    }

    bool run(Pack archive) {
        while (head != tail) {
            const auto id = requests[head];
            auto data = unpackLz10(archive.entry(id));
            if (!data) return false;
            auto slot = std::find_if(cache.begin(), cache.end(),
                                     [](const Entry& e) { return e.id == ~0u; });
            if (slot == cache.end()) return false;
            *slot = {id, std::move(*data)};
            ++count;
            head = (head+1) & 31;
        }
        busy = false;
        return true;
    }

    std::optional<std::vector<uint8_t>> take(uint32_t id) {
        if (id == ~0u) return {};
        for (auto& entry : cache) if (entry.id == id) {
            entry.id = ~0u;
            --count;
            return std::move(entry.data);
        }
        return {};
    }
};

// Headless playback completes the worker synchronously. A renderer can
// instead drive ModelStream with its own resource and completion hooks.
template<class Audio>
struct Playback {
    ModelStream models;
    Timeline timeline;
    Pack archive;
    Audio& audio;
    AnimationQueue queue{};
    uint32_t frame = 0;
    bool finished = false;
    // A renderer receives each animation here, by model and channel.
    std::function<bool(uint32_t, unsigned, std::vector<uint8_t>)> onBind{};

    static std::optional<Playback> open(Bytes overlay, unsigned sequence, Pack files, Audio& host) {
        auto stream = ModelStream::open(overlay, sequence);
        auto cues = Timeline::open(overlay, sequence);
        if (!stream || !cues) return {};
        Playback playback{*stream, *cues, files, host};
        if (!playback.models.prime(playback) || !playback.timeline.tick(0, host)) return {};
        return playback;
    }

    bool tick(bool preview = false) {
        if (finished) return true;
        if (!models.tick(frame, preview, *this) || !timeline.tick(frame, audio)) return false;
        ++frame;
        return true;
    }

    bool preload(unsigned resource, unsigned) {
        return queue.submit(resource) && queue.run(archive);
    }
    std::optional<uint16_t> bind(unsigned model, unsigned channel, unsigned resource, bool) {
        auto file = queue.take(resource);
        if (!file) return {};
        const auto length = ClipBank{{file->data(), file->size()}}.length(0);
        if (onBind && !onBind(model, channel, std::move(*file))) return {};
        return length;
    }
    void finishTask() { finished = true; }
    unsigned random(unsigned count) { return audio.random(count); }
    void playSound(unsigned bank, unsigned id) { audio.playSound(bank, id); }
    void sequence(unsigned id, unsigned parameter) { audio.sequence(id, parameter); }
    void update() {}
    bool complete(unsigned, unsigned) { return false; }
    bool available(unsigned) { return true; }
    void invoke(unsigned, unsigned, unsigned) {}
    void seek(unsigned, unsigned, unsigned) {}
};

} // namespace spectrobes::ultimate
