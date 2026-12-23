#include "../game/excavation/excavation.hpp"
#include "../game/graphics/camera.hpp"
#include <cstring>
#include <cassert>

namespace dig = spectrobes::excavation;

#ifdef REFERENCE_TEST
static_assert(sizeof(dig::Particle) == 40);
extern "C" void scatterCell(void* records, const int16_t* arc, const int16_t* pairs,
                            int dx, int dy, const void* matrices) {
    spectrobes::Camera camera;
    std::memcpy(&camera, matrices, sizeof(camera));
    dig::Debris pool;
    std::memcpy(&pool, records, sizeof(pool));
    auto ray = camera.unproject({112 + dx, 96 + dy});
    dig::scatter(pool, {arc, pairs}, ray.nearPoint, 53, dx, dy);
    std::memcpy(records, &pool, sizeof(pool));
}
extern "C" void resetPool(void* records, uint16_t* seeds) {
    dig::Debris pool;
    std::memcpy(&pool, records, sizeof(pool));
    spectrobes::Random random{seeds[0], seeds[1]};
    dig::initialize(pool, random);
    seeds[0] = random.seed;
    seeds[1] = random.mix;
    std::memcpy(records, &pool, sizeof(pool));
}
extern "C" void spawn(void* records, const int32_t* v) {
    dig::Debris pool;
    std::memcpy(&pool, records, sizeof(pool));
    dig::launch(pool, {v[0], v[1], v[2]}, {v[3], v[4], v[5]});
    std::memcpy(records, &pool, sizeof(pool));
}
extern "C" void simulate(void* records, const uint8_t* mask, const uint8_t* soil, const void* matrices) {
    spectrobes::Camera camera;
    std::memcpy(&camera, matrices, sizeof(camera));
    dig::Debris pool;
    std::memcpy(&pool, records, sizeof(pool));
    dig::advance(pool, mask, soil, [&](dig::Vector3 p) {
        return camera.project(p).pixel;
    });
    std::memcpy(records, &pool, sizeof(pool));
}
// Minimal C ABI for the optional cartridge comparison.
extern "C" unsigned applyStamp(const uint8_t* mask, uint8_t* soil, const uint16_t* texture,
                               const uint8_t* weights, const int* params, unsigned* state,
                               unsigned* offsets, uint16_t* colors, unsigned* events) {
    dig::TextureWrite entries[dig::width * dig::height];
    dig::Uploads queue{entries, state[0]};
    uint16_t counter = state[1];
    const dig::Surface field{mask, soil, texture, unsigned(params[0]), unsigned(params[1])};
    const dig::Tool tool{weights, unsigned(params[2]), unsigned(params[3])};
    auto emit = [&](unsigned x, unsigned y, unsigned depth, int, int) {
        events[state[2]++] = x | (y << 8) | (depth << 16);
    };
    const auto result = params[7] < 0
        ? dig::stamp(field, tool, params[4], params[5], params[6], queue, counter, emit)
        : dig::stroke(field, tool, {params[4], params[5]}, {params[7], params[8]}, queue, counter, emit);
    for (unsigned i = state[0]; i < queue.count; ++i) {
        offsets[i] = entries[i].offset;
        colors[i] = entries[i].color;
    }
    state[0] = queue.count;
    state[1] = counter;
    return result;
}
extern "C" int sample(const uint8_t* mask, const uint8_t* soil, const uint8_t* weights,
                      int x, int y) {
    return dig::brushDepth(mask, soil, weights, x, y);
}
extern "C" unsigned measure(const uint8_t* mask, const uint8_t* soil) {
    return dig::progress(mask, soil);
}
extern "C" unsigned tint(unsigned color, unsigned depth, unsigned mode) {
    return dig::shade(color, depth, mode);
}
extern "C" unsigned prepare(const uint8_t* mask, uint8_t* soil, unsigned* offsets) {
    unsigned count = 0;
    dig::initialize(mask, soil, [&](unsigned offset) { offsets[count++] = offset; });
    return count;
}
#else
int main() {
    uint8_t mask[256 * 192]{};
    uint8_t soil[224 * 192]{};
    mask[224] = 255; // padding, outside the field
    assert(dig::progress(mask, soil) == 100);
    mask[223] = 80;
    mask[256] = 79;
    mask[191 * 256 + 223] = 81;
    unsigned offsets[2]{}, count = 0;
    dig::initialize(mask, soil, [&](unsigned offset) {
        assert(count < 2);
        offsets[count++] = offset;
    });
    assert(count == 2 && offsets[0] == 446 && offsets[1] == 98238);
    for (auto depth : soil) assert(depth == 80);
    assert(dig::progress(mask, soil) == 66);
    soil[224] = 79;
    assert(dig::progress(mask, soil) == 100);
    dig::Coverage coverage;
    assert(dig::scan(coverage, mask, soil, 223, 37) == 37);
    assert(dig::scan(coverage, mask + 223, soil + 223, 1) == 80);
    assert(coverage.total == 1 && coverage.uncovered == 1);
    assert(dig::shade(0x8000, 128, 0) == 0);
    assert(dig::shade(0x7fff, 64, 0) == 0xbdef);
    assert(dig::shade(0x7fff, 64, 6) == 0xfdef);
    uint8_t weights[225]{};
    weights[7 * 15 + 7] = 3;
    assert(dig::brushDepth(mask, soil, weights, 120, 0) == 77);
    mask[120] = 80;
    mask[7] = 41;
    assert(dig::brushDepth(mask, soil, weights, 120, 0) == 38);
    assert(dig::brushDepth(mask, soil, weights, -1, 0) == 0);
    weights[7 * 15 + 7] = 100;
    assert(dig::brushDepth(mask, soil, weights, 120, 0) == 0);

    static dig::TextureWrite entries[224 * 192];
    static uint16_t texture[256 * 192];
    dig::Uploads queue{entries, 0};
    dig::Surface field{mask, soil, texture, 0xabcd0123, 6};
    dig::Tool tool{weights, 10, 42};
    weights[112] = 1;
    texture[256] = 0x7fff;
    mask[256] = 60;
    uint16_t counter = 128;
    unsigned emitted = 0;
    auto stroke = [&](int reference) {
        return dig::stamp(field, tool, 0, 1, reference, queue, counter,
            [&](unsigned x, unsigned y, unsigned depth, int dx, int dy) {
                assert(dx == 0 && dy == 0);
                assert(x == 0 && y == 1 && depth == 64);
                ++emitted;
            });
    };
    assert(stroke(73) == 0 && counter == 0 && emitted == 1);
    assert(entries[0].offset == 8 * 0x123 + 512 && entries[0].color == 0xfdef);
    assert(stroke(60) == 0 && soil[224] == 60 && queue.count == 2);
    assert(entries[1].offset == entries[0].offset && entries[1].color == 0);
    queue.count = dig::stampLimit;
    assert(stroke(60) == 42);
    soil[224] = 80;
    assert(stroke(60) == 0 && soil[224] == 80 && queue.count == dig::stampLimit);

    unsigned n = 0;
    dig::rasterize({4, 2}, {0, 0}, [&](dig::Point p) {
        assert(p.x == int(n) && p.y == int(n / 2));
        ++n;
    });
    assert(n == 5);
    queue.count = 0;
    weights[112] = 1;
    assert(dig::stroke(field, tool, {0, 1}, {0, 1}, queue, counter,
                       [](unsigned, unsigned, unsigned, int, int) {}) == 0);
    assert(queue.count == 1 && soil[224] == 70);

    dig::Debris pool{};
    spectrobes::Random random{0xffff, 0xffff};
    dig::initialize(pool, random);
    auto project = [](dig::Vector3 p) { return dig::Point{p.x, p.y}; };
    pool[0].phase = dig::Phase::settled;
    pool[1].spin = {1, 2, 3};
    pool[1].rotation = {65535, 12, 11};
    dig::launch(pool, {0, 1, 72 * 256}, {1, 0, 0});
    const auto& p = pool[1];
    dig::advance(pool, mask, soil, project);
    assert(p.phase == dig::Phase::airborne && p.position.x == 0 && p.velocity.x == 0);
    assert(p.velocity.z == -102 && p.rotation.x == 0 && p.rotation.z == 13);
    for (int i = 0; i < 8; ++i) dig::advance(pool, mask, soil, project);
    assert(p.phase == dig::Phase::settled && p.velocity.z == 0);
    dig::launch(pool, {52019, 0, 0}, {1, 0, 0});
    dig::advance(pool, mask, soil, project);
    assert(pool[2].phase == dig::Phase::free);

    // A stroke launches at the hit location, then motion uses the same field.
    const int16_t arc[129]{};
    const int16_t pairs[] = {0, 4096};
    dig::Excavation session{field, {entries, 0}, {arc, pairs}};
    session.shadedSinceLaunch = 128;
    session.dig(tool, {10, 1}, {10, 1}, [](dig::Point cell) {
        return dig::Vector3{cell.x, cell.y, 0};
    });
    const auto& chip = session.debris.front();
    assert(chip.position.x == 10 && chip.position.y == 1 && chip.position.z == 71 * 256);
    assert(chip.velocity.x == 819 && chip.velocity.y == 0 && chip.velocity.z == 512);
    session.updateDebris([](dig::Vector3) { return dig::Point{10, 1}; });
    assert(chip.position.z == 73 * 256 && chip.velocity.z == 409);
    assert(session.percentComplete() == dig::progress(mask, soil));
}
#endif
