// The page sprites of Seq_TeamSelMB (overlay 7, 020D46F4 and the callbacks
// of its templates).
#pragma once

#include <cassert>

#include "../game/battle/page_sprites.hpp"
#include "team_list_probe.hpp"

namespace page_sprites_test {
using namespace spectrobes::team_list;

inline void testPageSprites() {
    List list;
    Records pool(9);
    for (unsigned i = 0; i < 7; ++i) list.entries[i] = i, pool[i][28] = uint8_t(i + 1);
    list.stored.fill(8);  // every stored place empty
    PageHost host;
    host.attributes = [](unsigned) -> uint16_t { return 3 << 7; };
    host.random = [](uint16_t limit) { return uint16_t(limit - 1); };
    std::vector<unsigned> sounds;
    host.sound = [&](unsigned sound) { sounds.push_back(sound); };
    host.newIcon = [](uint32_t, uint32_t palette) { return palette + 1; };
    host.icon = [](uint32_t, uint16_t, uint16_t, uint32_t) {};
    const PageInput none;
    const auto picture = pages::statusPicture(16);
    assert(picture[0] == 4 && picture[1] == 32 && picture[2] == 0x4011 && picture[3] == 0x309D);
    assert(picture[5] == 17 && picture[6] == 0);

    // Page 0 has ten sprites, page 1 six; the marks count up as they go.
    assert(pagePlacements(0, list).size() == 10 && list.placing == 3);
    const auto one = pagePlacements(1, list);
    assert(one.size() == 6 && one[5].placing == 2 && one[5].x == 158);

    // The cursor glides halfway to its place each frame and stops there.
    PageSprite cursor;
    list.cursor = 0;
    runPageSprite(0x020D3F28, cursor, list, pool, none, host);
    assert(cursor.words[0] == 32 && cursor.words[1] == 127);
    list.cursor = 2, list.next = 0;
    runPageSprite(0x020D3DDC, cursor, list, pool, none, host);
    assert(cursor.words[0] == 86 && cursor.words[1] == 128 && cursor.animation == 0x020E0128);
    for (int i = 0; i < 8; ++i) runPageSprite(0x020D3DDC, cursor, list, pool, none, host);
    assert(cursor.x == 140 << 16 && cursor.animation == 0x020E094C);

    // The numbers of places 2 to 5 restart their animation on a change.
    PageSprite numbers;
    numbers.x = 5 << 16;
    runPageSprite(0x020D1B28, numbers, list, pool, none, host);
    assert(numbers.words[0] == 3 && numbers.words[3] == 6 && numbers.savedX == 5 << 16);
    numbers.restart = 0, pool[4][28] = 40;
    runPageSprite(0x020D1A70, numbers, list, pool, none, host);
    assert(numbers.restart == 1 && numbers.words[2] == 40);

    // The arrow waits 30 frames, then jumps while a place is picked.
    PageSprite arrow;
    arrow.x = 120 << 16, arrow.y = 128 << 16, arrow.update = 0x020D3D48;
    runPageSprite(0x020D3D8C, arrow, list, pool, none, host);
    for (int i = 0; i < 30; ++i) runPageSprite(arrow.update, arrow, list, pool, none, host);
    assert(arrow.update == 0x020D3C40);
    list.next = 1, list.flags = 1;
    runPageSprite(arrow.update, arrow, list, pool, none, host);
    assert(arrow.slot == 1 && arrow.words[2] == 151 && arrow.words[0] == 136);

    // The team screen starts with 12 sprites, the icons by their place.
    const auto team = teamPlacements(list);
    assert(team.size() == 12 && team[10].placing == 5 && team[11].sprite == 0x020E9098 && list.placing == 6);

    // A button slides in from 160 pixels over 20 frames, then a tap turns the page.
    PageSprite button;
    button.x = 188 << 16;
    runPageSprite(0x020D53B8, button, list, pool, none, host);
    assert(button.x == (188 + 160) << 16);
    button.update = 0x020D5374;
    for (int i = 0; i < 20; ++i) runPageSprite(button.update, button, list, pool, none, host);
    assert(button.x == 188 << 16 && button.update == 0x020D52C0);
    list.flags = 0, list.page = 0;
    PageInput tap;
    tap.pen = {4, 190, 8};
    runPageSprite(button.update, button, list, pool, tap, host);
    assert(list.page == 2 && button.update == 0x020D51C0 && sounds.back() == 2);

    // An icon slides out over 20 frames and back in over 20.
    PageSprite icon;
    icon.x = 24 << 16;
    list.placing = 1;
    runPageSprite(0x020D4F40, icon, list, pool, none, host);
    assert(icon.place == 1 && icon.buffer == 0x020E06D5 && icon.x == (24 << 16) - 0x1000000);
    icon.update = 0x020D4EE0;
    for (int i = 0; i < 20; ++i) runPageSprite(icon.update, icon, list, pool, none, host);
    assert(icon.x == 24 << 16 && icon.update == 0x020D4E0C);

    // A place's mark shows only while its Spectrobe's partner is stored.
    PageSprite partner;
    partner.x = 7 << 16;
    list.placing = 2, list.flags = 0, list.next = 0;
    pool[2][0] = 5, pool[2][30] = 44;
    runPageSprite(0x020D1128, partner, list, pool, none, host);
    assert(partner.x == 300 << 16 && partner.savedX == 7 << 16);
    list.stored[9] = 7, pool[7][0] = 1, pool[7][28] = 44;
    runPageSprite(0x020D1128, partner, list, pool, none, host);
    assert(partner.x == partner.savedX);

    // The list opens with 15 sprites and eight windows.
    const auto opened = listPlacements(list);
    assert(opened.sprites.size() == 15 && opened.windows.back().y == 624 && list.placing == 7);
}
} // namespace page_sprites_test

