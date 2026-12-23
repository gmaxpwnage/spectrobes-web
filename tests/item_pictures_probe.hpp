// The pictures of the screen with the player's belongings (overlay 7).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/items/item_pictures.hpp"
#include "screen_probe.hpp"

namespace item_pictures_test {
using spectrobes::ItemPictures;

inline void testItemPictures() {
    using P = ItemPictures;
    assert(P::sprites(P::items, 0).size() == 85 && P::sprites(P::minerals, 0).size() == 53);
    assert((P::health(0) == std::array<uint16_t, 3>{0, 0, 0x5173}) && (P::health(45) == std::array<uint16_t, 3>{0, 0x5177, 0x5178}));
    assert((P::trait(-12) == std::vector<uint16_t>{0, 12, 2, 3}) && P::trait(0x7FFF).size() == 3);
    assert(P::question.size() == 4992 && P::palette(P::fossils, 12, 12, 0) == 11 && P::palette(P::fossils, 11, 12, 0) == 10);
    assert(P::model(P::fossils, 0).model == 0x475 && P::model(P::items, 47).clip == spectrobes::shops::Rooms::none);
    P::View v;
    v.pen = P::upHeld, v.scroll = 100, v.pressed = true;
    struct Events { int moved = 0, turns = 0; void scrolled() { ++moved; } void turned() { ++turns; } void sound(int) {} } events;
    spectrobes::sprites::Sprite s;
    s.active = 0x020E2BA4;
    P::update(0x02097248, s, v, [](uint32_t) { return 5u; }, events);
    assert(v.scroll == 96 && events.moved == 1 && s.active == 0x020E2E14 && s.bytes27[0] == 19);
}
} // namespace item_pictures_test

