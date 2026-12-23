// The pictures of the equipment screen (overlay 7).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/items/equipment_pictures.hpp"
#include "screen_probe.hpp"

namespace equipment_pictures_test {
using P = spectrobes::EquipmentPictures;

inline void testEquipmentPictures() {
    assert(P::sprites(false, false).size() == 26 && P::sprites(true, true).size() == 29);
    assert((P::small(-40) == std::array<uint16_t, 4>{1, 5, 12, 0}) && (P::small(0) == std::array<uint16_t, 4>{1, 0, 0, 0}));
    const auto missing = P::shown(P::firstWeapon, {5, 0, 7, 9}, 0);
    assert(missing.body == 9 && missing.held == 5);
    assert(P::shown(P::armor, {5, 6, 7, 9}, 40).body == 40 && P::shown(P::item, {5, 6, 7, 9}, 50).battleItem);
    std::array<uint16_t, 4> tiles{};
    P::draw(P::bonus(P::guard, 12), [&](int column, int line, uint16_t v) { assert(line == 5), tiles[unsigned(column - 8)] = v; });
    assert((tiles == std::array<uint16_t, 4>{0xA3C7, 0xA3BF, 0xA3B6, 0xA3B7}));
}
} // namespace equipment_pictures_test

#ifdef REFERENCE_TEST
namespace equipment_pictures_test {
struct Events {
    screen_test::Engine& e;
    const P::View& v;
    void scrolled() { e.log(50, uint16_t(v.scroll - 38)); }
    void turned() { e.log(51); }
    void sound(int s) { e.log(16, 1, s); }
};
struct Memory {
    const uint8_t* ram;
    uint32_t word(uint32_t at) const { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; }
    uint16_t half(uint32_t at) const { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; }
};
}
extern "C" {
// state from work+1256
int equipmentPicture(int kind, uint32_t callback, uint8_t* item, uint8_t* state, const uint8_t* ram, uint8_t* buffers, uint32_t* out, uint8_t* signal) {
    using namespace equipment_pictures_test;
    screen_test::Engine engine{ram, buffers, out};
    const Memory m{ram};
    const auto get = [&](unsigned at) { int32_t v; std::memcpy(&v, state + (at - 1256), 4); return v; };
    const auto set = [&](unsigned at, int32_t v) { std::memcpy(state + (at - 1256), &v, 4); };
    P::View v;
    v.slot = get(1260), v.step = get(1264), v.pen = get(1268), v.worn = get(1408), v.ultimates = get(1412), v.selected = get(1416);
    if (v.selected >= 0) v.count = get(1276 + 8 * unsigned(v.selected));
    v.bubbleX = get(1420), v.bubbleY = get(1424), v.barAt = get(1428), v.scroll = get(1432), v.tab = get(1436), v.tabDelay = get(1440), v.changed = get(1444);
    v.moved = get(1448), v.limit = P::limit(v.slot), v.signal = signal[0];
    v.pressed = m.half(0x02089BD6) & 4, v.x = m.half(0x02089BE4), v.y = m.half(0x02089BE6);
    spectrobes::sprites::Sprite s;
    std::memcpy(&s, item, sizeof s);
    const auto word = [&](uint32_t at) { return m.word(at); };
    Events events{engine, v};
    if (kind) P::placeTab(s, v, word);
    else P::update(callback, s, v, word, events);
    std::memcpy(item, &s, sizeof s);
    set(1260, v.slot), set(1428, v.barAt), set(1432, v.scroll), set(1436, v.tab), set(1440, v.tabDelay), set(1444, v.changed), set(1448, v.moved);
    return engine.count;
}
int equipmentSprites(int connected, int ultimates, int* out) {
    const auto all = equipment_pictures_test::P::sprites(connected, ultimates);
    for (const auto& r : all) *out++ = r.lower, *out++ = r.x, *out++ = r.y, *out++ = int(r.look), *out++ = int(r.update), *out++ = int(r.data);
    return int(all.size());
}
void equipmentDraw(int scroll, int selected, const int* kinds, const uint8_t* ram, uint16_t* paper, uint16_t* frames, int* out) {
    using namespace equipment_pictures_test;
    const Memory m{ram};
    spectrobes::list_screen::drawList(P::patterns, scroll, selected, [&](uint32_t at) { return m.word(at); }, [&](uint32_t at) { return m.half(at); },
        [&](int layer, int line, int column, uint16_t v) { (layer == 20 ? paper : frames)[32 * line + column] = v; });
    for (int n = 0; n < 20; ++n) {
        const auto icon = spectrobes::list_screen::icon(scroll, n);
        *out++ = icon.entry, *out++ = icon.tile;
        for (int i = 0; i < 36; ++i) {
            auto& tile = paper[(32 * (icon.line + i / 6) + icon.column + i % 6) % 1024];
            tile = uint16_t((tile & 0xFFF) | P::palette(kinds[n]) << 12);
        }
    }
}
void equipmentTabs(int front, int ultimates, const uint8_t* ram, uint16_t* map) {
    using namespace equipment_pictures_test;
    const Memory m{ram};
    P::drawTabs(front, ultimates, [&](uint32_t at) { return m.word(at); }, [&](uint32_t at) { return m.half(at); },
        [&](int line, int column, uint16_t v) { map[32 * line + column] = v; });
}
void equipmentPanel(int which, int* out) {
    using P = equipment_pictures_test::P;
    const P::Panel all[]{P::title, P::description, P::bubbleName, P::name};
    const auto p = which < 4 ? all[which] : P::wornName(which - 4);
    for (int v : {int(p.layer), int(p.tile), int(p.lines), int(p.columns), int(p.paper), int(p.mode), int(p.x), int(p.y), p.size()}) *out++ = v;
}
int equipmentTile(int what, int strip) {
    using P = equipment_pictures_test::P;
    return what == 0 ? P::bubblePicture(strip) : what == 1 ? P::itemTile : what == 2 ? P::ultimateTile : P::moreTiles;
}
int equipmentFiles(int which, int* out) {
    using P = equipment_pictures_test::P;
    if (which < 2) return int(std::copy_n(P::pageFiles(which).begin(), 7, out) - out);
    for (const auto& f : P::sharedFiles) *out++ = f.number, *out++ = f.slot;
    return int(P::sharedFiles.size());
}
void equipmentClear(int layer, uint16_t* map) {
    for (const auto& b : equipment_pictures_test::P::cleared)
        if (b.layer == layer) for (int y = 0; y < b.lines; ++y) std::fill_n(map + 32 * (b.line + y) + b.column, b.columns, uint16_t(0));
}
void equipmentCover(int layer, uint16_t* map) {
    for (const auto& b : equipment_pictures_test::P::withoutUltimate)
        if (b.layer == layer) for (int y = 0; y < b.lines; ++y) std::copy_n(map + 32 * (b.line + y) + b.column, b.columns, map + 32 * (b.toLine + y) + b.toColumn);
}
void equipmentSmall(int value, uint16_t* out) {
    for (const uint16_t v : equipment_pictures_test::P::small(value)) *out++ = v;
}
// `bonus` has a number for each slot, or a negative one if the slot is empty.
void equipmentNumbers(const int* bonus, int ultimates, const int* total, uint16_t* map) {
    using P = equipment_pictures_test::P;
    const auto put = [&](int column, int line, uint16_t v) { map[32 * line + column] = v; };
    for (int slot = 0; slot < 6; ++slot) {
        if (bonus[slot] >= 0) { if (slot <= P::armor) P::draw(P::bonus(slot, bonus[slot]), put); }
        else for (const auto& d : P::empty(slot, ultimates)) P::draw(d, put);
    }
    for (const auto& n : P::totals(total[0], total[1], total[2], total[3], total[4])) P::draw(n, put);
}
void equipmentShown(int slot, const uint8_t* gear, int selected, int* out) {
    using P = equipment_pictures_test::P;
    const auto s = P::shown(slot, {gear[0], gear[1], gear[2], gear[3]}, selected);
    for (int v : {s.body, s.held, int(s.battleItem), P::modelY(s)}) *out++ = v;
}
void wornModel(const uint8_t* row, int* out) {
    const auto m = spectrobes::EquipmentModel::fromItem({row, 80});
    *out++ = m.model, *out++ = m.texture;
    for (unsigned i = 0; i < 4; ++i) *out++ = m.tracks[i], *out++ = m.start[i];
}
}
#endif
