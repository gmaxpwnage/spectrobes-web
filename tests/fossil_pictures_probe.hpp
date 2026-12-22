// The sprites of the fossil carousel (overlay 5).
#pragma once

#include <cassert>

#include "../game/excavation/fossil_pictures.hpp"

namespace fossil_pictures_test {
using namespace spectrobes::excavation;

inline void testFossilPictures() {
    using P = FossilPictures;
    FossilCarousel::Inventory records{};
    for (int i = 0; i < 20; ++i) records[unsigned(i)] = {uint16_t(i + 1), uint8_t(i), uint8_t(i & 1)};
    assert(P::count(records) == 20);
    const auto all = P::make(records, 0, 20);
    assert(all.size() == 1 + 9 * 5 + 15 + 2 && all.back() == (P::Place{P::barLooks[3], 61, 162}));
    assert(!P::arrange(records, 0, 3).visible && P::arrange(records, 19, 4).chosen && P::arrange(records, 19, 4).fresh);
    assert(P::slot(4).x == 128 && P::slot(5).x == 176 && P::step(4, 1).x == -12);
    assert(!P::handle(0).left && !P::handle(98).right && P::handle(98).tens == 9);
}
} // namespace fossil_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
int fossilSprites(const uint8_t* save, int current, int* out) {
    using namespace spectrobes::excavation;
    FossilCarousel::Inventory records;
    for (int i = 0; i < FossilCarousel::capacity; ++i, save += 4) records[unsigned(i)] = {uint16_t(save[0] | save[1] << 8), save[2], save[3]};
    const int owned = FossilPictures::count(records);
    const auto all = FossilPictures::make(records, current, owned);
    for (const auto& p : all) *out++ = int(p.look), *out++ = p.x, *out++ = p.y;
    for (int i = 0; i < FossilPictures::slots; ++i) {
        const auto s = FossilPictures::arrange(records, current, i);
        for (int v : {int(s.visible), int(s.chosen), int(s.fresh), s.tens, s.ones, int(s.fossil.x), int(s.fossil.y), int(s.digits.x), int(s.digits.y),
                      int(s.sign.x), int(s.sign.y)}) *out++ = v;
    }
    const auto h = FossilPictures::handle(current);
    for (int v : {h.x, h.tens, h.ones, int(h.left), int(h.right), owned}) *out++ = v;
    return int(all.size());
}
void fossilStep(int direction, int* out) {
    for (int i = 0; i < 9; ++i) {
        const auto p = spectrobes::excavation::FossilPictures::step(i, direction);
        *out++ = p.x, *out++ = p.y;
    }
}
}
#endif
