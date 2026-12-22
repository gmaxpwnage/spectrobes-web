// The sprites of the screen where a fossil is cleaned (overlay 5).
#pragma once

#include <cassert>

#include "../game/excavation/cleaning_pictures.hpp"

namespace cleaning_pictures_test {
using spectrobes::excavation::CleaningPictures;

inline void testCleaningPictures() {
    using P = CleaningPictures;
    uint8_t counts[32]{};
    counts[0x3E - 47] = 7;
    counts[0x42 - 47] = 1;
    const auto kit = P::toolkit(counts);
    assert(kit[0] == -1 && kit[3] == -1 && kit[4] == 0 && kit[8] == 7);
    assert(P::rank(1499) == 0 && P::rank(1500) == 1);
    assert(P::upper({}, kit).size() == 19 && P::lower(0, 0, 2).size() == 48);
    assert(P::result(1, 7, false)[3].x == -64 && P::result(1, 107, false)[4].x == 457);
    assert(P::run(-8) == 256 && P::run(256) == 255);
}
} // namespace cleaning_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
void cleaningStart(const uint8_t* counts, int experience, int* out) {
    using P = spectrobes::excavation::CleaningPictures;
    for (int left : P::toolkit(counts)) *out++ = left;
    *out++ = P::rank(unsigned(experience));
}
int cleaningSprites(int screen, const int* in, int* out) {
    using P = spectrobes::excavation::CleaningPictures;
    std::vector<P::Sprite> all;
    if (screen == 0) {
        std::array<int16_t, 9> kit{};
        for (unsigned i = 0; i < 9; ++i) kit[i] = int16_t(in[3 + i]);
        all = P::upper({uint16_t(in[0]), uint16_t(in[1]), uint16_t(in[2])}, kit);
    } else if (screen == 1) all = P::lower(in[0], in[1], in[2]);
    else all = P::result(in[0], in[1], in[2]);
    for (const auto& s : all) *out++ = int(s.look), *out++ = s.x, *out++ = s.y;
    return int(all.size());
}
int cleaningFiles(int* out) {
    const auto files = spectrobes::excavation::CleaningPictures::files();
    for (const auto& f : files) *out++ = f.id, *out++ = int(f.slot);
    return int(files.size());
}
void cleaningMinerals(int traits, int* out) {
    using P = spectrobes::excavation::CleaningPictures;
    for (int i = 0; i < 6; ++i) *out++ = P::mineralPart(uint32_t(traits), i), *out++ = 32 * P::mineralTiles[unsigned(i)];
}
int cleaningRun(int x) { return spectrobes::excavation::CleaningPictures::run(x); }
int cleaningLanguage(int language) { return spectrobes::excavation::CleaningPictures::languages[unsigned(language)]; }
}
#endif
