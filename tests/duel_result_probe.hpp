// The score board of a one-on-one wireless game (overlay 7).
#pragma once

#include <cassert>
#include <cstring>
#include <iterator>
#include <vector>

#include "../game/wireless/duel_result.hpp"
#include "screen_probe.hpp"

namespace duel_result_test {
using D = spectrobes::DuelResult;

// Requests, a guest's kind from 200, the player limit from 300 and the end of the waiting sign, 400
struct LinkHost {
    std::vector<int> events;
    void request(spectrobes::DuelSetup::Request request) { events.push_back(int(request)); }
    void joining(uint16_t kind) { events.push_back(200 + kind); }
    void playerLimit(int limit) { events.push_back(300 + limit); }
    void hideWaiting() { events.push_back(400); }
};
inline void testLink() {
    using Exit = D::Link::Exit;
    spectrobes::LinkRecord record;
    record.wirelessOn = record.linkOpen = 1;
    LinkHost host;
    D::Link link;
    link.join(record, true, 7, 0, 0, host);
    assert(record.kind == 7 && link.left == 1799 && !link.forward && host.events.size() == 5);
    link.join(record, true, 5, D::linkedShown, 0, host);
    assert(link.shown == D::linkedShown && !link.forward);
    link.join(record, true, 5, D::linkedShown, D::linkedShown, host);
    assert(link.forward && host.events.back() == 400);
    D::Link end;
    end.leave(record, false, D::Again::end, 1, true, host);
    assert(!record.wirelessOn && !end.forward);
    end.leave(record, false, D::Again::end, 0, true, host);
    assert(end.forward && end.exit == Exit::menu);
    D::Link lost;
    lost.left = 0;
    lost.join(record, false, 5, 0, 0, host);
    assert(lost.exit == Exit::gaveUp && !record.linkOpen && !lost.forward);
}

struct Host {
    int marks = 0, sounds = 0, messages = 0, restored = 0;
    void mark(int, int) { ++marks; }
    void sound(int) { ++sounds; }
    void message(int) { ++messages; }
    void drawHealth() {}
    void restorePlayer() { ++restored; }
};

inline void testDuelResult() {
    Host host;
    D d;
    d.winner = 1, d.outcome = D::won, d.needed = 2;
    int frames = 1;
    while (!d.award(host)) ++frames;
    assert(frames == 180 && host.marks == 1 && host.messages == 1 && d.wins[1] == 1);
    assert(d.shows(true) == D::ready && !d.wait(D::ready, D::linkedShown, host) && d.wait(D::ready, D::watching, host));
    d.teams[0][0] = {D::Member::spectrobe, 5, 0, 100, 1};
    while (!d.heal(host)) {}
    assert(d.teams[0][0].health == 100 && host.restored == 1);
    assert(d.next(true) == 0x020E4F00 && d.round == 1);
    d.wins[1] = 2;
    assert(d.next(false) == 0x020E4F84);
    D::Again again;
    assert(!again.choose({true, 60, 165, 0}, host) && again.yes && again.choose({true, 60, 165, 0}, host) == D::againShown);
    assert(again.follow(D::endShown, true, host) && again.answer == D::Again::end);
    testLink();
}
} // namespace duel_result_test

