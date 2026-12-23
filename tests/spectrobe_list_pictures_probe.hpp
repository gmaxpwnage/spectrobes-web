// The pictures of the list of Spectrobes and custom parts (overlay 7).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/storage/spectrobe_list_pictures.hpp"
#include "screen_probe.hpp"

namespace spectrobe_list_pictures_test {
using P = spectrobes::SpectrobeListPictures;
struct Record {
    int species, level, health, maximum, attack, defense;
};

inline void testSpectrobeListPictures() {
    assert(P::sprites(P::view).size() == 35 && P::sprites(P::parts).size() == 80);
    assert(P::numbers(Record{100, 1, 2, 3, 4, 5}, 6, 7).size() == 5 && P::numbers(Record{101, 1, 2, 3, 4, 5}, 6, 7).size() == 7);
    std::array<uint16_t, 3> tiles{};
    P::draw({40, 3, P::small, 2, 0}, [&](int column, int, uint16_t v) { tiles[unsigned(column)] = v; });
    assert((tiles == std::array<uint16_t, 3>{0xA00C, 0xA006, 0xA002}));
    assert(P::palette(true, 3) == 14 && P::descriptionTile(1, 2) == 0x260 && P::pagePortrait(3) == 0x13E);
    P::View v;
    v.traits = 3 << 11 | 2 << 7 | 1;
    assert(v.talents() == 3 && v.family() == 2 && v.form() == 0 && v.element() == 1);
}
} // namespace spectrobe_list_pictures_test

#ifdef REFERENCE_TEST
namespace spectrobe_list_pictures_test {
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
// state from work+1256, `text` from work+35936
int listPicture(int kind, uint32_t callback, uint8_t* item, uint8_t* state, const uint8_t* ram, uint8_t* buffers, uint32_t* out, uint8_t* text) {
    using namespace spectrobe_list_pictures_test;
    screen_test::Engine engine{ram, buffers, out};
    const Memory m{ram};
    const auto get = [&](unsigned at) { int32_t v; std::memcpy(&v, state + (at - 1256), 4); return v; };
    const auto set = [&](unsigned at, int32_t v) { std::memcpy(state + (at - 1256), &v, 4); };
    P::View v;
    v.purpose = get(1256), v.step = get(1260), v.pen = get(1264), v.order = get(1268), v.count = get(8440), v.selected = get(8452);
    const unsigned entry = 28 * unsigned(v.selected);
    v.species = get(1272 + entry), v.number = get(1284 + entry), v.partKind = get(1288 + entry);
    for (unsigned i = 0; i < 100; ++i) v.partKinds[i] = uint8_t(get(1288 + 28 * i));
    std::memcpy(v.ratings.data(), text + 6, 4), std::memcpy(&v.traits, text + 14, 2);
    v.bubbleX = get(8456), v.bubbleY = get(8460), v.barAt = get(8464), v.scroll = get(8468), v.limit = get(8472), v.tabDelay = get(8480);
    std::memcpy(&v.yes, text + 72, 1);
    v.pressed = m.half(0x02089BD6) & 4, v.held = m.half(0x02089BD6) & 1, v.shoulder = m.half(0x02089B7A) & 768, v.x = m.half(0x02089BE4), v.y = m.half(0x02089BE6);
    spectrobes::sprites::Sprite s;
    std::memcpy(&s, item, sizeof s);
    const auto word = [&](uint32_t at) { return m.word(at); };
    Events events{engine, v};
    if (kind) P::placeTab(s, v, word);
    else P::update(callback, s, v, word, events);
    std::memcpy(item, &s, sizeof s);
    set(1268, v.order), set(8464, v.barAt), set(8468, v.scroll), set(8480, v.tabDelay);
    return engine.count;
}
int listSprites(int purpose, int* out) {
    const auto all = spectrobe_list_pictures_test::P::sprites(purpose);
    for (const auto& r : all) *out++ = r.lower, *out++ = r.x, *out++ = r.y, *out++ = int(r.look), *out++ = int(r.update), *out++ = int(r.data);
    return int(all.size());
}
void listDraw(int scroll, int selected, const int* elements, const uint8_t* ram, uint16_t* paper, uint16_t* frames, int* out) {
    using namespace spectrobe_list_pictures_test;
    const Memory m{ram};
    spectrobes::list_screen::drawList(P::patterns, scroll, selected, [&](uint32_t at) { return m.word(at); }, [&](uint32_t at) { return m.half(at); },
        [&](int layer, int line, int column, uint16_t v) { (layer == 20 ? paper : frames)[32 * line + column] = v; });
    for (int n = 0; n < 20; ++n) {
        const auto icon = spectrobes::list_screen::icon(scroll, n);
        *out++ = icon.entry, *out++ = icon.tile;
        for (int i = 0; i < 36; ++i) {
            auto& tile = paper[(32 * (icon.line + i / 6) + icon.column + i % 6) % 1024];
            tile = uint16_t((tile & 0xFFF) | P::palette(elements[n] >= 0, elements[n]) << 12);
        }
    }
}
void listPanel(int which, int* out) {
    using P = spectrobe_list_pictures_test::P;
    const P::Panel all[]{P::title, P::question, P::bubbleText, P::partName, P::partOwner, P::bubbleName, P::name, P::species, P::part, P::friendName};
    const auto p = all[which];
    for (int v : {int(p.layer), int(p.tile), int(p.lines), int(p.columns), int(p.paper), int(p.mode), int(p.x), int(p.y), p.size()}) *out++ = v;
}
int listAnswer(int which, int width) { return spectrobes::list_screen::centered(spectrobe_list_pictures_test::P::answers[unsigned(which)], width); }
int listTile(int what, int a, int b) {
    using P = spectrobe_list_pictures_test::P;
    return what == 0 ? P::descriptionTile(a, b) : what == 1 ? P::bubblePortrait(a) : P::pagePortrait(a);
}
void listNumbers(const int* record, int first, int second, uint16_t* map) {
    using namespace spectrobe_list_pictures_test;
    const Record r{record[0], record[1], record[2], record[3], record[4], record[5]};
    for (const auto& n : P::numbers(r, first, second)) P::draw(n, [&](int column, int line, uint16_t v) { map[32 * line + column] = v; });
}
int listFiles(int which, int* out) {
    using P = spectrobe_list_pictures_test::P;
    int count = 0;
    if (which < 2) for (int v : P::pageFiles(which)) *out++ = v, ++count;
    if (which == 2) for (const auto& f : P::partFiles) *out++ = f.number, *out++ = f.slot, ++count;
    if (which == 3) for (const auto& f : P::sharedFiles) *out++ = f.number, *out++ = f.slot, ++count;
    if (which == 4) *out++ = P::marksFile, *out++ = P::marksTile;
    return count;
}
int listModels(int purpose, uint32_t row, int part, const uint8_t* ram, int* out) {
    using namespace spectrobe_list_pictures_test;
    const Memory m{ram};
    const auto all = P::models(purpose, row, part, [&](uint32_t at) { return m.word(at); });
    for (const auto& model : all) *out++ = int(model.row), *out++ = int(model.bones), *out++ = model.y;
    return int(all.size());
}
}
#endif
