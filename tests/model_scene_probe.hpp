// The lists of models and how they are drawn.
#pragma once

#include <cassert>
#include <cstring>
#include <memory>

#include "../game/graphics/model_scene.hpp"

namespace model_scene_test {
using namespace spectrobes::model_scene;
inline void testModelScene() {
    List<int> list(3);
    assert(list.addLast(1) && list.addFirst(2) && list.addLast(3) && !list.addFirst(4));
    assert(list.items() == (std::vector<int>{2, 1, 3}) && list.remove(1) && !list.remove(1) && !list.full());
    assert(Surroundings{}.polygonFlags() == 0x8000);
}
} // namespace model_scene_test

#ifdef REFERENCE_TEST
// 0 start, 1 first, 2 last, 3 remove. `out` gets the list.
extern "C" int modelSceneList(int what, uint32_t value, uint32_t* out, int* count) {
    static std::unique_ptr<model_scene_test::List<uint32_t>> list;
    int result = 1;
    if (what == 0) list = std::make_unique<model_scene_test::List<uint32_t>>(value);
    if (what == 1) result = list->addFirst(value);
    if (what == 2) result = list->addLast(value);
    if (what == 3) result = list->remove(value);
    *count = int(list->items().size());
    std::copy(list->items().begin(), list->items().end(), out);
    return result;
}
extern "C" void modelSceneStart(int16_t* lights, uint32_t* attributes, uint32_t* colors) {
    const model_scene_test::Surroundings s;
    std::memcpy(lights, s.lights.data(), 32);
    const uint32_t a[]{s.lightMask, s.polygonMode, s.cull, s.polygonId, s.alpha, s.polygonFlags()};
    const uint32_t c[]{s.diffuse, s.ambient, s.vertexColor, s.specular, s.emission, s.shininess};
    std::memcpy(attributes, a, sizeof a), std::memcpy(colors, c, sizeof c);
}
namespace model_scene_test {
struct Recorder {
    Model* first;
    int32_t* out;
    int n = 0;
    template <class V> void put(const V& v) { std::memcpy(out + n, &v, sizeof v), n += sizeof v / 4; }
    void place(const spectrobes::title::Triple& s, const spectrobes::title::Rotation& r, const spectrobes::title::Triple& p) { put(1), put(s), put(r), put(p); }
    void placeUnder(const std::array<int32_t, 12>& m, const spectrobes::title::Triple& s, const spectrobes::title::Rotation& r, const spectrobes::title::Triple& p) {
        put(23), put(m), put(27), put(s), put(26), put(r), put(28), put(p);
    }
    void model(const Model& m) { put(2), put(int(&m - first)); }
    void firstShape(const Model& m) { put(3), put(int(&m - first)); }
};
} // namespace model_scene_test
// Each model is 0xFC bytes in the game's layout. Returns the number of words, each drawing led by its kind.
extern "C" int modelSceneDraw(const uint8_t* records, int count, const int16_t* sines, int32_t* out) {
    using namespace model_scene_test;
    spectrobes::AngleTables angles{};
    angles.sinCos = sines;
    std::vector<Model> models(count);
    std::vector<Model*> order;
    for (int i = 0; i < count; ++i) {
        const uint8_t* r = records + 0xFC * i;
        auto& m = models[i];
        std::memcpy(&m.mode, r, 4), std::memcpy(&m.pitch, r + 10, 2), std::memcpy(&m.yaw, r + 12, 2), std::memcpy(&m.roll, r + 14, 2);
        std::memcpy(&m.scale, r + 0x10, 12), std::memcpy(&m.position, r + 0x40, 12), std::memcpy(&m.matrix, r + 0x70, 48);
        order.push_back(&m);
    }
    model_scene_test::Recorder host{models.data(), out};
    draw(order, angles, host);
    return host.n;
}
#endif
