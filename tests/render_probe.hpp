#pragma once

#include "../game/graphics/model.hpp"
#include <cassert>

namespace render_test {
using namespace spectrobes;

// Keeps what the renderer submits as a flat list: the command and its
// parameter count, then the parameters. Meshes keep their offset and size.
struct Recorder {
    const uint8_t* file = nullptr;
    std::vector<uint32_t> words{};
    void command(Geometry op, const uint32_t* values, unsigned count) {
        words.push_back(uint32_t(op) | count << 8);
        words.insert(words.end(), values, values + count);
    }
    void mesh(Bytes list) {
        words.insert(words.end(), {0xFF | 2 << 8, uint32_t(list.data - file), uint32_t(list.size)});
    }
};

inline void testMatrices() {
    MatrixUnit unit;
    auto send = [&](Geometry op, std::initializer_list<int> values) {
        std::vector<uint32_t> raw(values.begin(), values.end());
        raw.resize(16);
        unit.command(op, raw.data());
    };
    send(Geometry::translate, {4096, 0, 0});
    send(Geometry::multiply3x3, {0, 4096, 0, -4096, 0, 0, 0, 0, 4096});
    send(Geometry::storeMatrix, {3});
    send(Geometry::scale, {8192, 4096, 4096});
    send(Geometry::translate, {4096, 0, 0});
    // One step along the turned and doubled X axis. Normals keep their length.
    assert(unit.current.position[9] == 4096 && unit.current.position[10] == 8192);
    assert(unit.current.position[1] == 8192 && unit.current.normal[1] == 4096);
    send(Geometry::restoreMatrix, {3});
    assert(unit.current.position[10] == 0 && unit.current.position[1] == 4096);
    // Other matrix modes leave the position alone.
    send(Geometry::matrixMode, {0});
    send(Geometry::identity, {});
    assert(unit.current.position[9] == 4096);
}

inline void testTextureMatrix() {
    MaterialState s;
    s.width = 64;
    s.height = 32;
    auto m = Model::textureMatrix(s);
    for (unsigned i = 0; i < 16; ++i) assert(m[i] == (i % 5 ? 0u : i == 10 ? 0u : 4096u));
    // A quarter turn swaps the axes and corrects for the sides.
    s.transform.sine = 4096;
    s.transform.cosine = 0;
    m = Model::textureMatrix(s);
    assert(m[0] == 0 && int32_t(m[1]) == -2048 && m[4] == 8192);
}

inline void testRender() {
    testMatrices();
    testTextureMatrix();
    const uint8_t damaged[64] = {};
    assert(!Model::open({damaged, sizeof damaged}));
}

#ifdef REFERENCE_TEST
struct RenderClip {
    const uint8_t* data;
    uint32_t size, index;
    int32_t time;
};
// `scene` is three material words followed by the view matrix.
inline int draw(const Model& model, const ModelAnimation& animation, const uint8_t* file, const uint32_t* scene,
                uint32_t* out, unsigned capacity) {
    Recorder sink{file};
    ModelRenderer<Recorder> renderer(model, animation, {scene[0], scene[1], scene[2]}, sink);
    renderer.matrices.command(Geometry::load4x3, scene + 3);
    if (!renderer.draw()) return -2;
    if (sink.words.size() > capacity) return -3;
    std::copy(sink.words.begin(), sink.words.end(), out);
    return int(sink.words.size());
}
// `clips` holds joint, color, texture and visibility clips. Empty ones are
// skipped.
extern "C" int renderModel(const uint8_t* file, unsigned size, unsigned index, const RenderClip* clips,
                           const uint32_t* scene, uint32_t* out, unsigned capacity) {
    const auto model = Model::open({file, size}, index);
    if (!model) return -1;
    ModelAnimation a;
    auto bytes = [&](unsigned i) { return Bytes{clips[i].data, clips[i].size}; };
    if (clips[0].data) a.joints = JointClip::open(bytes(0), clips[0].index);
    if (clips[1].data) a.colors = MaterialClip::open(bytes(1), clips[1].index);
    if (clips[2].data) a.textures = TextureClip::open(bytes(2), clips[2].index);
    if (clips[3].data) a.visibility = VisibilityClip::open(bytes(3), clips[3].index);
    a.jointTime = clips[0].time;
    a.colorTime = clips[1].time;
    a.textureTime = clips[2].time;
    a.visibilityTime = clips[3].time;
    return draw(*model, a, file, scene, out, capacity);
}
// Ten inputs: scales, sine, cosine, movement, size, then the two ratios.
extern "C" void textureMatrix(const int32_t* in, uint32_t* out) {
    MaterialState s;
    s.transform = {in[0], in[1], in[2], in[3], in[4], in[5]};
    s.width = in[6];
    s.height = in[7];
    s.widthRatio = in[8];
    s.heightRatio = in[9];
    const auto m = Model::textureMatrix(s);
    std::copy(m.begin(), m.end(), out);
}
#endif
} // namespace render_test
