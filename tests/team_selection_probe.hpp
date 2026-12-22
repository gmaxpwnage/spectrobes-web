#pragma once

#include <memory>
#include <vector>

#include "../game/battle/team_selection.hpp"

namespace team_selection_test {

using namespace spectrobes;
using battle::TeamSelection;
using Input = TeamSelection::Input;

inline void testTeamSelection() {
    SpectrobeStorage storage;
    auto stored = [&](unsigned i, uint16_t species, uint16_t hp, uint8_t location = 0) {
        storage[i].species = species;
        storage[i].hp = hp;
        storage[i].flags = 1;
        storage[i].location = location;
    };
    stored(0, 101, 50), stored(1, 201, 60), stored(2, 1, 20), stored(3, 102, 0), stored(4, 2, 20, 8);
    TeamSelection screen(storage, false, false);
    std::vector<TeamSelection::Sound> sounds;
    auto play = [&](Input input = {}) { screen.update(input, [&](auto sound) { sounds.push_back(sound); }); };
    auto drag = [&](int x, int y, int toX, int toY) {
        play({true, false, x, y});
        play({false, false, toX, toY});
        play({false, true, toX, toY});
    };
    auto wait = [&] {
        while (!screen.page()) play();
        play();
    };
    wait();
    assert(screen.page() == TeamSelection::grown && screen.inList(TeamSelection::grown, 1) == 0);

    // Nobody is in the team yet, so leaving needs an answer. No is the default.
    play({false, false, 0, 0, false, true});
    assert(screen.message() == TeamSelection::Message::emptyTeam && !screen.yes());
    play({false, false, 0, 0, true});
    assert(screen.message() == TeamSelection::Message::none && !screen.closed());

    // The first Spectrobe goes to the first place. The others move up.
    drag(72, 94, 20, 20);
    assert(screen.inCell(0) == 0 && screen.inList(TeamSelection::grown, 1) == 1 && !(storage[0].flags & 1));
    // A fainted one can join but its place cannot be given to another.
    drag(120, 94, 60, 20);
    assert(screen.inCell(1) == 3);
    drag(72, 94, 60, 20);
    assert(screen.inCell(1) == 3 && screen.message() == TeamSelection::Message::fainted);
    play({false, false, 0, 0, false, false, false, false, true});
    // The first cell of the list takes a Spectrobe out of the team.
    drag(20, 20, 24, 94);
    assert(screen.inCell(0) == TeamSelection::none && screen.inList(TeamSelection::grown, 1) == 0);

    // The only child has to stay once it is in its place.
    play({true, false, 150, 8});
    wait();
    assert(screen.page() == TeamSelection::children && screen.inList(TeamSelection::children, 1) == 2);
    drag(72, 94, 60, 30);
    assert(screen.inCell(TeamSelection::childPlace) == 2 && screen.hasChild());
    drag(60, 30, 24, 94);
    assert(screen.message() == TeamSelection::Message::keepChild);
    play({true, false, 0, 0});
    play({true, false, 230, 10});
    assert(screen.closed() && sounds.back() == TeamSelection::Sound::leave);
    screen.store();
    assert(storage[2].location == 1 && storage[3].location == 3 && storage[0].location == 0 && storage[4].location == 8);
}

#ifdef REFERENCE_TEST
struct Screen {
    SpectrobeStorage storage;
    std::unique_ptr<TeamSelection> selection;
    std::vector<uint8_t> sounds;
};

extern "C" Screen* teamCreate(const void* records, int tutorial, int childInParty) {
    auto* screen = new Screen;
    std::memcpy(screen->storage.data(), records, sizeof screen->storage);
    screen->selection = std::make_unique<TeamSelection>(screen->storage, bool(tutorial), bool(childInParty));
    return screen;
}
extern "C" void teamDestroy(Screen* screen) { delete screen; }
// Pressed, released, x, y, accept, back, left, right, any key. Returns the number of sounds.
extern "C" int teamUpdate(Screen* screen, const int* in, uint8_t* sounds) {
    screen->sounds.clear();
    screen->selection->update({bool(in[0]), bool(in[1]), in[2], in[3], bool(in[4]), bool(in[5]), bool(in[6]), bool(in[7]), bool(in[8])},
                              [&](auto sound) { screen->sounds.push_back(uint8_t(sound)); });
    std::copy(screen->sounds.begin(), screen->sounds.end(), sounds);
    return int(screen->sounds.size());
}
extern "C" void teamRead(const Screen* screen, int* out) {
    const auto& s = *screen->selection;
    const bool asking = s.message() == TeamSelection::Message::emptyTeam;
    for (int value : {s.page() ? int(*s.page()) : 2, int(s.dragging()), int(s.target().valid), int(s.closed()),
                      int(s.message() != TeamSelection::Message::none), int(asking && s.yes()), s.scroll(), s.cursor().x,
                      s.cursor().y, int(s.cursor().cell), int(s.selectedEntry()), s.selectedPlace() ? int(*s.selectedPlace()) : 300,
                      s.selectedInList(), s.described(), int(s.hasChild()), s.target().valid ? int(s.target().cell) : 0,
                      s.target().valid ? int(s.target().entry) : 0})
        *out++ = value;
    for (unsigned cell = 0; cell < TeamSelection::cells; ++cell) *out++ = s.inCell(cell);
}
extern "C" void teamLists(const Screen* screen, int* out) {
    for (auto page : {TeamSelection::grown, TeamSelection::children})
        for (unsigned i = 0; i <= TeamSelection::listSize; ++i) *out++ = screen->selection->inList(page, i);
}
extern "C" void teamRecords(const Screen* screen, void* out) { std::memcpy(out, screen->storage.data(), sizeof screen->storage); }
extern "C" void teamStore(Screen* screen) { screen->selection->store(); }
#endif

} // namespace team_selection_test
