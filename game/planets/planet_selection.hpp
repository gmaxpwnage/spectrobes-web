#pragma once

#include <array>
#include <cstdint>

#include "../core/location.hpp"

// Seq_SelPlanet, overlay 1 (steps at 020C8ED0: start 020B160C, frame
// 020B1D50, end 020B1E70). This file covers how the screen starts and what
// it leaves in the save. The animated part in between is a machine of 44
// states (handlers at 020D4D48) that moves the camera between planets and
// draws them; it is not reconstructed here.
namespace spectrobes::planet_selection {

// Scene numbers in save.location.
inline constexpr uint16_t sceneId = 12, home = 0, returnScene = 14;

// 020D4E44: the landing places of each planet, by the location code of the
// map. The rows follow the screen's first five planets (the save's planets
// 3, 2, 1, 4 and 5), then the save's planets 6 and 7; 0xFFFF fills a row.
inline constexpr std::array<std::array<uint16_t, 3>, 7> places = {{
    {0x3100, 0x3300, 0xFFFF},
    {0x2100, 0xFFFF, 0xFFFF},
    {0x1100, 0xFFFF, 0xFFFF},
    {0x4208, 0x4100, 0x4108},
    {0x5100, 0x5200, 0x5300},
    {0x6100, 0xFFFF, 0xFFFF},
    {0x7100, 0xFFFF, 0xFFFF},
}};

// The routing fields of the planet object (0x1FC8 bytes, pointer at 020D8F0C).
struct Selection {
    uint16_t state = 0;     // +0x1F96, index into the handlers at 020D4D48
    uint16_t mode = 0;      // +0x1F98
    uint16_t planet = 0;    // +0x1F9A
    uint16_t chosen = 0;    // +0x1F9C
    uint16_t column = 0;    // +0x1F9E
    uint16_t cursor = 0;    // +0x1FA4
    uint16_t row = 0;       // +0x1FA6
    int16_t pointed = 0;    // +0x1FAA
    uint8_t busy = 0;       // +0x1FC2
    uint32_t timer = 0;     // +0x1F6C
};

// What the screen keeps in its own work area: work+0x8548.
struct Visit {
    bool fromHome = false;
};

// 020B198C. The row and column of the current place, by the location code
// of the map (save+0x874). 0x2200 has no cell of its own and points at the
// first place of the second row. Codes that are not found leave both alone.
inline void locate(Selection& selection, uint16_t place) {
    for (uint16_t row = 0; row < places.size(); ++row)
        for (uint16_t column = 0; column < 3; ++column)
            if (places[row][column] == place) {
                selection.row = row;
                selection.column = column;
                return;
            }
    if (place == 0x2200) {
        selection.row = 1;
        selection.column = 0;
    }
}

// 020B1760. The screen opens on the planet of the map the player was on.
// The high four bits of the place are the planet as the save numbers them;
// the screen numbers its planets differently.
inline void enter(Selection& selection, Visit& visit, Location& location, uint16_t place) {
    static constexpr std::array<int8_t, 8> planets = {-1, 3, 2, 1, 4, 5, 9, 8};
    const unsigned planet = place >> 12u;
    if (planet < planets.size() && planets[planet] >= 0) selection.planet = uint16_t(planets[planet]);
    locate(selection, place);
    visit.fromHome = location.scene == home;
    location.enter(sceneId);
    selection.pointed = -1;
    selection.busy = 0;
    selection.timer = 0;
}

// 020B160C, after the models are loaded: two points of the story open the
// screen in the middle of its animation, with one planet already chosen.
inline void begin(Selection& selection, uint16_t event) {
    if (event == 152) {            // 020B2B14
        selection.planet = 3;
        selection.mode = 2;
        selection.cursor = 1;
        selection.state = 17;
    } else if (event == 618) {     // 020B2A28
        selection.planet = 2;
        selection.mode = 3;
        selection.cursor = 0;
        selection.state = 17;
    } else {                       // 020B2C00
        selection.state = 0;
    }
}

// 020B1E70. Where the game goes on and which point of the story follows.
// Flags is anything with flag(id) and setFlag(id, value), the bits at save+8.
template <class Flags>
void leave(const Selection& selection, const Visit& visit, Location& location, uint16_t& event, Flags& flags) {
    location.enter(visit.fromHome ? home : sceneId);
    if (!flags.flag(153)) event = 153;
    if (event == 618) {
        location.flags = 0x1100;
        location.enter(returnScene);
        location.position = {0xA0000, 0, -0x50000};
    }
    if (flags.flag(196) && !flags.flag(197)) event = 197;
    if (flags.flag(229) && !flags.flag(230)) event = 230;
    if (selection.mode == 1 && selection.chosen == 1 && !flags.flag(240)) {
        event = 10;
        flags.setFlag(621, true);
    }
}

} // namespace spectrobes::planet_selection
