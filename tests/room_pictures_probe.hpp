// The sprites, model files, signs, sounds and camera of the incubator (overlay 2).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/incubator/room_pictures.hpp"

namespace room_pictures_test {
using spectrobes::incubator::RoomPictures;

inline void testRoomPictures() {
    using P = RoomPictures;
    assert(P::mineral(40).model == P::mineral(41).model - 1 && P::mineral(41).model == P::mineral(60).model && P::mineral(61).model == 0x553);
    assert(P::placed(false, false, {true, false}).size() == 18 && P::larger(100) == 130);
    assert(P::feelingChange(7, 5, 2).sound == P::canEvolve && P::feelingChange(3, 2, 2).shown == P::none);
    P::Voices v;
    int played = 0;
    v.ask(P::happier);
    for (int i = 0; i < 20; ++i) v.update([&](int sound) { played += sound == P::happier; });
    assert(played == 1);
    P::View view;
    view.eye = {0x5000, 0x40000, 0x60000}, view.at = {0x5000, 0, 0};
    for (int i = 0; i < 20; ++i) view.home();
    assert(view.at.x == 0 && view.eye.z == 0x60000);
    uint16_t food = 95;
    int16_t waiting = 12;
    assert(!P::pour(food, waiting, 10, 100).done && food == 5);
}
} // namespace room_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
// `kind` is the callback; what it follows is in `values`. Returns whether the sprite stays.
int roomSprite(int kind, uint8_t* bytes, int* values, uint32_t self, const uint16_t* tiles) {
    using P = spectrobes::incubator::RoomPictures;
    P::Sprite s;
    static_assert(sizeof s == 76);
    std::memcpy(&s, bytes, sizeof s);
    bool stays = true;
    switch (kind) {
    case 0: P::overPartner(s, {uint32_t(values[0]), uint16_t(values[1])}, values[2], values[3]); break;
    case 1: P::startFace(s, uint8_t(values[0])); break;
    case 2: P::face(s, uint8_t(values[0]), uint8_t(values[1])); break;
    case 3: P::startFlash(s, unsigned(values[0])); break;
    case 4: stays = P::flash(s); break;
    case 5: P::startChange(s); break;
    case 6: {
        std::array<uint16_t, 20> own;
        std::memcpy(own.data(), tiles, sizeof own);
        auto v = int8_t(values[0]);
        P::change(s, v, self, own);
        values[0] = v;
        break;
    }
    case 7: P::startTrend(s, int16_t(values[0])); break;
    case 8: P::trend(s, int16_t(values[0])); break;
    case 9: P::startSign(s, int8_t(values[0])); break;
    case 10: {
        auto v = int8_t(values[0]);
        stays = P::sign(s, v);
        values[0] = v;
        break;
    }
    }
    std::memcpy(bytes, &s, sizeof s);
    return stays;
}
int roomPlaced(int flags, int* out) {
    using P = spectrobes::incubator::RoomPictures;
    const auto all = P::placed(flags & 1, flags & 2, {bool(flags & 4), bool(flags & 8)});
    for (const auto& p : all) *out++ = int(p.look), *out++ = p.lower, *out++ = p.x, *out++ = p.y, *out++ = p.entry;
    return int(all.size());
}
// kind 0: the room by the light, 1: the signs, 2: a mineral by its number, 3: shadow and pen
int roomModels(int kind, int which, int* out) {
    using P = spectrobes::incubator::RoomPictures;
    int count = 0;
    const auto put = [&](const P::Model& m) {
        *out++ = m.model, *out++ = m.texture;
        for (int clip : m.clips) *out++ = clip;
        ++count;
    };
    if (kind == 0) for (const auto& m : P::room(which)) put(m);
    if (kind == 1) for (const auto& m : P::feelings) put(m);
    if (kind == 2) put(P::mineral(which));
    if (kind == 3) put(P::shadow), put(P::pen);
    return count;
}
void roomPlaces(int which, int* out) {
    using P = spectrobes::incubator::RoomPictures;
    for (const auto& v : {P::mineralPlace(which), P::penPlace(which != 0), P::dropPlace(which)}) *out++ = v.x, *out++ = v.y, *out++ = v.z;
    for (const auto& f : P::backgrounds(which)) *out++ = f[0], *out++ = f[1];
    for (const auto& f : P::maps) *out++ = f[0], *out++ = f[1];
}
void roomPartner(int species, int color, int element, int set, const uint8_t* ram, int* out) {
    using P = spectrobes::incubator::RoomPictures;
    const auto half = [&](uint32_t at) { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; };
    const auto word = [&](uint32_t at) { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; };
    const auto p = P::partner(uint16_t(species), uint8_t(color), unsigned(element), unsigned(set), half, word);
    const auto put = [&](const P::Look& l) {
        *out++ = int(l.row), *out++ = l.model.model, *out++ = l.model.texture;
        for (int clip : l.model.clips) *out++ = clip;
        for (int bone : l.bones) *out++ = bone;
    };
    put(p.body);
    for (const auto& part : p.parts) put(part);
    *out++ = p.shadowSize;
}
int roomFeeling(int before, int now, int mood, int* out) {
    const auto c = spectrobes::incubator::RoomPictures::feelingChange(uint8_t(before), uint8_t(now), uint8_t(mood));
    out[0] = c.hidden, out[1] = c.shown, out[2] = c.sound;
    return c.restarted;
}
// in: place, size, height, depth, bob, breadth, species; view: eye and at, changed by kind 0 (home) and 1 (to the body)
void roomView(int kind, const int* in, int* view, int* out) {
    using P = spectrobes::incubator::RoomPictures;
    const P::Body b{{in[0], in[1], in[2]}, in[3], in[4], in[5], int16_t(in[6])};
    P::View v;
    v.eye = {view[0], view[1], view[2]}, v.at = {view[3], view[4], view[5]};
    const auto sign = P::signPlace(b), ring = P::ringPlace(b, v.eye);
    for (int x : {sign.x, sign.y, sign.z, ring.x, ring.y, ring.z, P::arrowHeight(b)}) *out++ = x;
    if (kind) v.to(b, uint16_t(in[8]), in[7]);
    else v.home();
    view[0] = v.eye.x, view[1] = v.eye.y, view[2] = v.eye.z, view[3] = v.at.x, view[4] = v.at.y, view[5] = v.at.z;
}
// bytes: two records of 20 bytes. Returns the number of sounds, with -1 for the end of the long one.
int roomVoices(uint8_t* bytes, int present, const uint8_t* feelings, int* out) {
    using P = spectrobes::incubator::RoomPictures;
    std::array<P::Voices, 2> all;
    std::memcpy(all.data(), bytes, 40);
    int count = 0;
    for (auto& v : all) v.update([&](int sound) { out[count++] = sound; });
    if (P::Voices::stop(all, {bool(present & 1), bool(present & 2)}, {feelings[0], feelings[1]})) out[count++] = -1;
    std::memcpy(bytes, all.data(), 40);
    return count;
}
int roomPour(int* value, int* waiting, int step, int limit) {
    auto v = uint16_t(*value);
    auto w = int16_t(*waiting);
    const auto p = spectrobes::incubator::RoomPictures::pour(v, w, step, limit);
    *value = v, *waiting = w;
    return p.over | p.done << 7;
}
}
#endif
