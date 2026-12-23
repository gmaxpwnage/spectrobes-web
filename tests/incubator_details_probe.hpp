// The list of the moving screen, the pixels under the player's brush and the first places of the ring of lights (overlay 2).
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/incubator/evolution.hpp"
#include "../game/incubator/moving_pictures.hpp"

namespace incubator_details_test {
struct ListLog {
    std::vector<int> frames, blanks, papers;
    void frame(int line, int row) { frames.push_back(line * 8 + row); }
    void blank(int line) { blanks.push_back(line); }
    void paper(int line, int column, uint16_t value) { papers.push_back(line << 24 | column << 16 | value); }
};
inline void testIncubatorDetails() {
    using namespace spectrobes::incubator;
    MovingScreen r;
    MovingHost cards;
    cards.screen.word = [](uint32_t) { return 0u; };
    cards.screen.half = [](uint32_t) { return uint16_t(0x1234); };
    pictures::MovingList list;
    ListLog log;
    list.update(r, cards, log);
    assert(log.frames.empty());
    list.again = true, list.scroll = -5;
    list.update(r, cards, log);
    assert(list.scroll == 0 && list.offset == -96 && log.blanks.size() == 12 && log.blanks[0] == 20 && log.frames.size() == 13);
    assert(log.papers.size() == 13 * 30 && uint16_t(log.papers[0]) == 0xF234);
}
} // namespace incubator_details_test

#ifdef REFERENCE_TEST
// s: scroll, drawn, again. `shown` holds species and health of the 31.
extern "C" int movingListPicture(int* s, const uint16_t* shown, uint32_t table, const uint8_t* ram, uint16_t* frames, const uint16_t* rows, uint16_t* papers) {
    using namespace spectrobes::incubator;
    MovingScreen r;
    for (std::size_t i = 0; i < 31; ++i) r.shown[i].species = shown[2 * i], r.shown[i].hp = shown[2 * i + 1];
    r.table = table;
    MovingHost cards;
    cards.screen.word = [&](uint32_t at) { uint32_t v; std::memcpy(&v, ram + (at - 0x02000000), 4); return v; };
    cards.screen.half = [&](uint32_t at) { uint16_t v; std::memcpy(&v, ram + (at - 0x02000000), 2); return v; };
    cards.row = [](uint16_t species) { return species % 64u; };
    struct Out {
        uint16_t *frames, *papers;
        const uint16_t* rows;
        void frame(int line, int row) { std::memcpy(frames + 32 * line, rows + 32 * row, 64); }
        void blank(int line) { std::memset(papers + 32 * line, 0, 64); }
        void paper(int line, int column, uint16_t value) { papers[32 * line + column] = value; }
    };
    pictures::MovingList list;
    list.scroll = s[0], list.drawn = s[1], list.again = s[2];
    list.update(r, cards, Out{frames, papers, rows});
    s[0] = list.scroll, s[1] = list.drawn, s[2] = list.again;
    return list.offset;
}
extern "C" void revealPixel(int x, int y, const uint16_t* shown, const uint16_t* hidden, uint8_t* tiles, const uint8_t* under) {
    spectrobes::incubator::glow::reveal({x, y}, [&](int layer, unsigned cell) { return (layer == 15 ? shown : hidden)[cell]; },
        [&](int layer, unsigned at) { return (layer == 5 ? tiles : under)[at]; }, [&](unsigned at, uint8_t value) { tiles[at] = value; });
}
#endif
