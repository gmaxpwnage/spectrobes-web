// The pictures of the tournament over the wireless link (overlay 7).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/wireless/tournament_pictures.hpp"
#include "screen_probe.hpp"

namespace tournament_pictures_test {
using P = spectrobes::TournamentPictures;

inline void testTournamentPictures() {
    P::View v;
    v.members = 0b1111, v.linked = 0b110, v.shared[1] = v.shared[2] = 42;
    assert(v.places() == 2 && v.agreed(42));
    v.shared[2] = 41;
    assert(!v.agreed(42));
    assert(P::sprites(P::Screen::waitingList, true).size() == 61 && P::sprites(P::Screen::ceremony, true).size() == 10);
    const auto link = P::sprites(P::Screen::link, false, -1, 5);
    assert(link[4].data == 10 && link[8].data == 5);
    // A closed step takes its sprites along. Those without a picture stay hidden.
    spectrobes::sprites::Sprite s;
    s.bytes48[0] = 1;
    v.open = false;
    struct Events { void sound(int) {} } events;
    P::update(0x020CB018, s, v, [](uint32_t) { return 0u; }, events);
    assert(s.flags == 3);
}
} // namespace tournament_pictures_test

#ifdef REFERENCE_TEST
namespace tournament_pictures_test {
struct Events {
    screen_test::Engine& e;
    void sound(int s) { e.log(16, 1, s); }
};
struct Memory {
    const uint8_t* ram;
    template <class T> T get(uint32_t at) const { T v; std::memcpy(&v, ram + (at - 0x02000000), sizeof v); return v; }
};
inline int panel(const spectrobes::list_screen::Panel& p, int* out) {
    int* const first = out;
    for (int v : {int(p.layer), int(p.tile), int(p.lines), int(p.columns), int(p.mode), int(p.x), int(p.y)}) *out++ = v;
    return int(out - first);
}
}
extern "C" {
// state from scene+4944, `work` holds the 36 bytes that differ between the steps
int tournamentPicture(int kind, uint32_t callback, uint8_t* item, uint8_t* state, const uint8_t* ram, uint8_t* buffers, uint32_t* out, uint8_t* scene) {
    using namespace tournament_pictures_test;
    screen_test::Engine engine{ram, buffers, out};
    const Memory m{ram};
    const auto get = [&](unsigned at) { int32_t v; std::memcpy(&v, state + (at - 4944), 4); return v; };
    const auto set = [&](unsigned at, int32_t v) { std::memcpy(state + (at - 4944), &v, 4); };
    const auto half = [&](unsigned at) { uint16_t v; std::memcpy(&v, scene + (at - 1560), 2); return v; };
    const auto word = [&](uint32_t at) { return m.get<uint32_t>(at); };
    constexpr uint32_t save = 0x02230000, work = 0x02210000;
    P::View v;
    v.scroll = get(4944), v.barAt = get(4952), v.pen = get(4956), v.podium = {get(4960), get(4964), get(4968)}, v.podiumFull = get(4972) & 0xFFFF;
    v.page = get(4976), v.yes = get(4980);
    v.open = half(1560) | half(1562), v.step = half(1580), v.command = half(4770), v.linked = half(4772);
    for (unsigned i = 1; i < 16; ++i) v.shared[i] = half(4770 + 4 * i);
    v.x = m.get<uint16_t>(0x02089BE4), v.y = m.get<uint16_t>(0x02089BE6), v.pressed = m.get<uint16_t>(0x02089BD6) & 4;
    const bool podium = callback < 0x020AA000;
    v.guest = int(word(work + (podium ? 9600 : 4))), v.row = int(word(work + (podium ? 9604 : 8))), v.seated = int(word(work)), v.cleared = word(work + 10472) != 0;
    v.minutes = int(word(work + 18188)), v.seconds = int(word(work + 18192)), v.frames = int(word(work + 18196));
    v.round = m.get<int8_t>(save + 5757), v.members = m.get<uint16_t>(save + 5758), v.playing = m.get<uint16_t>(save + 6400);
    v.reported = m.get<uint16_t>(save + 6402), v.late = m.get<uint16_t>(save + 6404), v.own = m.get<uint16_t>(save + 6406);
    for (unsigned i = 0; i < 16; ++i) {
        v.table[i] = int(word(save + 6408 + 4 * i));
        v.entrants[i] = {m.get<uint16_t>(save + 5790 + 36 * i), m.get<uint16_t>(save + 5792 + 36 * i)};
    }
    v.signal = int(word(0x02290000));
    spectrobes::sprites::Sprite s;
    std::memcpy(&s, item, sizeof s);
    Events events{engine};
    if (kind) P::place(callback, s, word);
    else P::update(callback, s, v, word, events);
    std::memcpy(item, &s, sizeof s);
    set(4944, v.scroll), set(4952, v.barAt);
    return engine.count;
}
int tournamentSprites(int screen, int english, int rank, int pair, int first, int* out) {
    using P = tournament_pictures_test::P;
    int count = 0;
    for (const auto& r : P::sprites(P::Screen(screen), english, rank, pair)) {
        if (!first && P::leaves(r) && P::Screen(screen) == P::Screen::tableOrganiser) continue;
        *out++ = r.upper, *out++ = r.x, *out++ = r.y, *out++ = int(r.look), *out++ = int(r.update), *out++ = int(r.data), *out++ = int(r.setup), ++count;
    }
    return count;
}
int tournamentFiles(int screen, int placed, int* out) {
    using P = tournament_pictures_test::P;
    const auto all = P::files(P::Screen(screen), placed);
    for (const auto& f : all) *out++ = f.number, *out++ = int(f.to), *out++ = f.layer;
    return int(all.size());
}
int tournamentTexts(int screen, int last, int* out) {
    using P = tournament_pictures_test::P;
    const auto all = P::texts(P::Screen(screen), last);
    for (const auto& t : all) *out++ = t.message, *out++ = t.count, out += tournament_pictures_test::panel(t.panel, out);
    return int(all.size());
}
void tournamentName(int layer, int place, int* out) { tournament_pictures_test::panel(tournament_pictures_test::P::name(layer, place), out); }
uint32_t tournamentRoutine(int screen) { return tournament_pictures_test::P::routines[unsigned(screen)]; }
}
#endif
