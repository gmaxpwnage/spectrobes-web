#pragma once

#include "../game/graphics/material_animation.hpp"
#include <cassert>

namespace joint_test {
using namespace spectrobes;

// A clip with one joint that slides along X and turns about Y. Keys are
// stored for every second frame, followed by the last frame on its own.
inline std::vector<uint8_t> makeClip() {
    std::vector<uint8_t> file(256);
    auto half = [&](size_t at, unsigned v) { file[at] = uint8_t(v); file[at+1] = uint8_t(v >> 8); };
    auto word = [&](size_t at, uint32_t v) { half(at, v & 0xFFFF); half(at+2, v >> 16); };
    half(12, 16);
    word(16, 32);                       // one block
    word(36, 224);
    file[41] = 1;                       // name table with one entry
    half(46, 8);
    half(48, 4);
    half(50, 8);
    word(52, 40);                       // clip at block + 40
    const size_t clip = 72;
    word(clip, 0x4341004A);
    half(clip + 4, 6);                  // frames 0 to 5
    half(clip + 6, 1);
    word(clip + 8, 1);                  // blends between frames
    word(clip + 12, 80);                // pivot rotations
    half(clip + 20, 24);
    word(clip + 24, 7u << 24 | 512 | 16 | 32);
    word(clip + 28, 0x40000000 | 4u << 16 | 0x20000000);
    word(clip + 32, 64);
    word(clip + 36, 100);
    word(clip + 40, uint32_t(-5));
    word(clip + 44, 0x40000000 | 4u << 16);
    word(clip + 48, 72);
    for (unsigned i = 0; i < 4; ++i) half(clip + 64 + 2*i, i * 1000);
    for (unsigned i = 0; i < 4; ++i) half(clip + 72 + 2*i, 0x8000 | (i == 3));
    half(clip + 80, 4 | 32);            // turn about Y: identity, then 90 degrees
    half(clip + 82, 4096);
    half(clip + 86, 4 | 32);
    half(clip + 90, 4096);
    return file;
}

// Two frames per key, a tail, and colors that must not bleed into green.
inline void testMaterialKeys() {
    const auto at = [](unsigned frame) { return ClipKeys::exact(frame, 2, 8); };
    assert(at(4).first == 1 && at(4).mode == ClipKeys::single);
    assert(at(5).first == 1 && at(5).second == 2 && at(5).mode == ClipKeys::quarter);
    assert(at(6).mode == ClipKeys::half);
    assert(at(7).first == 2 && at(7).second == 1);
    assert(at(9).first == 3 && at(10).first == 4 && at(9).mode == ClipKeys::single);

    uint8_t data[] = {'M', 0, 'A', 'M', 4, 0, 0, 0, 0, 1, 0, 0, 0, 0, 8, 0, 20, 0, 24, 0};
    std::vector<uint8_t> clip(data, data + sizeof data);
    auto word = [&](uint32_t v) { for (int i = 0; i < 4; ++i) clip.push_back(uint8_t(v >> 8*i)); };
    word(0x40000000 | 2u << 16 | 40);  // diffuse, every second frame
    word(0x20007FFF);
    word(0x20000000);
    word(0x20000000);
    word(0x2000001F);
    for (int v : {0x1F, 0x00, 0xE0, 0x03, 0, 0, 0, 0}) clip.push_back(uint8_t(v));
    const MaterialClip colors{{{clip.data(), clip.size()}}};
    assert(colors.sample(0, 0)->diffuse == 0x1F && colors.sample(0, 2 << 12)->diffuse == 0x3E0);
    assert(colors.sample(0, 1 << 12)->diffuse == (0xF | 0x1E0));
    assert(colors.sample(0, 0)->ambient == 0x7FFF && colors.sample(0, 0)->alpha == 31);
    assert(!colors.sample(1, 0));
}

inline void testJoints() {
    testMaterialKeys();
    const auto file = makeClip();
    const auto clip = JointClip::open({file.data(), file.size()});
    assert(clip && clip->frames() == 6 && clip->tracks() == 1);
    assert(clip->trackFor(7) == 0u && !clip->trackFor(0));
    const auto x = [&](int time) { return clip->sample(0, time).translation.x; };
    assert(x(-9) == 0 && x(4096) == 500 && x(2*4096) == 1000 && x(3*4096 + 2048) == 1750);
    assert(x(4*4096) == 2000 && x(4*4096 + 2048) == 2500 && x(5*4096) == 3000 && x(1 << 30) == 3000);
    const auto pose = clip->sample(0, 5*4096);
    assert(pose.unitScale && !pose.unitRotation && pose.translation.y == 100 && pose.translation.z == -5);
    assert((pose.rotation == Rotation{0, 0, 4096, 0, 4096, 0, -4096, 0, 0}));
    const auto turning = clip->sample(0, 4*4096 + 2048);
    assert(turning.rotation[0] == 2896 && turning.rotation[2] == 2896 && turning.rotation[6] == -2896);
    assert(!JointClip::open({file.data(), 60}) && !JointClip::open({file.data(), file.size()}, 1));
}

#ifdef REFERENCE_TEST
inline int32_t* write(const JointPose& pose, int32_t* out) {
    *out++ = pose.unitScale | pose.unitRotation << 1 | pose.zeroTranslation << 2;
    for (int v : pose.rotation) *out++ = v;
    for (const auto& v : {pose.translation, pose.scale, pose.inverseScale})
        for (int n : {v.x, v.y, v.z}) *out++ = n;
    return out;
}
// Returns the number of tracks and stores the joint and flags of each one.
extern "C" int jointTracks(const uint8_t* file, unsigned size, unsigned index, uint32_t* out) {
    const auto clip = JointClip::open({file, size}, index);
    if (!clip) return -1;
    for (unsigned i = 0; i < clip->tracks() && i < 256; ++i) out[i] = clip->joint(i) << 24 | clip->flags(i);
    return int(clip->tracks());
}
extern "C" bool jointSample(const uint8_t* file, unsigned size, unsigned index, unsigned track,
                            const uint8_t* model, unsigned modelSize, unsigned joint,
                            const int32_t* times, unsigned count, int32_t* out) {
    const auto clip = JointClip::open({file, size}, index);
    const auto skeleton = Skeleton::open({model, modelSize});
    if (!clip || !skeleton) return false;
    const auto base = skeleton->pose(joint);
    if (!base) return false;
    for (unsigned i = 0; i < count; ++i) out = write(clip->sample(track, times[i], *base), out);
    return true;
}
extern "C" int skeletonPoses(const uint8_t* model, unsigned size, unsigned index, int32_t* out) {
    const auto skeleton = Skeleton::open({model, size}, index);
    if (!skeleton) return -1;
    for (unsigned i = 0; i < skeleton->joints.count(); ++i) {
        const auto pose = skeleton->pose(i);
        if (!pose || skeleton->joints.find(skeleton->joints.name(i)) != i) return -2;
        out = write(*pose, out);
    }
    return int(skeleton->joints.count());
}
// Counts materials, or joints for visibility clips. kind: 0 color, 1 texture
// transform, 2 texture pattern, 3 visibility.
extern "C" int surfaceCount(const uint8_t* data, unsigned size, unsigned index, unsigned kind) {
    const Bytes file{data, size};
    if (kind == 0) { if (const auto clip = MaterialClip::open(file, index)) return int(clip->materials().count()); }
    if (kind == 1) { if (const auto clip = TextureClip::open(file, index)) return int(clip->materials().count()); }
    if (kind == 2) { if (const auto clip = PatternClip::open(file, index)) return int(clip->materials().count()); }
    if (kind == 3) { if (const auto clip = VisibilityClip::open(file, index)) return int(clip->joints()); }
    return -1;
}
extern "C" bool surfaceSample(const uint8_t* data, unsigned size, unsigned index, unsigned kind,
                              unsigned item, int time, int32_t* out) {
    const Bytes file{data, size};
    if (kind == 0) {
        const auto v = MaterialClip::open(file, index)->sample(item, time);
        if (!v) return false;
        for (int n : {int(v->diffuse), int(v->ambient), int(v->specular), int(v->emission), int(v->alpha)}) *out++ = n;
    } else if (kind == 1) {
        const auto v = TextureClip::open(file, index)->sample(item, time);
        if (!v) return false;
        for (int n : {v->unitScale() | v->unitRotation() << 1 | v->zeroMove() << 2, v->scaleS, v->scaleT,
                      v->sine, v->cosine, v->moveS, v->moveT}) *out++ = n;
    } else if (kind == 2) {
        const auto v = PatternClip::open(file, index)->sample(item, time);
        if (!v || !v->texture) return false;
        std::memcpy(out, v->texture, 16);
        out[4] = v->palette != nullptr;
        if (v->palette) std::memcpy(out + 5, v->palette, 16);
    } else
        *out = VisibilityClip::open(file, index)->visible(item, time);
    return true;
}
#endif
} // namespace joint_test
