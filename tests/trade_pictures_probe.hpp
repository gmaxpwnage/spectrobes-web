// The pictures of the trade offers (overlay 7).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/wireless/trade_pictures.hpp"
#include "screen_probe.hpp"

namespace trade_pictures_test {
using P = spectrobes::TradePictures;
using Category = P::Category;
struct Record { int level, health, maximum, attack, defense, species; };

inline void testTradePictures() {
    assert(P::portrait(P::own, 0) == 0x2C && P::portrait(P::other, 3) == 0x30);
    std::array<uint16_t, 32> line{};
    P::draw({40, 3, 0x20A, 5, 0}, [&](int column, int, uint16_t v) { line[unsigned(column)] = v; });
    assert(line[3] == 0x20A && line[4] == 0x20E && line[5] == 0x20A);
    assert(P::title(Category::fossils) == 0x443 && P::received(Category::parts) == 0x478);
    assert(P::palette(Category::spectrobes, 7, 2) == 13 && P::palette(Category::parts, 0, 2) == 15 && P::palette(Category::fossils, 7, 2) == 12);
    // Once the exchange is done, the received offer stands on the left and the other one is gone.
    const auto word = [](uint32_t) { return 0u; };
    struct Events { void sound(int) {} void turned() {} void scrolled() {} } events;
    P::View v;
    v.phase = P::Phase::returned;
    spectrobes::sprites::Sprite s;
    P::update(0x020B7B8C, s, v, word, events);
    assert(s.flags == 1);
    s = {}, s.data = P::other;
    P::update(0x020B7B8C, s, v, word, events);
    assert(!s.flags && s.x == 48 << 16);
}
} // namespace trade_pictures_test

