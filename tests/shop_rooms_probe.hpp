// The backgrounds, turning wares and models of the shops and the picture book (overlay 3).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/incubator/ring_pictures.hpp"
#include "../game/shop/shop_rooms.hpp"

namespace shop_rooms_test {
using spectrobes::shops::Rooms;

inline void testShopRooms() {
    assert(Rooms::files(Rooms::book).size() == 21 && Rooms::mineral(40).model == 0x52A + 39 && Rooms::mineral(61).texture == 0x4FD + 41);
    assert(Rooms::page(10) == 0 && Rooms::page(31) == 3 && Rooms::item(2).clip == Rooms::none);
    std::array<uint8_t, 20> palettes{};
    palettes[5] = 3;
    int set = 0;
    Rooms::frames(8, palettes, [](int, int) { return 0xF001; }, [&](int line, int column, uint16_t v) {
        if (v == 0x3001) ++set, assert(line >= 6 && line < 12 && column < 6);
    });
    assert(set == 36);
}
} // namespace shop_rooms_test

#ifdef REFERENCE_TEST
namespace shop_rooms_test {
struct Ram {
    const uint8_t* ram;
    uint16_t half(uint32_t at) const { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; }
    uint32_t word(uint32_t at) const { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; }
};
}
extern "C" {
int shopRoomFiles(int room, unsigned* out) {
    using shop_rooms_test::Rooms;
    const auto files = Rooms::files(Rooms::Room(room));
    for (const auto& f : files) *out++ = f.number, *out++ = f.to;
    *out++ = Rooms::blend(Rooms::Room(room)).layers, *out++ = Rooms::blend(Rooms::Room(room)).weights;
    return int(files.size());
}
// what: a mineral, a battle item by row, the player, or a piece of equipment
void shopRoomModel(int what, int number, int look, const uint8_t* ram, int* out) {
    using shop_rooms_test::Rooms;
    const shop_rooms_test::Ram r{ram};
    const auto m = what == 0 ? Rooms::mineral(number) : what == 1 ? Rooms::item(number) : what == 2 ? Rooms::player
        : Rooms::piece(number, look, [&](uint32_t at) { return r.half(at); }, [&](uint32_t at) { return r.word(at); });
    out[0] = m.model, out[1] = m.texture, out[2] = m.clip;
}
void shopRoomFrames(int scroll, const uint8_t* palettes, uint32_t patterns, const uint8_t* ram, uint16_t* layer) {
    std::array<uint8_t, 20> p;
    std::memcpy(p.data(), palettes, 20);
    const shop_rooms_test::Ram r{ram};
    shop_rooms_test::Rooms::frames(scroll, p, [&](int line, int column) { return r.half(r.word(patterns + 4 * uint32_t(line)) + 2 * uint32_t(column)); },
        [&](int line, int column, uint16_t v) { layer[32 * line + column] = v; });
}
void shopRoomStage(int which, int* out) {
    const auto s = shop_rooms_test::Rooms::stage(which);
    for (const auto& p : s.parts) {
        *out++ = p.model;
        for (int clip : p.clips) *out++ = clip;
    }
    *out++ = s.limit, *out++ = s.y, *out++ = s.z;
}
void shopRoomSpectrobe(int row, int height, int* out) {
    using shop_rooms_test::Rooms;
    out[0] = Rooms::place.x, out[1] = Rooms::place.y, out[2] = Rooms::place.z, out[3] = Rooms::size(height), out[4] = Rooms::turned(row);
}
int shopRoomPart(uint32_t row, int element, int color, const uint8_t* ram, int* out) {
    const shop_rooms_test::Ram r{ram};
    const auto p = spectrobes::incubator::RingPictures::partOf(row, element, uint8_t(color), false, [&](uint32_t at) { return r.half(at); },
        [&](uint32_t at) { return r.word(at); });
    out[0] = p.model.model, out[1] = p.model.texture, out[2] = p.model.clips[0], out[3] = p.bone;
    return p.row != 0;
}
}
#endif
