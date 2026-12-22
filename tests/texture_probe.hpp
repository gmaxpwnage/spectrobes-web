#pragma once

#include "render_probe.hpp"

namespace texture_test {
using namespace spectrobes;

inline void testPool() {
    VideoPool pool({{0, 64}, {64, 64}}, 4);
    const auto a = pool.allocate(48, 16), b = pool.allocate(32, 16);
    assert(a && a->start == 0 && b && b->start == 64);
    // Banks stay apart until a neighbour is freed.
    assert(!pool.allocate(40, 16));
    assert(pool.release(*b));
    assert(pool.allocate(40, 16)->start == 48);
    // Alignment leaves the skipped bytes at the front of the list.
    VideoPool odd({{8, 120}}, 2);
    assert(odd.allocate(16, 16)->start == 16 && odd.allocate(8, 8)->start == 8);
    VideoPool full({{8, 120}}, 1);
    assert(!full.allocate(16, 16));
}

inline void testMemory() {
    // The second bank fills up first.
    TextureMemory memory;
    assert(memory.allocateTexels(100)->start == 0x20000 && memory.allocateTexels(0x20000)->start == 0x60000);
    TextureMemory small(0x20000, 0x8000);
    assert(small.allocateTexels(0)->size == 16 && !small.allocateTexels(0x20000));
    assert(small.allocateColors(3)->key(3) == (1u << 16) && small.allocateColors(8)->start == 16);
}

inline void testTextures() {
    testPool();
    testMemory();
    const uint8_t damaged[64] = {'B', 'T', 'X', '0'};
    assert(!TextureSet::open({damaged, sizeof damaged}));
}

#ifdef REFERENCE_TEST
struct Session {
    TextureMemory memory;
    std::vector<TextureSet> sets{};
    const uint8_t* file = nullptr;
    uint32_t* out = nullptr;
    void push(uint32_t kind, uint32_t start, Bytes data) {
        for (uint32_t v : {kind, start, uint32_t(data.data - file), uint32_t(data.size)}) *out++ = v;
    }
    void uploadTexels(uint32_t start, Bytes data) { push(1, start, data); }
    void uploadColors(uint32_t start, Bytes data) { push(2, start, data); }
};
extern "C" Session* textureSession(uint32_t texels, uint32_t colors, unsigned nodes) {
    return new Session{TextureMemory(texels, colors, nodes)};
}
extern "C" void textureClose(Session* s) { delete s; }
// Keys are zero when memory runs out.
extern "C" uint32_t textureAllocate(Session* s, bool colors, uint32_t size) {
    const auto span = colors ? s->memory.allocateColors(size) : s->memory.allocateTexels(size);
    return span ? span->key(colors ? 3 : 4) : 0;
}
extern "C" bool textureRelease(Session* s, bool colors, uint32_t start, uint32_t size) {
    return (colors ? s->memory.colors : s->memory.texels).release({start, size});
}
// Writes both keys and then four words per upload. Returns the set number.
extern "C" int textureLoad(Session* s, const uint8_t* file, unsigned size, uint32_t* out) {
    auto set = TextureSet::open({file, size});
    if (!set) return -1;
    s->file = file;
    s->out = out + 2;
    if (!s->memory.load(*set, *s)) return -2;
    out[0] = set->texels.key(4);
    out[1] = set->colors.key(3);
    s->sets.push_back(*set);
    return int(s->sets.size()) - 1;
}
extern "C" void textureUnload(Session* s, unsigned set) { s->memory.unload(s->sets[set]); }

// Dresses the model, then writes image, palette and both ratios of every
// material. With `pattern`, it draws instead and returns the word count.
extern "C" int textureDress(Session* s, unsigned set, const uint8_t* file, unsigned size, unsigned index,
                            bool release, bool* complete, const render_test::RenderClip* pattern,
                            const uint32_t* scene, uint32_t* out, unsigned capacity) {
    auto model = Model::open({file, size}, index);
    if (!model) return -1;
    *complete = model->dress(s->sets[set]);
    if (release) model->undress();
    if (pattern) {
        ModelAnimation a;
        a.patterns = PatternClip::open({pattern->data, pattern->size}, pattern->index);
        a.patternSet = &s->sets[set];
        a.patternTime = pattern->time;
        if (!a.patterns) return -2;
        return render_test::draw(*model, a, file, scene, out, capacity);
    }
    for (unsigned i = 0; i < model->materials.count(); ++i) {
        const auto m = model->material(i, {});
        for (uint32_t v : {m->image, m->palette, uint32_t(m->widthRatio), uint32_t(m->heightRatio)}) *out++ = v;
    }
    return int(model->materials.count());
}
#endif
} // namespace texture_test