#ifdef REFERENCE_TEST
// One callback on a sprite of 15 values (update, animation, cell, x, y,
// restart, saved x, the four words, counter, slot, +0x30, +0x4A) and the list (the team
// list's 26 values, then +48 and +0x46C). `attributes` holds the halfword
// +78 of each species row; `randoms` answers 02007A88, whose limits go to
// `limits`. `input` is the pen's flags, x and y, the keys pressed and
// held, the kind of play and the link's level. `stored` indexes the pool.
// Returns how many randoms were drawn, or -1 for an unknown callback.
extern "C" int pageSpriteRun(unsigned callback, int* sprite, int* listValues, const uint8_t* pool, int records,
                             const int* stored, const uint16_t* attributes, int rows, const uint16_t* randoms,
                             int* limits, const int* input, int* events) {
    using namespace spectrobes::team_list;
    List list;
    team_list_test::readList(list, listValues);
    list.row = int16_t(listValues[26]), list.placing = uint32_t(listValues[27]);
    PageSprite s;
    s.update = uint32_t(sprite[0]), s.animation = uint32_t(sprite[1]), s.cell = uint32_t(sprite[2]);
    s.x = sprite[3], s.y = sprite[4], s.restart = uint16_t(sprite[5]), s.savedX = sprite[6];
    for (unsigned i = 0; i < 4; ++i) s.words[i] = uint16_t(sprite[7 + i]);
    s.counter = uint8_t(sprite[11]), s.slot = uint8_t(sprite[12]);
    s.buffer = uint32_t(sprite[13]), s.place = uint8_t(sprite[14]);
    Records all(static_cast<std::size_t>(records));
    for (int i = 0; i < records; ++i)
        for (unsigned b = 0; b < 64; ++b) all[std::size_t(i)][b] = pool[64 * i + int(b)];
    for (unsigned i = 0; i < 256; ++i) list.stored[i] = unsigned(stored[i]);
    int drawn = 0;
    PageHost host;
    host.linkLevel = [&] { return int32_t(input[6]); };
    host.attributes = [&](unsigned row) -> uint16_t { return row < unsigned(rows) ? attributes[row] : 0xFFFF; };
    host.random = [&](uint16_t limit) {
        limits[drawn] = limit;
        return randoms[drawn++];
    };
    // Events: 1 and a sound, 2 and a task, 3 with tag and palette, 4 with an icon's four arguments.
    int count = 0;
    host.sound = [&](unsigned sound) { events[count++] = 1, events[count++] = int(sound); };
    host.startTask = [&](uint32_t task) { events[count++] = 2, events[count++] = int(task); };
    host.newIcon = [&](uint32_t tag, uint32_t palette) {
        events[count++] = 3, events[count++] = int(tag), events[count++] = int(palette);
        return 0x02320000u;
    };
    host.icon = [&](uint32_t picture, uint16_t a, uint16_t b, uint32_t icons) {
        events[count++] = 4, events[count++] = int(picture), events[count++] = a, events[count++] = b;
        events[count++] = int(icons);
    };
    auto emit = [&](auto... v) { ((events[count++] = int(v)), ...); };
    auto& g = host.graphics;
    g.allocate = [&](unsigned bytes, uint32_t tag) { emit(5, bytes, tag); return 0x02320000u; };
    g.clear = [&](uint32_t buffer, unsigned bytes, bool dma) { emit(6, buffer, bytes, dma); };
    g.font = [&](unsigned font) { emit(7, font); };
    g.ink = [&](unsigned a, unsigned b) { emit(8, a, b); };
    g.wait = [&] { emit(9); };
    g.description = [](unsigned row) { return 0x02280000u + row; };
    g.drawText = [&](uint32_t buffer, uint32_t text, unsigned columns, unsigned rows, unsigned x) {
        emit(10, buffer, text - 0x02280000u, columns, rows, x);
    };
    g.releaseText = [&](uint32_t text) { emit(15, text); };
    g.bonus = [&](unsigned row, unsigned axis) { return int8_t(attributes[rows + row * 4 + axis]); };
    g.chart = [&](uint32_t buffer, bool initial, const std::array<uint16_t, 24>& parts) {
        emit(14, buffer, initial);
        for (auto v : list.bonuses) emit(v);
        for (auto v : parts) emit(v);
    };
    g.upload = [&](uint32_t buffer, uint32_t target, unsigned size, bool immediate) {
        emit(11, buffer, target, size, immediate);
    };
    g.picture = [&](uint32_t buffer, const std::array<uint16_t, 13>& picture) {
        emit(12, buffer);
        for (auto word : picture) emit(word);
    };
    g.iconTiles = [&](uint16_t species, unsigned tile, bool initial) { emit(13, species, tile, initial); };
    PageInput in;
    in.pen = {uint16_t(input[0]), int16_t(input[1]), int16_t(input[2])};
    in.pressed = uint16_t(input[3]), in.held = uint16_t(input[4]), in.play = uint32_t(input[5]);
    if (!runPageSprite(callback, s, list, all, in, host)) return -1;
    events[count] = -1;
    team_list_test::writeList(list, listValues);
    listValues[26] = list.row, listValues[27] = int(list.placing);
    const int out[15] = {int(s.update), int(s.animation), int(s.cell), s.x, s.y, s.restart, s.savedX,
                         s.words[0], s.words[1], s.words[2], s.words[3], s.counter, s.slot, int(s.buffer), s.place};
    for (unsigned i = 0; i < 15; ++i) sprite[i] = out[i];
    return drawn;
}

// 020D46F4 for a page (020CFD00 for page 9, 020CFF2C for 8, its windows
// with screen 0 and their row as y): each placement as screen, x,
// y, template and the list's +0x46C. Returns how many there are.
extern "C" int pagePlacementRun(int page, unsigned placing, int* out) {
    spectrobes::team_list::List list;
    list.placing = placing;
    auto placements = page == 9 ? spectrobes::team_list::teamPlacements(list)
                                : spectrobes::team_list::pagePlacements(page, list);
    if (page == 8) {  // 020CFF2C, its windows after the sprites
        const auto opened = spectrobes::team_list::listPlacements(list);
        placements = opened.sprites;
        placements.insert(placements.end(), opened.windows.begin(), opened.windows.end());
    }
    for (std::size_t i = 0; i < placements.size(); ++i) {
        const auto& p = placements[i];
        const int row[5] = {int(p.screen), p.x, p.y, int(p.sprite), int(p.placing)};
        for (unsigned j = 0; j < 5; ++j) out[5 * i + j] = row[j];
    }
    out[5 * placements.size()] = int(list.placing);
    return int(placements.size());
}
#endif