#ifdef REFERENCE_TEST
namespace item_pictures_test {
struct Memory {
    const uint8_t* ram;
    uint32_t word(uint32_t at) const { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; }
    uint16_t half(uint32_t at) const { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; }
};
struct Events {
    screen_test::Engine& e;
    const ItemPictures::View& v;
    void scrolled() { e.log(50, uint16_t(v.scroll - 38)); }
    void turned() { e.log(51), scrolled(); }
    void sound(int s) { e.log(16, 1, s); }
};
}
extern "C" {
// state from work+1256 and more from work+32456
int itemPicture(int kind, uint32_t callback, uint8_t* item, uint8_t* state, const uint8_t* ram, uint8_t* buffers, uint32_t* out, uint8_t* more) {
    using P = spectrobes::ItemPictures;
    screen_test::Engine engine{ram, buffers, out};
    const item_pictures_test::Memory m{ram};
    const auto get = [&](unsigned at) { int32_t v; std::memcpy(&v, (at < 32456 ? state + (at - 1256) : more + (at - 32456)), 4); return v; };
    const auto set = [&](unsigned at, int32_t v) { std::memcpy((at < 32456 ? state + (at - 1256) : more + (at - 32456)), &v, 4); };
    P::View v;
    v.list = get(1256), v.step = get(1260), v.pen = get(1264), v.fossilCount = get(1268), v.selected = get(2856);
    v.count = get(1276 + 16 * unsigned(v.selected)), v.quality = get(1280 + 16 * unsigned(v.selected)), v.customPart = get(1284 + 16 * unsigned(v.selected));
    v.bubbleX = get(2860), v.bubbleY = get(2864), v.barAt = get(2868), v.scroll = get(2872), v.tab = get(2876), v.tabDelay = get(2880);
    v.leavesField = get(32484) >> 7 & 1, v.heals = get(32484) >> 5 & 1, v.yes = get(32728);
    const uint32_t save = m.word(0x02089AF4);
    v.team[0] = {true, m.half(save + 5628), m.half(save + 5630)};
    for (unsigned i = 0; i < 8; ++i) {
        const uint32_t record = uint32_t(get(32600 + 4 * i));
        if (i && record) v.team[i] = {true, m.half(record + 2), m.half(record + 4)};
        v.sparkle[i] = get(32696 + 4 * i), v.healed[i] = {get(32632 + 8 * i), get(32636 + 8 * i)};
    }
    for (unsigned i = 0; i < 99; ++i) v.parts[i] = get(1284 + 16 * i);
    v.pressed = m.half(0x02089BD6) & 4, v.x = m.half(0x02089BE4), v.y = m.half(0x02089BE6);
    spectrobes::sprites::Sprite s;
    std::memcpy(&s, item, sizeof s);
    const auto word = [&](uint32_t at) { return m.word(at); };
    item_pictures_test::Events events{engine, v};
    if (kind) P::placeTab(s, v, word);
    else P::update(callback, s, v, word, events);
    std::memcpy(item, &s, sizeof s);
    set(1256, v.list), set(2868, v.barAt), set(2872, v.scroll), set(2876, v.tab), set(2880, v.tabDelay);
    for (unsigned i = 0; i < 8; ++i) set(32696 + 4 * i, v.sparkle[i]), set(32632 + 8 * i, v.healed[i].frames);
    return engine.count;
}
int itemSprites(int list, int barAt, int* out) {
    const auto all = spectrobes::ItemPictures::sprites(list, barAt);
    for (const auto& r : all) *out++ = r.lower, *out++ = r.x, *out++ = r.y, *out++ = int(r.look), *out++ = int(r.update), *out++ = int(r.data);
    return int(all.size());
}
void itemList(int list, int scroll, int selected, int fossils, const int* kinds, const uint8_t* ram, uint16_t* paper, uint16_t* frames, int* out) {
    using P = spectrobes::ItemPictures;
    const item_pictures_test::Memory m{ram};
    spectrobes::list_screen::drawList(P::patterns, scroll, selected, [&](uint32_t at) { return m.word(at); }, [&](uint32_t at) { return m.half(at); },
        [&](int layer, int line, int column, uint16_t v) { (layer == 20 ? paper : frames)[32 * line + column] = v; });
    for (int n = 0; n < 20; ++n) {
        const auto icon = spectrobes::list_screen::icon(scroll, n);
        *out++ = icon.entry, *out++ = icon.tile;
        for (int i = 0; i < 36; ++i) {
            auto& tile = paper[(32 * (icon.line + i / 6) + icon.column + i % 6) % 1024];
            tile = uint16_t((tile & 0xFFF) | P::palette(list, icon.entry, fossils, kinds[n]) << 12);
        }
    }
}
void itemNumbers(int value, uint16_t* health, uint16_t* trait) {
    using P = spectrobes::ItemPictures;
    const auto h = P::health(value < 0 ? 0 : value);
    std::copy(h.begin(), h.end(), health);
    const auto t = P::trait(value);
    std::copy(t.rbegin(), t.rend(), trait);
}
void itemCard(int member, int present, int health, int element, int* out) {
    spectrobes::ItemPictures::View::Member m{present != 0, uint16_t(health), 1};
    const auto c = spectrobes::ItemPictures::card(member, m, element);
    out[0] = c.column, out[1] = c.line, out[2] = c.portrait, out[3] = c.name, out[4] = c.palette;
}
void itemPanel(int which, int* out) {
    using P = spectrobes::ItemPictures;
    const P::Panel p = which == 0 ? P::title : which == 1 ? P::question : which == 2 ? P::description : which == 3 ? P::name : P::bubble;
    for (int v : {int(p.layer), int(p.tile), int(p.lines), int(p.columns), int(p.paper), int(p.mode), int(p.x), int(p.y), p.size()}) *out++ = v;
}
int itemAnswer(int which, int width) { return spectrobes::list_screen::centered(spectrobes::ItemPictures::answers[unsigned(which)], width); }
void itemFiles(int list, int* out) {
    using P = spectrobes::ItemPictures;
    for (int v : P::files[unsigned(list)]) *out++ = v;
    for (int v : P::lowerFiles(list)) *out++ = v;
    for (const auto& f : P::sharedFiles) *out++ = f.number, *out++ = f.slot;
}
void itemModel(int list, int id, int* out) {
    const auto m = spectrobes::ItemPictures::model(list, id);
    out[0] = m.model, out[1] = m.texture, out[2] = m.clip;
}
void itemWorn(int kind, int look, const uint8_t* ram, int* out) {
    const item_pictures_test::Memory m{ram};
    const auto w = spectrobes::ItemPictures::worn(kind, look, [&](uint32_t at) { return m.half(at); }, [&](uint32_t at) { return m.word(at); });
    out[0] = w.model.model, out[1] = w.model.texture;
    for (unsigned i = 0; i < 4; ++i) out[2 + i] = m.half(w.clips + 2 * i), out[6 + i] = int16_t(m.half(w.bones + 2 * i));
}
}
#endif
