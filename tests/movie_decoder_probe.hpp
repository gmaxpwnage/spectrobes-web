#pragma once

#include "../game/story/movie_decoder.hpp"
#include <cstdio>
#include <memory>

namespace movie_decoder_test {

#ifdef REFERENCE_TEST
using namespace spectrobes::movie;
inline std::unique_ptr<Decoder> film;
inline Tables filmTables;

extern "C" int openFilm(const uint8_t* data, unsigned size, const uint8_t* codes, const int32_t* scales, const uint8_t* corrected) {
    std::copy_n(codes, filmTables.codes.size(), filmTables.codes.begin());
    std::copy_n(scales, filmTables.scales.size(), filmTables.scales.begin());
    std::copy_n(corrected, filmTables.corrected.size(), filmTables.corrected.begin());
    film = std::make_unique<Decoder>(std::vector<uint8_t>(data, data + size), filmTables);
    return int(film->header().frames);
}

// It gives how many samples came with the picture, or -1 for a damaged one.
extern "C" int nextFilmPicture(uint8_t* luma, uint8_t* colors, uint16_t* shown, int16_t* samples) {
    try {
        int count = 0;
        film->next([&](unsigned, const auto& s) { std::copy(std::begin(s), std::end(s), samples + count), count += int(std::size(s)); });
        const auto height = film->header().height;
        std::copy_n(film->luma(), 256 * height, luma), std::copy_n(film->colors(), 128 * height, colors);
        film->colors15(shown, 256);
        return count;
    } catch (const std::exception& e) { return std::fprintf(stderr, "%s\n", e.what()), -1; }
}
#endif

} // namespace movie_decoder_test
