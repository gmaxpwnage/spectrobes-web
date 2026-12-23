#pragma once

#include <cstdint>

// From UTF-16 to the characters of the game's font (resident code, 020120BC). Names that come from the network are
// turned this way.
namespace spectrobes::character_codes {

constexpr unsigned places = 521, attempts = 29;
constexpr uint16_t questionMark = 31;

struct Entry { uint16_t unicode, code; }; // 02075380

// 02012190
inline unsigned firstPlace(uint16_t character) {
    uint32_t hash = character;
    for (unsigned i = 0; i < 4; ++i) hash = hash * 17 + i;
    return hash % places;
}

// 02012118. A character that is not in the table becomes a question mark.
inline uint16_t convert(const Entry* table, uint16_t character) {
    unsigned place = firstPlace(character);
    for (unsigned i = 0; i < attempts; ++i, place = (place + 1) % places)
        if (table[place].unicode == character) return table[place].code;
    return questionMark;
}

inline void convert(const Entry* table, uint16_t* text, int length) {
    for (int i = 0; i < length; ++i) text[i] = convert(table, text[i]);
}

} // namespace spectrobes::character_codes
