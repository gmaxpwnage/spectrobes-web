// The models and sprites of the ring menus of the incubator and of the changing Spectrobe (overlay 2).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/incubator/ring_pictures.hpp"
#include "screen_probe.hpp"

namespace ring_pictures_test {
using spectrobes::incubator::RingPictures;

inline void testRingPictures() {
    using P = RingPictures;
    using Change = P::Change;
    assert(P::light({1, 2, 3}, true).place.y == 0x4FF && P::light({}, false).size == 40);
    const auto c = Change::of(Change::grows, Change::Form{5, 1, 2}, 0);
    assert(c.after.species == 105 && c.after.element == 0 && c.shell().model == 178 && Change::attack(c.before) == P::none && Change::attack(c.after) == 25);
    P::Lamps lamps;
    lamps.choose(2, 1);
    lamps.update();
    assert(lamps.doors[2].running && lamps.doors[1].speed < 0 && lamps.closing);
    lamps.doors[1].frame = 1000;
    lamps.update();
    assert(!lamps.closing && !lamps.doors[1].running && lamps.doors[2].running);
}
} // namespace ring_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
void ringShown(int ring, const int* place, int front, int size, int* out) {
    using P = spectrobes::incubator::RingPictures;
    const spectrobes::Vector3 at{place[0], place[1], place[2]};
    const auto put = [&](const P::Shown& s) { *out++ = s.place.x, *out++ = s.place.y, *out++ = s.place.z, *out++ = s.size; };
    if (ring == 0) put(P::light(at, front, size));
    if (ring == 1) put(P::part(at, front, size));
    if (ring == 2) {
        const auto chamber = P::chamber(at, front, size);
        put(chamber), put(P::lamp(chamber, size));
    }
}
// state: eight bytes as at work+0x133CC; clips: running, frame, speed of the doors, then of the shine
void ringLamps(uint8_t* state, int* clips) {
    spectrobes::incubator::RingPictures::Lamps l;
    l.now = state[0], l.before = state[1], l.opens = state[2], l.closes = state[3], l.opening = state[4], l.closing = state[5];
    l.decided = state[6], l.waiting = state[7];
    int* c = clips;
    for (auto* set : {&l.doors, &l.shine}) for (auto& clip : *set) clip = {bool(c[0]), c[1], c[2]}, c += 3;
    l.update();
    c = clips;
    for (auto* set : {&l.doors, &l.shine}) for (auto& clip : *set) c[0] = clip.running, c[1] = clip.frame, c[2] = clip.speed, c += 3;
    state[2] = l.opens, state[3] = l.closes, state[4] = l.opening, state[5] = l.closing, state[6] = l.decided, state[7] = l.waiting;
}
void ringChoose(int entry, int last, uint8_t* state) {
    spectrobes::incubator::RingPictures::Lamps l;
    l.choose(uint8_t(entry), uint8_t(last));
    state[0] = l.now, state[1] = l.before, state[2] = l.opens, state[3] = l.closes, state[4] = l.opening, state[5] = l.closing;
}
int ringModels(int which, int* out) {
    using P = spectrobes::incubator::RingPictures;
    int count = 0;
    const auto put = [&](const P::Model& m) {
        *out++ = m.model, *out++ = m.texture;
        for (int clip : m.clips) *out++ = clip;
        ++count;
    };
    if (which == 0) for (int i = 0; i < 4; ++i) put(P::lightModel(i));
    if (which == 1) put(P::chamberModel), put(P::lampModel);
    if (which >= 2) {
        P::Change c;
        c.kind = P::Change::Kind(which - 2);
        put(c.shell()), put(P::Change::spark);
    }
    return count;
}
int ringFiles(int which, int* out) {
    using P = spectrobes::incubator::RingPictures;
    const auto& files = which == 0 ? P::lightFiles : which == 1 ? P::partFiles : which == 2 ? P::chamberFiles : P::changeFiles;
    int count = 0;
    for (unsigned i = 0; i < files.size(); ++i) if (files[i] != P::none) *out++ = files[i], *out++ = P::slots[i], ++count;
    return count;
}
int ringPlaced(int which, int* out) {
    using P = spectrobes::incubator::RingPictures;
    if (which == 0) return screen_test::copyPlacements(P::lightSprites(), out);
    if (which == 1) return screen_test::copyPlacements(P::chamberSprites(), out);
    if (which == 2) return screen_test::copyPlacements(P::partSprites(), out);
    if (which <= 4) return screen_test::copyPlacements(P::partWindows(which == 4), out);
    P::Change c;
    c.kind = P::Change::Kind(which - 5);
    return screen_test::copyPlacements(c.sprites(), out);
}
int ringPart(uint32_t row, int element, int color, int onRing, const uint8_t* ram, int* out) {
    using P = spectrobes::incubator::RingPictures;
    const auto half = [&](uint32_t at) { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; };
    const auto word = [&](uint32_t at) { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; };
    const auto p = P::partOf(row, element, uint8_t(color), onRing, half, word);
    out[0] = p.model.model, out[1] = p.model.texture, out[2] = p.model.clips[0], out[3] = p.bone;
    return p.row != 0;
}
void ringWearer(int species, int* out) {
    spectrobes::incubator::RingPictures::Wearer w;
    if (species) w.species = uint8_t(species);
    else species = w.species;
    w.find();
    out[0] = w.species, out[1] = w.color, out[2] = w.element;
    for (unsigned i = 0; i < 3; ++i) out[3 + i] = w.numbers[i];
}
void ringChange(int kind, int present, const uint8_t* form, int value, int* out) {
    using C = spectrobes::incubator::RingPictures::Change;
    std::optional<C::Form> who;
    if (present) who = C::Form{form[0], form[1], form[2]};
    const auto c = C::of(C::Kind(kind), who, int8_t(value));
    for (const auto& f : {c.before, c.after}) *out++ = f.species, *out++ = f.color, *out++ = f.element;
    *out++ = C::attack(c.before);
}
}
#endif
