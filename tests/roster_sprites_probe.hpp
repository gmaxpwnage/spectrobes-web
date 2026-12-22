// The sprites and windows of Seq_TeamSel (overlay 8).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/battle/roster_sprites.hpp"

namespace roster_sprites_test {
using namespace spectrobes::team_list;
using spectrobes::sprites::Sprite;
using spectrobes::sprites::Window;

inline void testRosterSprites() {
    Roster r;
    Records pool(40);
    for (unsigned i = 0; i < r.entries.size(); ++i) r.entries[i] = i;
    RosterHost host;
    RosterInput input;
    std::vector<unsigned> sounds;
    host.page.sound = [&](unsigned sound) { sounds.push_back(sound); };
    host.page.icon = [](uint32_t, uint16_t, uint16_t, uint32_t) {};
    host.hover = [](int16_t, int16_t) { return false; };
    unsigned drops = 0;
    host.drop = [&] { ++drops; };

    // The four rows of cells take turns as the list scrolls.
    r.scroll = 48 * 3;
    assert(roster::cellOf(r, 0) == 24 && roster::cellOf(r, 5) == 9);
    r.scroll = 0;
    assert(roster::barAt(0) == 78 && roster::barAt(2388) == 166);
    assert(roster::levelPicture(107)[3] == 0x887B && roster::levelPicture(107)[9] == 0x889C);

    // The pen lifts the Spectrobe of place 2 and drops it on place 4.
    Sprite dragged;
    dragged.buffer = 77;
    input.pen = {4, 90, 40};
    assert(runRosterSprite(0x0209D498, dragged, r, pool, input, host));
    assert(r.flags == 1 && r.place == 2 && r.fromMark == 1 && dragged.cell == 77 && sounds.back() == 1);
    input.pen = {0, 170, 40};
    runRosterSprite(0x0209D498, dragged, r, pool, input, host);
    assert(r.flags == 3 && r.overCell == 4 && r.overX == 164 && dragged.x == 170 << 16);
    input.pen = {8, 170, 40};
    runRosterSprite(0x0209D498, dragged, r, pool, input, host);
    assert(r.flags == 0 && drops == 1 && sounds.back() == 2 && dragged.cell == 0);

    // A dragged Spectrobe is no longer new.
    Sprite mark;
    pool[9][18] = 1;
    r.flags = 1, r.cell = 9;
    runRosterSprite(0x0209CDA4, mark, r, pool, input, host);
    assert(pool[9][18] == 0 && mark.x == 300 << 16);

    // The done button refuses while the first two places are empty.
    Sprite done;
    uint32_t message = 0;
    host.window = [&](uint32_t sprite) { message = sprite; };
    r.flags = 0, input.pen = {}, input.pressed = 2;
    runRosterSprite(0x0209E9D0, done, r, pool, input, host);
    assert(message == 0x020B1E4C && !(r.flags & 0x100));
    pool[1][0] = 9;
    runRosterSprite(0x0209E9D0, done, r, pool, input, host);
    assert(r.flags & 0x100 && sounds.back() == 3);

    uint32_t placing = 0;
    assert(rosterStatusPlacements(placing).tiles.size() == 10 && placing == 1);
    assert(rosterPlacements(placing).sprites.size() == 88 && placing == 28);
    assert(rosterTabPlacements(placing).size() == 3);
    assert(statusPlacements(placing).windows.size() == 8 && placing == 1);
}
} // namespace roster_sprites_test

