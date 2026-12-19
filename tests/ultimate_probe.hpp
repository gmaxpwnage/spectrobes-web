#pragma once

#include "../game/ultimate.hpp"

#include <cassert>

namespace ultimate_test {
using namespace spectrobes::ultimate;

struct Audio {
    uint32_t hash = 0;
    void push(uint32_t kind, uint32_t a = 0, uint32_t b = 0) {
        hash = ((hash*37 + kind)*37 + a)*37 + b;
    }
    unsigned random(unsigned count) { push(1, count); return count-1; }
    void playSound(unsigned bank, unsigned id) { push(2, bank, id); }
    void audioControl(unsigned channel, unsigned id) { push(3, channel, id); }
    void sequence(unsigned id, unsigned parameter) { push(4, id, parameter); }
    void playClip(unsigned id) { push(5, id); }
    void fadeSound(unsigned length) { push(6, length); }
};

inline void testUltimate() {
    assert(route(spectrobes::shutdownStep) == Handler::close);
    assert(route(0xFF031100) == Handler::begin);
    assert(route(0xFF031101) == Handler::frame);
    assert(route(4) == Handler::idle);
    assert(!Selection::decode(0xFF001200, 0));
    assert(!Selection::decode(0xFF190000, 0));
    assert(!Timeline::open({}, 0));
    assert(!ModelStream::open({}, 0));
    uint8_t compressed[] = {0x10, 7, 0, 0, 0x40, 'a', 0x30, 0};
    assert(spectrobes::unpackLz10({compressed, 8}) == std::vector<uint8_t>(7, 'a'));
    assert(!spectrobes::unpackLz10({compressed, 7}));
    compressed[7] = 1;
    assert(!spectrobes::unpackLz10({compressed, 8}));
    compressed[7] = 0;
    uint8_t offsets[] = {0,0,0,0,8,0,0,0};
    AnimationQueue queue;
    for (unsigned i = 0; i < 32; ++i) {
        assert(queue.submit(0) && !queue.submit(0));
        assert(queue.run({{offsets, 8}, {compressed, 8}}));
    }
    assert(!queue.submit(0) && !queue.take(1));
    for (unsigned i = 0; i < 32; ++i) assert(queue.take(0)->size() == 7);
    assert(!queue.take(0) && !queue.count && queue.head == 0 && queue.tail == 0);
    assert(Selection::decode(0, 0x20A)->sequence == 17);
    Audio audio;
    Channel down{0x01020104, 0, 10};
    for (unsigned value : {4, 4, 3, 3, 2, 2, 1, 1}) {
        assert(down.tick(audio));
        assert(down.value == value);
    }
    Channel bad{0x02020204};
    assert(!bad.tick(audio));
}

#ifdef REFERENCE_TEST
extern "C" unsigned unpackAnimation(const uint8_t* input, unsigned size, uint8_t* output, unsigned capacity) {
    auto bytes = spectrobes::unpackLz10({input, size});
    if (!bytes || bytes->size() > capacity) return 0;
    std::copy(bytes->begin(), bytes->end(), output);
    return unsigned(bytes->size());
}

extern "C" unsigned ultimatePlayback(const uint8_t* data, unsigned size, unsigned sequence,
                                      const uint8_t* offsets, const uint8_t* archive, unsigned length,
                                      uint32_t* out, unsigned limit) {
    Audio audio;
    auto p = Playback<Audio>::open({data, size}, sequence, {{offsets, 3156*4}, {archive, length}}, audio);
    if (!p) return 0;
    for (unsigned tick = 1; tick <= limit; ++tick) {
        if (!p->tick()) return 0;
        auto& m = p->models;
        auto& t = p->timeline;
        uint32_t hash = 0;
        for (auto& model : m.models) if (model.id) {
            for (auto& track : model.tracks)
                for (auto v : {track.ready, track.position, track.flags})
                    hash = hash*37 + v;
        }
        for (auto v : {p->frame, base+m.play, m.played, base+m.load, m.loaded,
                       p->queue.count, t.first.value, t.second.value, audio.hash, hash})
            *out++ = v;
        if (p->finished) return tick;
    }
    return 0;
}

extern "C" void ultimateSchedule(uint32_t* s) {
    struct Host : Audio {
        uint32_t* input;
        unsigned reads = 0;
        uint32_t vblanks() { return input[3] + (reads++ ? input[4] : 0); }
        unsigned scanline() { return input[5]; }
        void controls() { push(0x9631C); }
        unsigned priority(unsigned i) { return input[9+i]; }
        void draw(unsigned i) { push(0x969E8, i); }
        void flush() { push(0x19650); }
        void prepareCamera() { push(0x17E0C); }
        void applyCamera() { push(0x19568); }
        bool active(unsigned i) { return input[6] & (1u << i); }
        void waitVBlank() { push(0x770C); }
        void delay(unsigned n) { push(0x3F008, n); }
        void swapBuffers(unsigned n) { push(0x540, n); }
        unsigned poll() { push(0x24D38); return input[7]; }
    } host;
    host.input = s;
    Scene scene;
    scene.current = {s[0], 0, bool(s[1])};
    scene.held = s[2];
    FrameScheduler scheduler{s[8]};
    scheduler.tick(scene, host);
    s[0] = scheduler.frame;
    s[1] = scheduler.progress;
    s[2] = scheduler.status;
    s[3] = scene.finished;
    s[4] = host.hash;
}

extern "C" void ultimateAdvance(uint32_t* s) {
    struct Host : Audio {
        uint32_t* values;
        unsigned random(unsigned count) { push(1, count); return *values++; }
    } host;
    host.values = s+2;
    ModelStream stream;
    auto* row = s+6;
    for (unsigned i = 0; i < 8; ++i, row += 12) {
        auto& m = stream.models[i];
        m.id = row[0];
        m.scatter.radius = row[1];
        m.tracks[0] = {0, row[2], row[3], row[4], row[5], row[6], row[7], uint16_t(row[8])};
        m.tracks[1].position = row[9];
        if (s[1] && row[2])
            m.scatter.tick(row[2], true, false, 0, m.tracks[0].position,
                           m.tracks[1].position, host);
    }
    if (!s[1]) stream.advance(s[0], host);
    s[0] = host.hash;
    row = s+6;
    for (unsigned i = 0; i < 8; ++i, row += 12) {
        auto& m = stream.models[i];
        row[1] = m.scatter.radius;
        row[3] = m.tracks[0].position;
        row[4] = m.tracks[0].flags;
        row[9] = m.tracks[1].position;
        row[10] = m.scatter.x;
        row[11] = m.scatter.z;
    }
}

extern "C" bool ultimateModels(const uint8_t* data, unsigned size, unsigned id,
                               bool preview, uint32_t* out) {
    auto stream = ModelStream::open({data, size}, id);
    if (!stream) return false;
    struct Host : Audio {
        unsigned tick = 0;
        void update() { push(7); }
        bool preload(unsigned resource, unsigned limit) {
            push(8, resource, limit);
            return tick % 5 != 0;
        }
        bool complete(unsigned, unsigned) { return tick == 21 || tick == 24; }
        bool available(unsigned) { return true; }
        std::optional<uint16_t> bind(unsigned model, unsigned channel, unsigned resource, bool) {
            push(9, model, channel);
            push(10, resource);
            return 0;
        }
        void invoke(unsigned callback, unsigned model, unsigned channel) {
            push(callback, model, channel);
        }
        void seek(unsigned, unsigned, unsigned) {}
        void finishTask() { push(11); }
    } host;
    stream->models[0].id = 123;
    stream->models[0].tracks[0].ready = 0;
    uint32_t frame = 100;
    for (; host.tick < 26; ++host.tick) {
        if (!stream->tick(frame, preview, host)) return false;
        for (auto v : {base+stream->play, stream->played, base+stream->load,
                       stream->loaded, frame++, stream->randomPosition, host.hash}) *out++ = v;
        for (auto& model : stream->models) if (model.id)
            for (auto& track : model.tracks) {
                *out++ = track.ready;
                *out++ = track.callback;
                *out++ = track.position;
            }
    }
    return true;
}

extern "C" void previewControls(uint32_t* state) {
    struct Host {
        unsigned count = 0, descriptor = 0;
        void finishTask() { ++count; }
        void change(unsigned id) { descriptor = id; }
    } host;
    Scene scene;
    scene.current = {state[0], state[1], true};
    scene.next = {state[2], state[3], true};
    scene.sample(state[4], state[5], 0, 0);
    scene.previewControls(state[6], state[7], host);
    state[0] = scene.next.sequence;
    state[1] = scene.next.stage;
    state[2] = host.count;
    state[3] = host.descriptor;
}

extern "C" bool ultimateTrace(const uint8_t* data, unsigned size, unsigned id,
                              unsigned frames, uint32_t* out) {
    auto timeline = Timeline::open({data, size}, id);
    if (!timeline) return false;
    auto& t = *timeline;
    Audio host;
    for (unsigned i = 0; i < frames; ++i) {
        if (!t.tick(i % 320, host)) return false;
        for (auto n : {t.visual + base, t.first.command, t.second.command, t.first.remaining,
                       t.second.remaining, t.first.value, t.second.value, t.audio + base, host.hash})
            *out++ = n;
    }
    return true;
}

extern "C" bool ultimateScene(uint32_t* state) {
    Scene scene;
    const auto selected = Selection::decode(state[0], state[1]);
    if (!selected) return false;
    scene.current = *selected;
    scene.next = {state[2], state[3], true};
    scene.finished = state[4];
    scene.interrupted = state[5];
    scene.held = state[6];
    scene.sample(state[7], state[8], state[9], state[10]);
    uint16_t top = state[11], bottom = state[12];
    const auto done = scene.fade(top, bottom, state[13]);
    const auto destination = scene.leave(state[14]);
    const uint32_t out[] = {scene.current.sequence, scene.current.stage, scene.current.preview,
        scene.held, scene.pressed, scene.released, scene.repeated, scene.lifted, scene.previous,
        top, bottom, done, uint32_t(destination.action), destination.descriptor, destination.argument};
    std::copy_n(out, 15, state);
    return true;
}
#endif
} // namespace ultimate_test
