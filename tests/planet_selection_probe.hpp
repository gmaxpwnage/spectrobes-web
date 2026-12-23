#pragma once

#include <array>
#include <cassert>
#include "../game/planets/planet_selection.hpp"

namespace planet_selection_test {
namespace ps = spectrobes::planet_selection;

struct Flags {
    std::array<uint32_t, 20> bits{};
    bool flag(unsigned id) const { return bits[id/32] >> (id%32) & 1; }
    void setFlag(unsigned id, bool value) {
        if (value) bits[id/32] |= 1u << (id%32);
        else bits[id/32] &= ~(1u << (id%32));
    }
};

inline void testPlanetSelection() {
    ps::Selection selection;
    ps::Visit visit;
    spectrobes::Location location;
    location.scene = 0;
    ps::enter(selection, visit, location, 0x3300);
    assert(selection.planet == 1 && selection.row == 0 && selection.column == 1);
    assert(visit.fromHome && location.scene == 12 && location.previous == 0 && selection.pointed == -1);
    ps::enter(selection, visit, location, 0x2200);
    assert(selection.planet == 2 && selection.row == 1 && selection.column == 0 && !visit.fromHome);
    ps::enter(selection, visit, location, 0x8123);  // no such planet or place
    assert(selection.planet == 2 && selection.row == 1);

    ps::begin(selection, 152);
    assert(selection.state == 17 && selection.planet == 3 && selection.mode == 2);
    ps::begin(selection, 7);
    assert(selection.state == 0);

    Flags flags;
    uint16_t event = 40;
    visit.fromHome = true;
    ps::leave(selection, visit, location, event, flags);
    assert(event == 153 && location.scene == 0 && location.previous == 12);

    flags.setFlag(153, true);
    flags.setFlag(196, true);
    event = 618;
    visit.fromHome = false;
    selection.mode = selection.chosen = 1;
    ps::leave(selection, visit, location, event, flags);
    assert(event == 10 && location.scene == 14 && location.flags == 0x1100 && flags.flag(621));
    assert(location.position.x == 0xA0000 && location.position.z == -0x50000);
}

#ifdef REFERENCE_TEST
// Opens the screen on a place from the given scene and returns
// {planet, row, column, fromHome, scene, previous, pointed}; planet, row and
// column start at the values given, as the object keeps what it had.
extern "C" void planetSelectionEnter(int place, int scene, int planet, int row, int column, int* out) {
    ps::Selection selection;
    selection.planet = uint16_t(planet);
    selection.row = uint16_t(row);
    selection.column = uint16_t(column);
    ps::Visit visit;
    spectrobes::Location location;
    location.scene = uint16_t(scene);
    ps::enter(selection, visit, location, uint16_t(place));
    const int values[] = {selection.planet, selection.row, selection.column, visit.fromHome,
                          location.scene, location.previous, selection.pointed};
    for (auto value : values) *out++ = value;
}

// Starts at the given point of the story and returns {state, planet, mode, cursor}.
extern "C" void planetSelectionBegin(int event, int* out) {
    ps::Selection selection;
    selection.planet = selection.mode = selection.cursor = 0x55;
    selection.state = 0x77;
    ps::begin(selection, uint16_t(event));
    const int values[] = {selection.state, selection.planet, selection.mode, selection.cursor};
    for (auto value : values) *out++ = value;
}

// Leaves the screen. flags holds the 20 words at save+8 and is written back;
// location is {flags, scene, previous, x, y, z}. Returns the event.
extern "C" int planetSelectionLeave(int mode, int chosen, int fromHome, uint32_t* flags, int* location, int event) {
    ps::Selection selection;
    selection.mode = uint16_t(mode);
    selection.chosen = uint16_t(chosen);
    ps::Visit visit{fromHome != 0};
    Flags bits;
    for (int i = 0; i < 20; ++i) bits.bits[i] = flags[i];
    spectrobes::Location place;
    place.flags = uint16_t(location[0]);
    place.scene = uint16_t(location[1]);
    place.previous = uint16_t(location[2]);
    place.position = {location[3], location[4], location[5]};
    auto story = uint16_t(event);
    ps::leave(selection, visit, place, story, bits);
    for (int i = 0; i < 20; ++i) flags[i] = bits.bits[i];
    const int values[] = {place.flags, place.scene, place.previous,
                          place.position.x, place.position.y, place.position.z};
    for (auto value : values) *location++ = value;
    return story;
}
#endif

} // namespace planet_selection_test
