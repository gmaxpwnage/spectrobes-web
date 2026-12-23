#pragma once

#include <cassert>
#include <cstring>
#include "../game/planets/planet_text.hpp"
#include "../game/planets/planet_labels.hpp"

namespace planet_text_test {
using spectrobes::planet::PlanetText;
using spectrobes::planet::Screen;

inline void testPlanetText() {
    assert(!spectrobes::planet::Labels::load({}));
    Screen screen;
    PlanetText::Host host;
    PlanetText text{screen, host};
    Screen::Host h;
    text.bind(h);
    host.sprites.read = [](uint32_t a) { return a; };
    screen.row = 4;
    screen.previousRow = 2;
    screen.sprites[7].x = -1;
    screen.sprites[7].y = 0x01234567;
    text.nameBuffer = 10;
    host.clear = [](uint32_t a, unsigned n) { assert(a == 10 && n == 384); };
    host.draw = [](uint32_t, uint32_t, PlanetText::Layout l) { assert(l.width == 96 && l.height == 8); };
    host.copy = [](uint32_t, unsigned offset, unsigned n) { assert(offset == 0x1100 && n == 384); };
    h.showName();
    assert(screen.sprites[10].x == -65536 && screen.sprites[10].y == 0x01230000);
    assert(text.records[7].active == PlanetText::marker(4, true));
    assert(text.records[5].active == PlanetText::marker(2, false));
    h.placesText();
    for (unsigned i = 0; i < 7; ++i) assert(text.records[3 + i].active == PlanetText::marker(i, false));
}
} // namespace planet_text_test

#ifdef REFERENCE_TEST
extern "C" bool planetPanels(const uint8_t* index, const uint8_t* pack, unsigned size,
                             const uint8_t* localizedIndex, const uint8_t* localized, unsigned length,
                             unsigned ink, unsigned spacing, uint8_t* dst) {
    using namespace planet_text_test;
    auto resources = spectrobes::font::Resources::load({{index, 0x7c3*4}, {pack, size}});
    if (!resources) return false;
    auto renderer = resources->renderer();
    renderer.ink = uint8_t(ink);
    renderer.spacing[0] = uint16_t(spacing);
    auto labels = spectrobes::planet::Labels::load({{localizedIndex, 0x7cb*4}, {localized, length}});
    if (!labels) return false;
    Screen screen;
    PlanetText::Host host;
    PlanetText text{screen, host};
    labels->bind(text, host, renderer);
    host.sprites.read = [](uint32_t a) { return a; };
    auto upload = [&](uint32_t id, unsigned, unsigned n) {
        std::memcpy(dst, labels->buffer(id), n);
        dst += n;
    };
    host.panel = upload;
    host.copy = upload;
    text.showQuestion();
    text.closeText();
    for (screen.row = 0; screen.row < 7; ++screen.row) {
        text.showName();
        text.resetText();
        text.enterText();
        for (screen.chosen = 0; screen.chosen < 3; ++screen.chosen)
            if (text.rows[screen.row].places[screen.chosen] >= 0) text.openQuestion();
    }
    return true;
}

extern "C" int planetTextRun(unsigned op, uint32_t* args, uint8_t* records, uint32_t* templates, uint32_t* out) {
    using namespace planet_text_test;
    Screen screen;
    PlanetText::Host host;
    PlanetText text{screen, host};
    screen.row = uint16_t(args[0]);
    screen.previousRow = uint16_t(args[1]);
    screen.chosen = uint16_t(args[2]);
    text.panelFlags = args[3];
    text.mapFlags = args[4];
    auto& row = text.rows[screen.row];
    row.offset = uint16_t(args[5]);
    row.length = uint16_t(args[6]);
    for (unsigned i = 0; i < 3; ++i) row.places[i] = int8_t(args[7 + i]);
    row.name = args[10] + 22;
    text.nameBuffer = args[11];
    static_assert(sizeof(spectrobes::sprites::Sprite) == 76);
    std::memcpy(text.records.data(), records, 20 * 76);
    for (unsigned i = 0; i < 20; ++i) {
        auto& s = text.records[i];
        screen.sprites[i] = {s.x, s.y, s.flags};
    }
    int n = 0;
    auto log = [&](auto... values) { ((out[n++] = uint32_t(values)), ...); };
    unsigned handle = args[12], measure = 0;
    auto next = [&] { handle += 256; return handle; };
    host.sprites.read = [&](uint32_t a) { return templates[(a - 0x020D4A00) / 4]; };
    host.allocate = [&](unsigned size) { log(1, size); return next(); };
    host.message = [&](unsigned id) { log(2, id); return next(); };
    host.release = [&](uint32_t a) { log(3, a); };
    host.clear = [&](uint32_t a, unsigned size) { log(4, a, size); };
    host.measure = [&](uint32_t a) { log(5, a); return args[13 + measure++]; };
    host.draw = [&](uint32_t a, uint32_t b, PlanetText::Layout l) {
        log(6, a, b, l.font, l.columns, l.rows, l.x, l.y, l.width, l.height);
    };
    host.panel = [&](uint32_t a, bool lower, unsigned size) { log(7, a, lower, size); };
    host.copy = [&](uint32_t a, unsigned offset, unsigned size) { log(8, a, offset, size); };
    host.place = [&](uint16_t id) { log(9, id); return next(); };
    host.half = [&](uint32_t a) { return uint16_t(args[16 + ((a & 255) - 22) / 2]); };
    host.description = [&](uint16_t a, uint16_t b) { log(10, a, b); return next(); };
    host.resource = [&](unsigned id, unsigned count) { log(11, id, count); };
    Screen::Host h;
    text.bind(h);
    const std::function<void()> actions[] = {h.showQuestion, h.openQuestion, h.enterText, h.closePlaces,
        h.closeText, h.showPlanets, h.resetText, h.placesText, h.hideName, h.showName};
    actions[op]();
    args[3] = text.panelFlags;
    args[4] = text.mapFlags;
    std::memcpy(records, text.records.data(), 20 * 76);
    return n;
}
#endif
