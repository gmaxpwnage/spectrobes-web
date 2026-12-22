#pragma once

#include <cassert>
#include <vector>

#include "../game/library_sort.hpp"
#include "../game/tournament_organiser.hpp"
#include "link_record_bytes.hpp"

namespace tournament_organiser_test {

using spectrobes::LinkRecord;
using spectrobes::LinkShared;
using spectrobes::TournamentOrganiser;

// Sounds, requests from 100, the beacon at 200, a report at 300, the table at
// 500 plus its page and the list at 600 plus its scroll, each with its words.
struct Host {
    std::vector<int> events;
    bool taken = true;
    void sound(int number) { events.push_back(number); }
    void request(TournamentOrganiser::Request request) { events.push_back(100 + int(request)); }
    void announce(const TournamentOrganiser::Beacon& beacon) { events.insert(events.end(), {200, beacon.closing, beacon.round}); }
    bool send(const TournamentOrganiser::Report& report) {
        events.insert(events.end(), {300, report.slot, report.won, report.score});
        return taken;
    }
    void drawTable(int page, uint16_t marked) { events.insert(events.end(), {500 + page, marked}); }
    void drawList(int scroll, uint16_t reported) { events.insert(events.end(), {600 + scroll, reported}); }
};

inline void testTournamentOrganiser() {
    // The quicksort keeps the order its steps leave among equal items.
    std::array<int, 5> items{3, 1, 2, 1, 0};
    spectrobes::librarySort(items.data(), 5, [](int a, int b) { return a - b; });
    assert((items == std::array<int, 5>{0, 1, 1, 2, 3}));

    LinkRecord record;
    record.members = record.startMembers = 0b1111;
    record.seated = 0b0110;
    for (int i = 0; i < 16; ++i) record.entrants[i].slot = uint16_t(i), record.entrants[i].seed = uint16_t(16 - i);
    record.guestOrder = {1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    TournamentOrganiser organiser(record, {});
    Host host;
    std::array<LinkShared, 16> shared{};
    for (auto& station : shared) station.state = TournamentOrganiser::idle;
    organiser.update({}, 0b1111, true, shared, host);
    assert(organiser.step() == TournamentOrganiser::Step::running);
    // Slot 2 reports a win: it is passed on to the first guest, and the ranking puts it first.
    record.reported = 0b100, record.entrants[2].counters = {3, 1};
    host.events.clear();
    organiser.update({}, 0b1111, true, shared, host);
    assert(host.events == std::vector<int>({300, 2, 1, 3, 500, 0b0110, 600, 0xFFFB}));
    assert(record.guestOrder[0] == 2 && record.entrants[2].seed == 3 && organiser.sending());
    // Too early to close the round; after two minutes with three stations it closes.
    TournamentOrganiser::Input close{};
    close.pressed = true, close.x = 130, close.y = 10;
    organiser.update(close, 0b1111, true, shared, host);
    assert(organiser.held() == 0);
    organiser.setClock(2, 0, 0);
    host.events.clear();
    organiser.update(close, 0b1111, true, shared, host);
    assert(organiser.held() == 6 && record.timedOut == 0b010 && host.events[0] == 101 && host.events[1] == 200);
}

} // namespace tournament_organiser_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct TournamentOrganiserCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::TournamentOrganiser organiser;
    static spectrobes::LinkRecord withOrder(const LinkSaveBytes& bytes) {
        auto record = read(bytes.bytes.data());
        bytes.readOrder(record);
        return record;
    }
    TournamentOrganiserCase(const uint8_t* save, uint32_t saveAt, const spectrobes::TournamentOrganiser::Carried& carried)
        : LinkSaveBytes(save, saveAt), record(withOrder(*this)), organiser(record, carried) {}
};

extern "C" {

// `carried`: the page, the scroll, the scroll drawn and the bar; then the two screens' brightness.
__declspec(dllexport) TournamentOrganiserCase* organiserCreate(const uint8_t* save, uint32_t saveAt, const int* carried) {
    auto* visit = new TournamentOrganiserCase(save, saveAt, {carried[0], carried[1], carried[2], carried[3]});
    visit->organiser.setBrightness(carried[4], carried[5]);
    return visit;
}
__declspec(dllexport) void organiserDestroy(TournamentOrganiserCase* visit) { delete visit; }
// A result comes in: the slot's bit and its counters.
__declspec(dllexport) void organiserReport(TournamentOrganiserCase* visit, int slot, int score, int won) {
    visit->record.reported |= uint16_t(1u << slot);
    visit->record.entrants[slot].counters = {uint16_t(score), uint16_t(won)};
}
__declspec(dllexport) void organiserSent(TournamentOrganiserCase* visit) { visit->organiser.sendDone(); }
__declspec(dllexport) void organiserClock(TournamentOrganiserCase* visit, int minutes, int seconds, int frames) {
    visit->organiser.setClock(minutes, seconds, frames);
}
// `in`: pressed, held, x, y, L or R, the linked stations, whether the library takes data and whether it takes the report.
__declspec(dllexport) int organiserUpdate(TournamentOrganiserCase* visit, const int* in, const uint16_t* states, int* events, int* out,
                                          uint8_t* save) {
    using spectrobes::TournamentOrganiser;
    tournament_organiser_test::Host host;
    host.taken = in[7] != 0;
    std::array<spectrobes::LinkShared, 16> shared;
    for (unsigned i = 0; i < 16; ++i) shared[i] = {states[2 * i], states[2 * i + 1]};
    TournamentOrganiser::Input input;
    input.pressed = in[0] != 0, input.held = in[1] != 0, input.x = in[2], input.y = in[3], input.turn = in[4] != 0;
    visit->organiser.update(input, uint16_t(in[5]), in[6] != 0, shared, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& organiser = visit->organiser;
    const auto clock = organiser.clock();
    const int values[]{int(organiser.step()), organiser.result(), int(organiser.exit()), organiser.leaveTimer(), organiser.held(),
                       organiser.page(), organiser.scroll(), organiser.drawnScroll(), organiser.bar(), organiser.sending(),
                       organiser.lastReported(), clock[0], clock[1], clock[2], organiser.published().state,
                       organiser.published().linked, organiser.screenBrightness(0), organiser.screenBrightness(1)};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    return int(host.events.size());
}

}

#endif