#ifdef REFERENCE_TEST
namespace trade_pictures_test {
struct Events {
    screen_test::Engine& e;
    const P::View& v;
    void scrolled() { e.log(50, uint16_t(v.scroll - 38)); }
    void turned() { e.log(51, v.order); }
    void sound(int s) { e.log(16, 1, s); }
};
struct Memory {
    const uint8_t* ram;
    template <class T> T get(uint32_t at) const { T v; std::memcpy(&v, ram + (at - 0x02000000), sizeof v); return v; }
};
inline int panel(const spectrobes::list_screen::Panel& p, int* out) {
    int* const first = out;
    for (int v : {int(p.layer), int(p.tile), int(p.lines), int(p.columns), int(p.paper), int(p.mode), int(p.x), int(p.y)}) *out++ = v;
    return int(out - first);
}
}
extern "C" {
// `state` is the work, `scene` from +1560
int tradePicture(int kind, uint32_t callback, uint8_t* item, uint8_t* state, const uint8_t* ram, uint8_t* buffers, uint32_t* out) {
    using namespace trade_pictures_test;
    screen_test::Engine engine{ram, buffers, out};
    const Memory m{ram};
    constexpr uint32_t scene = 0x02200000, save = 0x02230000, own = 0x020E9BA0;
    const auto get = [&](unsigned at) { int32_t v; std::memcpy(&v, state + at, 4); return v; };
    const auto half = [&](unsigned at) { uint16_t v; std::memcpy(&v, state + at, 2); return v; };
    const auto set = [&](unsigned at, int32_t v) { std::memcpy(state + at, &v, 4); };
    P::View v;
    v.open = m.get<uint32_t>(scene + 1560), v.step = m.get<int>(scene + 1580), v.yes = m.get<int>(scene + 4980);
    v.category = Category(m.get<int>(save + 6936));
    v.phase = P::Phase(get(0)), v.pen = P::Pen(get(4)), v.order = get(8), v.count = get(9604), v.selected = get(9616);
    const unsigned at = 2436 + 28 * unsigned(v.selected);
    v.entry.species = get(at), v.entry.quantity = get(at + 12), v.entry.quality = get(at + 16), v.entry.rank = get(at + 20);
    for (unsigned i = 0; i < 256; ++i) v.ranks[i] = uint8_t(get(2456 + 28 * i));
    std::memcpy(v.ratings.data(), state + 38834, 4), v.traits = half(38842);
    v.bubbleX = get(9620), v.bubbleY = get(9624), v.barAt = get(9628), v.scroll = get(9632), v.limit = get(9636), v.tabDelay = get(9640);
    const uint32_t offers[]{own, save + 0x1B20};
    for (unsigned i = 0; i < 2; ++i)
        v.offers[i] = {m.get<int>(scene + (i ? 4884 : 4872)) != 0, half(i ? 39178 : 39010) & 7, m.get<uint8_t>(offers[i] + 2), (m.get<uint8_t>(offers[i] + 3) & 1) != 0};
    v.signal = m.get<int>(0x02290000);
    v.pressed = m.get<uint16_t>(0x02089BD6) & 4, v.held = m.get<uint16_t>(0x02089BD6) & 1, v.shoulder = m.get<uint16_t>(0x02089B7A) & 768;
    v.x = m.get<uint16_t>(0x02089BE4), v.y = m.get<uint16_t>(0x02089BE6);
    spectrobes::sprites::Sprite s;
    std::memcpy(&s, item, sizeof s);
    const auto word = [&](uint32_t a) { return m.get<uint32_t>(a); };
    Events events{engine, v};
    if (kind) P::placeTab(s, v, word);
    else P::update(callback, s, v, word, events);
    std::memcpy(item, &s, sizeof s);
    set(8, v.order), set(9628, v.barAt), set(9632, v.scroll), set(9640, v.tabDelay);
    return engine.count;
}
int tradeSprites(int category, int bar, int* out) {
    const auto all = trade_pictures_test::P::sprites(trade_pictures_test::Category(category), bar);
    for (const auto& r : all) *out++ = r.lower, *out++ = r.x, *out++ = r.y, *out++ = int(r.look), *out++ = int(r.update), *out++ = int(r.data), *out++ = int(r.setup);
    return int(all.size());
}
int tradeFiles(int which, int category, int flag, int* out) {
    using namespace trade_pictures_test;
    const auto all = which == 0 ? P::offerFiles(Category(category)) : which == 1 ? P::listFiles(Category(category), flag) : P::pageFiles(Category(category), flag);
    for (const auto& f : all) *out++ = f.number, *out++ = int(f.to), *out++ = f.layer, *out++ = f.tile;
    return int(all.size());
}
void tradePanel(int which, int side, int* out) {
    using namespace trade_pictures_test;
    using List = spectrobes::SpectrobeListPictures;
    const auto offer = P::offerTexts(side);
    const auto part = P::partTexts(side);
    const P::Panel all[]{P::titlePanel, P::message, offer[0], offer[1], offer[2], part[0], part[1], P::fossilName, List::bubbleText, List::partName, List::partOwner,
        List::bubbleName, List::name, List::species, List::part, List::friendName};
    panel(all[which], out);
}
int tradeMessage(int which, int category) {
    using namespace trade_pictures_test;
    return which == 0 ? P::title(Category(category)) : which == 1 ? P::received(Category(category)) : P::question;
}
int tradeModels(int category, uint32_t row, int part, const uint8_t* ram, int* out) {
    const trade_pictures_test::Memory m{ram};
    const auto all = spectrobes::SpectrobeListPictures::models(category == 1 ? 2 : 0, row, part, [&](uint32_t at) { return m.get<uint32_t>(at); });
    for (const auto& model : all) *out++ = int(model.row), *out++ = int(model.bones), *out++ = model.y;
    return int(all.size());
}
void tradeFossil(int id, int* out) { const auto m = trade_pictures_test::P::fossilModel(id); out[0] = m.model, out[1] = m.texture, out[2] = m.scale; }
uint32_t tradeWindow(int language) { return trade_pictures_test::P::windowLook(language); }
int tradePortrait(int which, int side, int strip) {
    using namespace trade_pictures_test;
    using List = spectrobes::SpectrobeListPictures;
    return which == 0 ? P::portrait(side, strip) : which == 1 ? List::bubblePortrait(strip) : which == 2 ? List::pagePortrait(strip) : P::portraitPalette(side);
}
void tradeNumbers(const int* record, int side, int moved, int first, int second, uint16_t* map) {
    using namespace trade_pictures_test;
    const Record r{record[1], record[2], record[3], record[4], record[5], record[0]};
    const auto put = [&](int column, int line, uint16_t v) { map[32 * line + column] = v; };
    for (const auto& n : side < 2 ? P::offerNumbers(r, side, moved) : P::pageNumbers(r, first, second)) P::draw(n, put);
}
void tradeListPicture(int category, int scroll, int selected, int count, const int* entries, const uint8_t* ram, uint16_t* paper, uint16_t* frames, int* out) {
    const trade_pictures_test::Memory m{ram};
    using P = spectrobes::TradePictures;
    spectrobes::list_screen::drawList(P::patterns, scroll, selected, [&](uint32_t at) { return m.get<uint32_t>(at); }, [&](uint32_t at) { return m.get<uint16_t>(at); },
        [&](int layer, int line, int column, uint16_t v) { (layer == 20 ? paper : frames)[32 * line + column] = v; });
    for (int n = 0; n < 20; ++n) {
        const auto icon = spectrobes::list_screen::icon(scroll, n);
        const bool inside = icon.entry < count;
        const int id = inside ? entries[2 * icon.entry] : 0, element = inside ? entries[2 * icon.entry + 1] : 0;
        *out++ = P::blank(icon.entry, selected) ? -1 : id, *out++ = icon.tile;
        for (int i = 0; i < 36; ++i) {
            auto& tile = paper[(32 * (icon.line + i / 6) + icon.column + i % 6) % 1024];
            tile = uint16_t((tile & 0xFFF) | P::palette(spectrobes::TradeList::Category(category), id, element) << 12);
        }
    }
}
}
#endif
