#pragma once

#include "../game/ultimate/ultimate_cast.hpp"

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

// Records bindings as (kind, a, b, c). Handles carry the resource number.
struct CastHost {
    std::vector<uint32_t> events;
    void push(uint32_t kind, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0) {
        events.insert(events.end(), {kind, a, b, c});
    }
    static constexpr uint32_t handle = 0x10000;
    uint32_t unpack(uint32_t resource) { push(1, resource); return handle + resource; }
    uint32_t load(uint32_t resource) { push(2, resource); return handle + resource; }
    bool hasTextures(uint32_t model) { return (model - handle) % 3 == 0; }
    void bindTexturedModel(unsigned slot, uint32_t model, uint32_t parameter) {
        push(3, slot, model - handle, parameter);
    }
    void bindModel(unsigned slot, uint32_t model, uint32_t parameter) {
        push(4, slot, model - handle, parameter);
    }
    void shareModel(unsigned slot, unsigned source, uint32_t parameter) { push(5, slot, source, parameter); }
    void bindTexture(unsigned slot, uint32_t texture) { push(6, slot, texture - handle); }
    uint16_t attachAnimation(unsigned slot, unsigned track, uint32_t resource, int32_t clip) {
        push(7, slot | track << 8, resource, uint32_t(clip));
        return 30;
    }
    void loadItem(unsigned, unsigned id) { push(8, id); }
    void clearTexture(unsigned slot) { push(9, slot); }
    bool preload(unsigned, unsigned) { return true; }
};

inline void testCast() {
    CastHost host;
    DisplayRecords records{};
    records[0].id = records[2].id = 99;
    uint8_t save[0x10DE]{};
    save[0x10BC] = 5;
    save[0x10C0] = 6;
    placePartners({save, sizeof save}, records, host);
    assert(records[1].id == 0x10000 && records[1].priority == 8 && records[1].position[1] == -15360);
    assert(records[3].id == 0x20000 && records[3].priority == 9 && records[3].position[1] == 0);
    assert((host.events == std::vector<uint32_t>{2,5,0,0, 4,1,5,0, 2,0,0,0, 6,1,0,0,
                                                  2,6,0,0, 4,3,6,0, 2,0,0,0, 6,3,0,0}));
    // Placement stops at the first row without a model, even with room left.
    Cast cast;
    cast.entries[0] = {7, 8, {}, {}, 25, 100, -100};
    cast.entries[2] = {9, 10, {}, {}, 26};
    host.events.clear();
    cast.place(records, host);
    assert(records[4].id == 25 && records[4].priority == 5 && records[4].position[0] == 100);
    assert(records[4].position[2] == -100 && !records[5].id && host.events.size() == 16);
    // A stream slot claimed for animation starts with every track ready.
    ModelStream stream;
    stream.models[0].id = 1;
    stream.models[1].tracks[2].ready = 0;
    cast.entries[0].animations = {0, 0, 40, 0};
    cast.entries[0].clips = {0, 0, -1, 0};
    host.events.clear();
    assert(cast.animate(stream, records, host));
    const auto& model = stream.models[1];
    assert(model.id == 25 && model.tracks[2].ready == 1 && model.tracks[3].ready == 1);
    assert(model.tracks[3].mode == 2 && model.tracks[3].length == 30);
    assert((host.events == std::vector<uint32_t>{7, 4 | 3 << 8, 40, 0xFFFFFFFF}));
    assert(!previewStage(save, sizeof save - 1, {}, 0));
    // An absent team builds nothing. A leader needs its body item.
    assert(!Cast::assemble({save, sizeof save}, {}, {}, {})->entries[0].model);
    const unsigned leader = 2448 + 888;
    save[leader + 48] = save[leader + 44] = 1;
    assert(!Cast::assemble({save, sizeof save}, {}, {}, {}));
}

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
    testCast();
}

#ifdef REFERENCE_TEST
// Runs the scene entry order: preview stage, equipment, then 02095BDC.
// Outputs 5 words per record, 13 per cast row and 13 per stream slot.
extern "C" bool ultimateCast(const uint8_t* overlay, unsigned overlaySize, const uint8_t* main,
                             unsigned mainSize, const uint8_t* items, unsigned itemsSize,
                             uint8_t* save, unsigned saveSize, unsigned sequence, int stage,
                             uint32_t* events, unsigned* eventCount, uint32_t* out) {
    const spectrobes::Bytes image{overlay, overlaySize};
    if (stage >= 0 && !previewStage(save, saveSize, image, unsigned(stage))) return false;
    CastHost host;
    std::array<spectrobes::Bytes, 6> equipment{};
    loadEquipment({save, saveSize}, {items, itemsSize}, equipment, host);
    auto stream = ModelStream::open(image, sequence);
    DisplayRecords records{};
    if (!stream || !prepareModels(image, {main, mainSize}, {save, saveSize}, equipment,
                                  sequence, records, *stream, host)) return false;
    std::copy(host.events.begin(), host.events.end(), events);
    *eventCount = unsigned(host.events.size());
    for (auto& r : records)
        for (uint32_t v : {r.id, r.priority, uint32_t(r.position[0]), uint32_t(r.position[1]),
                           uint32_t(r.position[2])}) *out++ = v;
    auto cast = Cast::assemble({save, saveSize}, {main, mainSize}, image, equipment);
    for (auto& e : cast->entries) {
        for (uint32_t v : {e.model, e.texture}) *out++ = v;
        for (auto v : e.animations) *out++ = v;
        for (auto v : e.clips) *out++ = uint32_t(v);
        for (uint32_t v : {e.id, uint32_t(e.x), uint32_t(e.z)}) *out++ = v;
    }
    for (auto& m : stream->models) {
        *out++ = m.id;
        for (auto& t : m.tracks) *out++ = t.ready;
        for (auto& t : m.tracks) *out++ = t.mode;
        for (auto& t : m.tracks) *out++ = t.callback;
    }
    return true;
}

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
        void applyLights() { push(0x17E0C); }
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