#ifdef REFERENCE_TEST
namespace prize_test {
struct Host {
    int* out;
    const uint8_t* rows;
    void camera(const spectrobes::SceneCamera& c) {
        const auto& l = c.lens;
        for (int v : {int(c.type), l.sine, l.cosine, l.aspect, l.nearZ, l.farZ, l.scale,
                      c.eye.x, c.eye.y, c.eye.z, c.target.x, c.target.y, c.target.z, c.up.x, c.up.y, c.up.z})
            *out++ = v;
    }
    spectrobes::Bytes item(int id) {
        *out++ = id;
        return {rows + 80 * (id - 1), 80};
    }
    void place(const spectrobes::EquipmentModel& m, int scale, int x) {
        *out++ = m.model;
        *out++ = m.texture;
        *out++ = scale;
        *out++ = x;
        for (auto value : m.tracks) *out++ = value;
        for (auto value : m.start) *out++ = value;
    }
};
}
extern "C" int duelPrize(int result, int guard, int armor, const uint8_t* rows, int* out) {
    prize_test::Host host{out, rows};
    spectrobes::DuelResult::prize(result, guard, armor, host);
    return int(host.out - out);
}
namespace duel_result_test {
struct Log {
    int* out;
    int count = 0;
    void add(int a, int b = 0, int c = 0) { out[count++] = a, out[count++] = b, out[count++] = c; }
    void mark(int player, int number) {
        const auto r = D::mark(kind, player, number);
        add(1, r.x, r.y), add(2, int(r.look), int(r.update));
    }
    void sound(int s) { add(3, s); }
    void message(int m) { add(4, m), add(1, D::waitingSign.x, D::waitingSign.y), add(2, int(D::waitingSign.look), int(D::waitingSign.update)); }
    void drawHealth() { add(5); }
    void restorePlayer() { add(6); }
    int kind;
};
inline std::array<D::Team, 2> teams(const int* v) {
    std::array<D::Team, 2> all{};
    for (auto& team : all)
        for (auto& m : team) m = {uint16_t(v[0]), uint16_t(v[1]), uint16_t(v[2]), uint16_t(v[3]), uint16_t(v[4])}, v += 5;
    return all;
}
inline int panel(const spectrobes::list_screen::Panel& p, int* out) {
    int* const first = out;
    for (int v : {int(p.layer), int(p.tile), int(p.lines), int(p.columns), int(p.paper), int(p.mode), int(p.x), int(p.y)}) *out++ = v;
    return int(out - first);
}
inline int put(const std::vector<D::Record>& all, int* out) {
    for (const auto& r : all) *out++ = r.lower, *out++ = r.x, *out++ = r.y, *out++ = int(r.look), *out++ = int(r.update), *out++ = int(r.data);
    return int(all.size());
}
}
extern "C" {
// v: wins (2), needed, round, kind, outcome, winner, hosted, timer, then the teams
int duelResultStep(int step, int* v, int a, int b, int* out) {
    using namespace duel_result_test;
    D d;
    d.wins = {int8_t(v[0]), int8_t(v[1])}, d.needed = v[2], d.round = v[3], d.kind = v[4], d.outcome = uint16_t(v[5]), d.winner = v[6], d.hosted = v[7], d.timer = v[8];
    d.teams = teams(v + 9);
    Log log{out, 0, d.kind};
    if (step == 0 && d.award(log)) log.add(9);
    if (step == 1 && d.wait(uint16_t(a), uint16_t(b), log)) log.add(9);
    if (step == 2 && d.heal(log)) log.add(9);
    if (step == 3) if (const uint32_t program = d.next(a)) log.add(7, int(program));
    if (step == 4) log.add(8, d.shows(a));
    v[0] = d.wins[0], v[1] = d.wins[1], v[3] = d.round, v[8] = d.timer;
    for (unsigned i = 0; i < 6; ++i) v[11 + 5 * i] = d.teams[i / 3][i % 3].health;
    return log.count;
}
int duelResultAgain(int pressed, int x, int y, int keys, int* yes, int shown, int waits, int* answer, int* out) {
    using namespace duel_result_test;
    D::Again again;
    again.yes = *yes, again.answer = D::Again::Answer(*answer);
    Log log{out, 0, 0};
    if (const int now = again.choose({pressed != 0, x, y, uint16_t(keys)}, log)) log.add(8, now);
    if (again.follow(uint16_t(shown), waits, log)) log.add(9);
    *yes = again.yes, *answer = again.answer;
    return log.count;
}
// v: left, shown, choice, kind, linkOpen, wirelessOn, then answer, wireless, alone, first, second.
// Afterward v[6..8] have the exit, whether the step is over and the next program.
int duelResultLink(int step, int hosting, int* v, int* out) {
    using namespace duel_result_test;
    spectrobes::LinkRecord record;
    D::Link link;
    link.left = v[0], link.shown = uint16_t(v[1]), record.choice = unsigned(v[2]), record.kind = uint16_t(v[3]);
    record.linkOpen = v[4], record.wirelessOn = v[5];
    LinkHost host;
    if (step) link.leave(record, hosting != 0, v[6], v[7], v[8] != 0, host);
    else link.join(record, hosting != 0, v[7], uint16_t(v[9]), uint16_t(v[10]), host);
    const int after[]{link.left, link.shown, int(record.choice), record.kind, record.linkOpen, record.wirelessOn,
                      int(link.exit), link.forward, int(link.program)};
    std::copy(std::begin(after), std::end(after), v);
    std::copy(host.events.begin(), host.events.end(), out);
    return int(host.events.size());
}
int duelResultSprites(int what, const int* v, int own, int* out) {
    using namespace duel_result_test;
    if (what == 0) {
        D d;
        d.wins = {int8_t(v[0]), int8_t(v[1])}, d.kind = v[4];
        return put(d.board(), out);
    }
    if (what == 1) return put(D::members(teams(v + 9), own), out);
    if (what == 2) return put({D::verdict(uint16_t(v[5]))[0], D::verdict(uint16_t(v[5]))[1]}, out);
    return put({D::answerCursor, D::waitingSign}, out);
}
void duelResultUpdate(int what, uint8_t* item, int open, int yes, const int* v) {
    using namespace duel_result_test;
    spectrobes::sprites::Sprite s;
    std::memcpy(&s, item, sizeof s);
    if (what) D::updateCursor(s, open, yes);
    else D::updateDefeated(s, open, teams(v));
    std::memcpy(item, &s, sizeof s);
}
void duelResultHealth(const int* v, int own, const uint8_t* ram, uint16_t* map) {
    using namespace duel_result_test;
    D::drawHealth(teams(v), own, [&](uint32_t at) { uint16_t h; std::memcpy(&h, ram + (at - 0x02000000), 2); return h; }, [&](int at, uint16_t tile) { map[at] = tile; });
}
int duelResultFiles(int question, int* out) {
    using namespace duel_result_test;
    int count = 0;
    const auto add = [&](const D::File& f) { *out++ = f.number, *out++ = f.tiles, *out++ = f.layer, ++count; };
    if (question) for (const auto& f : D::questionFiles) add(f);
    else {
        for (const auto& f : D::files) add(f);
        add(D::lastFile);
    }
    return count;
}
void duelResultPanel(int which, int name, int own, int* out) {
    using namespace duel_result_test;
    panel(which == 0 ? D::upperName(name, own) : which == 1 ? D::lowerName(name) : D::message, out);
}
void duelResultPlace(int place, int* out) {
    using namespace duel_result_test;
    *out++ = D::places[unsigned(place)].nameTile, *out++ = D::palette(place), *out++ = D::partnerName;
    for (int i = 0; i < 4; ++i) *out++ = D::portraitTile(place, i);
}
}
#endif
