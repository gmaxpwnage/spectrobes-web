#pragma once

#include <array>
#include <cassert>
#include <cstdint>
#include "../game/battle/team_display.hpp"

namespace team_display_test {
using spectrobes::Bytes;
using spectrobes::battle::TeamDisplay;

inline void testTeamDisplay() {
    // A record with a model, three colours, one clip track and a part that has two models.
    std::array<uint8_t, 200> record{};
    auto put = [](uint8_t* bytes, unsigned at, uint32_t value, unsigned size) {
        for (unsigned i = 0; i < size; ++i) bytes[at + i] = uint8_t(value >> 8 * i);
    };
    put(record.data(), 0, 500, 2);
    for (unsigned color = 0; color < 3; ++color) put(record.data(), 2 + 2 * color, 510 + color, 2);
    put(record.data(), 16, 520, 2);
    put(record.data(), 48, 0xFFFF, 2); // a neutral pose
    put(record.data(), 50, 7, 2);      // no file on track 1: no pose
    put(record.data(), 8, 530, 2);
    put(record.data(), 0x98 + 16 * 2, 0x02100000, 4);
    put(record.data(), 0x98 + 16 * 2 + 12, 0x02100040, 4);
    std::array<uint8_t, 64> part{};
    put(part.data(), 0, 600, 2);
    put(part.data(), 2 + 2 * 1, 611, 2);
    put(part.data(), 22, 620, 2);
    put(part.data(), 54, 3, 2);

    int loads = 0;
    TeamDisplay::Host host{
        [&](uint16_t) { ++loads; return Bytes{record.data(), record.size()}; },
        [&](uint32_t) { return Bytes{part.data(), part.size()}; },
        [](uint16_t species) { return int32_t(species * 16); },
    };

    auto models = TeamDisplay::load(host, 1, 1, 2);
    assert(models[0] && models[0]->model == 500 && models[0]->texture == 511);
    assert(models[0]->clips[0] == 520 && models[0]->poses[0] == -1 && models[0]->poses[1] == 0);
    assert(models[0]->extraClips[0] == 530 && !models[0]->extraPosed);
    assert(models[1] && !models[2] && !models[3] && models[4]);
    assert(models[1]->model == 600 && models[1]->texture == 611 && models[1]->clips[3] == 620);
    assert(models[1]->poses[3] == 3 && models[1]->extraPosed);
    // A colour or part above 2 falls back to 0.
    models = TeamDisplay::load(host, 1, 3, 3);
    assert(models[0]->texture == 510 && !models[1]);

    TeamDisplay display;
    display.open(host);
    assert(display.scale == 104 * 16 && display.animation == TeamDisplay::standing && loads == 3);
    // The list is open: the record's number differs, so the model reloads and turns.
    display.update(host, {7, 42, 2, 2}, 1);
    assert(loads == 4 && display.shown == 42 && display.scale == 7 * 16);
    assert(display.animation == TeamDisplay::turning && display.turn == 100);
    display.update(host, {7, 42, 2, 2}, 8);
    assert(loads == 4 && display.turn == 200);
    // An empty place shows species 101 but neither turns nor changes the animation.
    display.update(host, {0, 0, 0, 0}, 9);
    assert(loads == 5 && display.scale == 101 * 16 && display.turn == 0 && display.animation == TeamDisplay::standing);
    // Closing the list stands the model still.
    display.update(host, {7, 42, 1, 0}, 9);
    display.update(host, {7, 42, 1, 0}, 0x100);
    assert(display.animation == TeamDisplay::standing && display.turn == 100);
}

} // namespace team_display_test

#ifdef REFERENCE_TEST
namespace {
using spectrobes::battle::TeamDisplay;
using RecordFn = const uint8_t* (*)(int);
using PartFn = const uint8_t* (*)(uint32_t);
using SizeFn = int (*)(int);

TeamDisplay::Host teamDisplayHost(RecordFn record, PartFn part, SizeFn size) {
    return {
        [=](uint16_t species) { return spectrobes::Bytes{record(species), 200}; },
        [=](uint32_t address) { return spectrobes::Bytes{part(address), 200}; },
        [=](uint16_t species) { return int32_t(size(species)); },
    };
}

// Sixteen values for each of the five models: present, model, texture, the clip
// files, the poses, the extra clip files and whether the extra bank is posed.
void writeTeamModels(const TeamDisplay& display, int* out) {
    for (const auto& model : display.models) {
        *out++ = model.has_value();
        const TeamDisplay::Model m = model.value_or(TeamDisplay::Model{});
        *out++ = m.model;
        *out++ = m.texture;
        for (auto clip : m.clips) *out++ = clip;
        for (auto pose : m.poses) *out++ = pose;
        for (auto clip : m.extraClips) *out++ = clip;
        *out++ = m.extraPosed;
    }
}
} // namespace

// The five models of 020CECD4 or 020AA518, 80 values as above.
extern "C" void teamModelsLoad(int species, int color, int part, int motion, RecordFn record, PartFn parts, int* out) {
    TeamDisplay display;
    display.models = TeamDisplay::load(teamDisplayHost(record, parts, nullptr), uint16_t(species), unsigned(color),
                                       unsigned(part), unsigned(motion));
    writeTeamModels(display, out);
}

// `state` is shown, animation, turn and scale, and is updated in place. With
// `open` set, the screen opens instead of updating. `out` receives 80 values.
extern "C" void teamDisplayStep(int* state, int open, int species, int number, int color, int part, int flags,
                                RecordFn record, PartFn parts, SizeFn size, int* out) {
    TeamDisplay display;
    display.shown = uint16_t(state[0]);
    display.animation = uint16_t(state[1]);
    display.turn = uint16_t(state[2]);
    display.scale = state[3];
    const auto host = teamDisplayHost(record, parts, size);
    if (open) display.open(host);
    else display.update(host, {uint16_t(species), uint16_t(number), uint8_t(color), uint8_t(part)}, uint16_t(flags));
    state[0] = display.shown, state[1] = display.animation, state[2] = display.turn, state[3] = display.scale;
    writeTeamModels(display, out);
}
#endif
