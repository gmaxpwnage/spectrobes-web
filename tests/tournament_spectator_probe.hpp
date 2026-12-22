#pragma once

#include <cassert>
#include <vector>

#include "../game/tournament_spectator.hpp"
#include "link_record_bytes.hpp"

namespace tournament_spectator_test {

using spectrobes::LinkRecord;
using spectrobes::LinkShared;
using spectrobes::TournamentSpectator;

// Sounds, requests from 100 and the table at 500 plus its page with what was reported.
struct Host {
    std::vector<int> events;
    void sound(int number) { events.push_back(number); }
    void request(TournamentSpectator::Request request) { events.push_back(100 + int(request)); }
    void drawTable(int page, uint16_t reported) { events.insert(events.end(), {500 + page, reported}); }
};

inline void testTournamentSpectator() {
    LinkRecord record;
    record.startMembers = 0b11111, record.seated = 0b11110;
    TournamentSpectator spectator(record, 1);
    Host host;
    std::array<LinkShared, 16> shared{};
    for (auto& station : shared) station.state = TournamentSpectator::idle;
    spectator.update(false, shared, host);
    spectator.receive(3, 1, 7);
    host.events.clear();
    spectator.update(false, shared, host);
    assert(host.events == std::vector<int>({501, 0b1000}) && spectator.published().linked == 0b1000);
    assert(record.entrants[3].counters[0] == 7 && record.entrants[3].counters[1] == 1);
    shared[0].state = TournamentSpectator::next;
    spectator.update(false, shared, host);
    for (int i = 0; i < 42; ++i) spectator.update(false, shared, host);
    assert(spectator.exit() == TournamentSpectator::Exit::nextRound && record.startMembers == 0b01001);
}

} // namespace tournament_spectator_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct TournamentSpectatorCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::TournamentSpectator spectator;
    TournamentSpectatorCase(const uint8_t* save, uint32_t saveAt, int page)
        : LinkSaveBytes(save, saveAt), record(read(save)), spectator(record, page) {}
};

extern "C" {

__declspec(dllexport) TournamentSpectatorCase* spectatorCreate(const uint8_t* save, uint32_t saveAt, int page, int top, int bottom) {
    auto* visit = new TournamentSpectatorCase(save, saveAt, page);
    visit->spectator.setBrightness(top, bottom);
    return visit;
}
__declspec(dllexport) void spectatorDestroy(TournamentSpectatorCase* visit) { delete visit; }
__declspec(dllexport) void spectatorReceive(TournamentSpectatorCase* visit, int slot, int won, int score) {
    visit->spectator.receive(uint16_t(slot), uint16_t(won), uint16_t(score));
}
__declspec(dllexport) int spectatorUpdate(TournamentSpectatorCase* visit, int turn, const uint16_t* states, int* events, int* out,
                                          uint8_t* save) {
    tournament_spectator_test::Host host;
    std::array<spectrobes::LinkShared, 16> shared;
    for (unsigned i = 0; i < 16; ++i) shared[i] = {states[2 * i], states[2 * i + 1]};
    visit->spectator.update(turn != 0, shared, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& spectator = visit->spectator;
    const int values[]{int(spectator.step()), spectator.result(), int(spectator.exit()), spectator.leaveTimer(), spectator.page(),
                       spectator.lastReported(), spectator.published().state, spectator.published().linked,
                       spectator.screenBrightness(0), spectator.screenBrightness(1)};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    return int(host.events.size());
}

}

#endif
