// The pictures of the naming screen (overlay 5).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/excavation/name_pictures.hpp"

namespace name_pictures_test {
using namespace spectrobes::excavation;

inline void testNamePictures() {
    using P = NamePictures;
    using Kind = NameEntry::Kind;
    P::Card card{uint16_t(1 | 2 << 7 | 10 << 11), {}, {{{50, 100, 100}, {0, 0, 40}, {1, 1, 95}}}};
    assert(P::awakened(card).size() == 6);  // two marks
    assert(P::renamed(card).size() == 2 + 1 + 1 + 1 + 1 + 1 + 1);
    card.traits = 1 | 1 << 3;
    card.changes = {1, 0, -2, 0};
    assert(P::awakened(card).size() == 5);
    uint16_t map[1024]{};
    map[137] = 0x5003;
    P::renamedNumbers[0].draw(105, map);
    assert(map[136] == 0x96 && map[137] == 0x5095 && map[138] == 0x9A);
    assert(P::caretX(6, 6) == 160 && P::caretX(0, 11) == 32);
    assert(P::Strip::x(8, 0) == -64 && P::Strip::x(0, 3) == 64);
    assert(P::lower(Kind::rename).size() == 17 && P::lower(Kind::wireless).size() == 7);
}
} // namespace name_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
int nameCard(int renamed, int traits, const int8_t* changes, const uint16_t* stats, int* out) {
    using P = spectrobes::excavation::NamePictures;
    P::Card card{uint16_t(traits), {}, {}};
    std::copy_n(changes, 4, card.changes.begin());
    for (auto& s : card.stats) s = {stats[0], stats[1], stats[2]}, stats += 3;
    const auto all = renamed ? P::renamed(card) : P::awakened(card);
    for (const auto& s : all) *out++ = int(s.look), *out++ = s.x, *out++ = s.y;
    return int(all.size());
}
void nameNumbers(int renamed, const int* values, uint16_t* map) {
    using P = spectrobes::excavation::NamePictures;
    if (renamed) for (const auto& n : P::renamedNumbers) n.draw(*values++, map);
    else for (const auto& n : P::awakenedNumbers) n.draw(*values++, map);
}
int nameFiles(int lower, int kind, int flag, int* out) {
    using P = spectrobes::excavation::NamePictures;
    const auto k = P::Kind(kind);
    const auto files = lower ? P::lowerFiles(k, flag) : P::upperFiles(k, flag);
    for (const auto& f : files) *out++ = f.id, *out++ = int(f.slot);
    if (lower) {
        for (int id : P::sheets) *out++ = id;
        for (int i = 0; i < 4; ++i) *out++ = P::frames(k, i), *out++ = P::glyphs(i);
    }
    return int(files.size());
}
int nameSprites(int message, int kind, int* out) {
    using P = spectrobes::excavation::NamePictures;
    const auto all = message ? P::message(P::Kind(kind)) : P::lower(P::Kind(kind));
    for (const auto& s : all) *out++ = int(s.look), *out++ = s.x, *out++ = s.y;
    return int(all.size());
}
// page, shift, column, row, length, limit, kind, first of the strip
void nameKeyboard(const void* data, const int* in, const uint16_t* text, const uint16_t* table, const uint8_t* sheets, unsigned sheetSize,
                  uint8_t* tiles, int* out) {
    using namespace spectrobes::excavation;
    using P = NamePictures;
    KeyboardTables tables;
    std::memcpy(&tables, data, sizeof(tables));
    NameKeyboard k;
    k.page = uint16_t(in[0]), k.shift = uint16_t(in[1]), k.column = int16_t(in[2]), k.row = int16_t(in[3]);
    k.length = uint16_t(in[4]), k.limit = uint16_t(in[5]);
    std::copy_n(text, 12, k.text.begin());
    const auto kind = P::Kind(in[6]);
    const auto put = [&](int look, int x, int y) { *out++ = look, *out++ = x, *out++ = y; };
    const auto put3 = [&](P::Sprite s) { put(int(s.look), s.x, s.y); };
    if (k.code(tables) < 0) put(0, 0, 0);
    else put3(P::cursor(k, tables, kind));
    put(0, P::caretX(k.length, k.limit), 48);
    put(int(P::tabLooks[k.page]), P::tabX(k.page), P::tabY);
    put3(P::shiftKey(k.page, k.shift, kind));
    for (int i = 0; i < P::Strip::sprites; ++i) *out++ = P::Strip::x(i, in[7]);
    *out++ = P::map(k.page);
    const auto parts = P::page(k.page, k.shift);
    *out++ = int(parts.size());
    for (const auto& p : parts) *out++ = p.sheet, *out++ = p.offset, *out++ = p.size;
    const uint8_t* each[16];
    for (unsigned i = 0; i < 16; ++i) each[i] = sheets + sheetSize * i;
    P::drawName(k, table, each, tiles);
}
}
#endif
