// The pictures of the cube list (overlay 6).
#pragma once

#include <cassert>

#include "../game/lab/cube_pictures.hpp"

namespace cube_pictures_test {
using spectrobes::CubePictures;

inline void testCubePictures() {
    using P = CubePictures;
    const auto out = P::leftOut({false, true, false, false, false});
    assert(!out[P::box] && out[P::slotLit] && out[P::bubble] && out[P::nextPage] && !out[P::close]);
    assert(P::cellOf(6) == 198 && P::item(20) == 53 && P::files(21).model == 0x69D);
    P::Bob bob;
    int y = 9, moves = 0;
    for (int i = 0; i < 38; ++i) moves += bob.update(y);
    assert(moves == 4 && y == -6 && bob.step == 0);
    const uint16_t letters[] = {5, 0xFFFE, 6, 0xFFFE, 0xFFFE, 7};
    assert(P::pageStart(letters, 0) == 0 && P::pageStart(letters, 1) == 5);
    std::vector<uint16_t> map(1024);
    map[792] = 7;
    P::cover(map.data(), ~2u);
    assert(map[6] == 7 && map[0] == 0);
}
} // namespace cube_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
void cubeSprites(int* out) {
    using P = spectrobes::CubePictures;
    for (const auto& p : P::places) *out++ = int(p.look), *out++ = p.x, *out++ = p.y;
}
void cubeLeftOut(int over, int browsing, int page, int last, int held, uint8_t* out) {
    for (bool v : spectrobes::CubePictures::leftOut({over != 0, browsing != 0, page != 0, last != 0, held != 0})) *out++ = v;
}
int cubeBob(uint8_t* state) {
    spectrobes::CubePictures::Bob bob{state[0], state[1]};
    int y = 0x7FFF;
    bob.update(y);
    state[0] = bob.step, state[1] = bob.count;
    return y;
}
void cubeBubble(int unread, int* out) {
    using P = spectrobes::CubePictures;
    *out++ = int(P::bubbleAnimations[unsigned(unread)]);
    for (const auto& o : P::around) *out++ = o.x, *out++ = o.y;
}
void cubeCover(uint16_t* map, uint32_t found) { spectrobes::CubePictures::cover(map, found); }
void cubeText(int index, uint32_t width, int* out) {
    using P = spectrobes::CubePictures;
    const auto& t = P::texts[unsigned(index)];
    for (int v : {int(t.offset), int(t.columns), int(t.rows), int(P::left(t, width)), P::top, P::height(t)}) *out++ = v;
}
int cubePage(const uint16_t* letters, int page) { return int(spectrobes::CubePictures::pageStart(letters, unsigned(page))); }
int cubeFiles(int cube, int pose, int* out) {
    using P = spectrobes::CubePictures;
    int count = 0;
    const auto log = [&](int v) { if (v) out[count++] = v; };
    if (cube >= 0) {
        const auto f = P::files(cube);
        out[count++] = P::item(cube);
        log(f.model), log(f.texture), log(f.clip);
    } else {
        for (const auto& ring : P::rings[unsigned(pose)])
            for (auto file : ring) log(file);
    }
    return count;
}
int cubeCenter(const uint8_t* file, int size, int node, uint8_t* out) {
    std::vector<uint8_t> bytes(file, file + size);
    spectrobes::CubePictures::center(bytes, unsigned(node));
    std::copy(bytes.begin(), bytes.end(), out);
    return int(bytes.size());
}
}
#endif
