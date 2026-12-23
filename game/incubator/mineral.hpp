#pragma once

#include <array>
#include <cstdint>

#include "../core/resources.hpp"

namespace spectrobes::incubator {

enum Trait : unsigned { health, attack, defense, traits };

// Numbers 1 to 64, with a row of 80 bytes each in the localized pack's file 0x7CE.
struct Mineral {
    static constexpr uint8_t kinds = 64;
    // Uranium, Titanium and Chrome fill one trait up to its next level.
    static constexpr uint8_t uranium = 31, titanium = 32, chrome = 33;
    static constexpr uint8_t diamond = 39; // Too precious to be eaten.
    static constexpr uint8_t alpha = 41, upsilon = 60; // A collection without an effect.
    static constexpr uint8_t evolve = 61, chroma = 62;

    std::array<int8_t, traits> points{};
    int32_t price = 0;
    bool keepsake = false; // The shop does not take it.

    static Mineral decode(Bytes row) {
        if (!row.contains(0, 80)) return {};
        return {{int8_t(row.half(64)), int8_t(row.half(60)), int8_t(row.half(62))}, int32_t(row.word(68)),
                (row.word(76) & 8) != 0};
    }

    static bool edible(uint8_t number) { return number && number != diamond && (number < alpha || number > upsilon); }
};

// 0x7CE as a whole.
struct MineralTable {
    Bytes rows;
    Mineral operator[](uint8_t number) const { return Mineral::decode(rows.slice((number - 1) * 80, 80)); }
};

} // namespace spectrobes::incubator