#ifdef REFERENCE_TEST
// One callback of a sprite (kind 0 roster, 1 status) or a window (kind 2) on
// the 0xD68 bytes of its data, whose record addresses start at `base`.
// `input` holds the pen, the keys, the flags of RosterInput, the answer of
// 0209B6DC and the brightness; events go to `out`.
extern "C" int rosterRun(int kind, uint32_t callback, uint8_t* item, uint8_t* raw, uint8_t* poolBytes, int records,
                         uint32_t base, const uint8_t* table, int* input, uint8_t* memory, uint32_t* out) {
    using namespace spectrobes::team_list;
    Roster r;
    const auto half = [&](int16_t& field, unsigned at, bool write) {
        if (write) std::memcpy(raw + at, &field, 2);
        else std::memcpy(&field, raw + at, 2);
    };
    const auto halves = [&](bool write) {
        int16_t* const fields[] = {&r.flags, &r.page, &r.next, &r.wait, &r.scroll, &r.scrolled, &r.step, &r.frameX,
                                   &r.frameY, &r.cell, &r.entry};
        for (unsigned i = 0; i < 11; ++i) half(*fields[i], 2 * i, write);
        int16_t* const more[] = {&r.touchX, &r.touchY, &r.fromCell, &r.fromEntry, &r.fromMark};
        for (unsigned i = 0; i < 5; ++i) half(*more[i], 26 + 2 * i, write);
        int16_t* const over[] = {&r.overX, &r.overY, &r.overCell, &r.overEntry, &r.overMark};
        for (unsigned i = 0; i < 5; ++i) half(*over[i], 38 + 2 * i, write);
        int16_t* const rest[] = {&r.place, &r.fromPlace, &r.choice, &r.rowY};
        for (unsigned i = 0; i < 4; ++i) half(*rest[i], 50 + 2 * i, write);
    };
    const auto word = [&](unsigned at) {
        uint32_t value;
        std::memcpy(&value, raw + at, 4);
        return value;
    };
    halves(false);
    r.fade = int32_t(word(0x3C));
    std::memcpy(r.bonuses.data(), raw + 0x40, 4);
    for (unsigned i = 0; i < r.entries.size(); ++i) r.entries[i] = (word(0x44 + 4 * i) - base) / 64;
    for (unsigned i = 0; i < r.stored.size(); ++i) r.stored[i] = (word(0x8D8 + 4 * i) - base) / 64;
    r.species = word(0xCE8);
    for (unsigned i = 0; i < r.icons.size(); ++i) r.icons[i] = word(0xCF0 + 4 * i);
    r.placing = word(0xD64);
    Records pool(static_cast<std::size_t>(records));
    std::memcpy(pool.data(), poolBytes, std::size_t(records) * 64);

    constexpr uint32_t buffer = 0x02320000;
    int n = 0;
    const auto log = [&](auto... args) { ((out[n++] = uint32_t(args)), ...); };
    const auto store = [&](const auto& words) { std::memcpy(memory, words.data(), 2 * words.size()); };
    RosterHost host;
    auto& p = host.page;
    p.attributes = [&](unsigned row) { return uint16_t(table[80 * row + 78] | table[80 * row + 79] << 8); };
    p.sound = [&](unsigned sound) { log(16, sound); };
    p.newIcon = [&](uint32_t tag, uint32_t palette) {
        log(1, 26, tag), log(2, buffer, 26, 0), log(3, palette);
        return buffer;
    };
    p.icon = [&](uint32_t at, uint16_t a, uint16_t b, uint32_t icons) { log(9, at, a, b, icons); };
    auto& g = p.graphics;
    g.allocate = [&](unsigned bytes, uint32_t tag) { log(1, bytes, tag); return buffer; };
    g.clear = [&](uint32_t at, unsigned bytes, bool dma) { log(2, at, bytes, dma); };
    g.font = [&](unsigned font) { log(4, font); };
    g.ink = [&](unsigned a, unsigned b) { log(5, a, b); };
    g.wait = [&] { log(6); };
    g.upload = [&](uint32_t from, uint32_t to, unsigned size, bool now) { log(7, from, to, size, now); };
    g.description = [](unsigned row) { return 0x02280000u + row; };
    g.drawText = [&](uint32_t at, uint32_t text, unsigned columns, unsigned rows, unsigned x) {
        log(10, at, text, columns, rows, x);
    };
    g.releaseText = [&](uint32_t text) { log(15, text); };
    g.picture = [&](uint32_t, const auto& picture) { store(picture); };
    g.iconTiles = [&](uint16_t species, unsigned tile, bool initial) {
        if (initial) log(12, species, 12, tile);
        else log(13, species, 0x06400000 + 32 * tile);
    };
    g.bonus = [&](unsigned row, unsigned axis) { return int8_t(table[80 * row + 70 + axis]); };
    g.chart = [&](uint32_t, bool initial, const std::array<uint16_t, 24>& parts) {
        if (initial) memory[0] = 8, memory[1] = 0;
        std::memcpy(memory + 2, parts.data(), 48);
    };
    auto& w = host.status;
    w.graphics = g;
    w.fill = [&](uint32_t at, unsigned bytes, uint8_t value) { log(8, at, bytes, value); };
    w.label = [&](uint32_t at, StatusHost::Source source, unsigned index, unsigned columns) {
        log(11, at, unsigned(source), index, columns);
    };
    w.speciesByte = [&](unsigned row, unsigned offset) { return table[80 * row + offset]; };
    w.strip = [&](uint32_t, const auto& digits) { store(digits); };
    w.health = [&](uint32_t, const auto& digits) { store(digits); };
    w.digit = [&](uint32_t, uint16_t tile) { std::memcpy(memory, &tile, 2); };
    w.placeIcon = [&](uint16_t species, uint32_t layer, uint16_t row) { log(12, species, layer, row); };
    w.loadIcon = [&](uint16_t species, uint32_t from, uint32_t to) { log(13, species, from), log(7, from, to, 512, 0); };
    host.hover = [&](int16_t x, int16_t y) { log(19, x, y); return input[8] != 0; };
    host.select = [&](int16_t x, int16_t y) { log(20, x, y), log(21); };
    host.drop = [&] { log(22); };
    host.scrollUp = [&] { log(23); };
    host.scrollDown = [&] { log(24); };
    host.refresh = [&] { log(21); };
    host.scrollMap = [&] { log(25), log(26); };
    host.buildPage = [&](int16_t page) { log(27, page), log(28, page), log(29, page); };
    host.highlight = [&](unsigned frame) { log(28, frame); };
    host.resetPage = [&] { log(30), log(31, r.next); };
    host.window = [&](uint32_t sprite) { log(18, sprite); };
    host.finish = [&] { log(17); };
    host.brightness = [&](uint16_t value) { input[9] = value; };
    host.level = [&](uint32_t, const auto& picture) { store(picture); };
    RosterInput in;
    in.pen = {uint16_t(input[0]), int16_t(input[1]), int16_t(input[2])};
    in.pressed = uint16_t(input[3]), in.held = uint16_t(input[4]);
    in.faded = input[5], in.tutorial = input[6], in.childInParty = input[7];

    bool known;
    if (kind == 2) {
        spectrobes::sprites::Window window;
        std::memcpy(&window, item, sizeof window);
        known = runRosterWindow(callback, window, r, pool, host);
        std::memcpy(item, &window, sizeof window);
    } else {
        spectrobes::sprites::Sprite sprite;
        std::memcpy(&sprite, item, sizeof sprite);
        known = kind ? runRosterStatus(callback, sprite, r, pool, in, host)
                     : runRosterSprite(callback, sprite, r, pool, in, host);
        std::memcpy(item, &sprite, sizeof sprite);
    }
    halves(true);
    std::memcpy(raw + 0x3C, &r.fade, 4);
    std::memcpy(raw + 0x40, r.bonuses.data(), 4);
    for (unsigned i = 0; i < r.entries.size(); ++i) {
        const uint32_t at = base + 64 * r.entries[i];
        std::memcpy(raw + 0x44 + 4 * i, &at, 4);
    }
    std::memcpy(poolBytes, pool.data(), std::size_t(records) * 64);
    return known ? n : -1;
}

// The placements of 02096C14 (0), 02097264 (1), 020971B8 (2) and overlay 7's
// 020CF75C (3) as six values
// each: 0 sprite, 1 tiles or 2 window, then the layer, x, y, the template and the
// index the state holds at that moment.
extern "C" int rosterPlacementRun(int which, uint32_t* placing, int* out) {
    using namespace spectrobes::team_list;
    ScreenPlacements all;
    if (which == 0) all = rosterStatusPlacements(*placing);
    else if (which == 1) all = rosterPlacements(*placing);
    else if (which == 2) all.sprites = rosterTabPlacements(*placing);
    else all = statusPlacements(*placing);
    int n = 0, kind = 0;
    for (const auto* list : {&all.sprites, &all.tiles, &all.windows}) {
        for (const auto& p : *list)
            for (int value : {kind, int(p.screen), int(p.x), int(p.y), int(p.sprite), int(p.placing)}) out[n++] = value;
        ++kind;
    }
    return n / 6;
}
#endif
