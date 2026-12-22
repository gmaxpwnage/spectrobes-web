#pragma once

#include <cassert>
#include <optional>
#include <vector>

#include "../game/tournament_link.hpp"
#include "link_record_bytes.hpp"

namespace tournament_link_test {

using spectrobes::LinkRecord;
using spectrobes::LinkShared;
using spectrobes::TournamentLink;

// Requests from 100; a description at 200 (none) or 201 and its words; a
// guest's kind at 300 (alone) or 301 with its words; the frames at 400.
struct Host {
    std::vector<int> events;
    void request(TournamentLink::Request request) { events.push_back(100 + int(request)); }
    void describe(std::optional<TournamentLink::Words> words) {
        if (!words) events.push_back(200);
        else events.insert(events.end(), {201, words->first, words->second});
    }
    void joining(uint16_t kind, std::optional<TournamentLink::Words> words) {
        if (!words) events.insert(events.end(), {300, kind});
        else events.insert(events.end(), {301, kind, words->first, words->second});
    }
    void configure(const TournamentLink::Frames& frames) {
        events.insert(events.end(), {400, frames.limit});
        events.insert(events.end(), frames.sizes.begin(), frames.sizes.end());
    }
};

inline void testTournamentLink() {
    using Step = TournamentLink::Step;
    LinkRecord record;
    record.seats = {3, 5, 9, 4};
    record.ownNumber = 4;
    record.entrants[9].player.name[0] = 'N', record.entrants[9].counters[0] = 7;
    record.entrants[9].player.address[0] = 0xA9;
    TournamentLink link(record, TournamentLink::Role::player);
    Host host;
    std::array<LinkShared, 16> shared{};
    link.update(false, 1, 1, shared, host);
    // Slot 4 sits beside slot 9 and hosts; its player's name comes first.
    assert(record.hosted == 1 && record.partnerAddress[0] == 0xA9 && record.pairNames[1][0] == 'N' && record.start[4] == 7);
    link.update(false, 7, 1, shared, host);
    assert(record.kind == 11 && host.events == std::vector<int>({200, 400, 2, 4, 0, 1, 0, 1, 100, 107, 108, 102}));
    link.update(false, 5, 0b11, shared, host);
    assert(link.step() == Step::waiting);
    link.update(true, 5, 0b11, shared, host);
    shared[0] = {TournamentLink::go, 0b11};
    shared[1].state = TournamentLink::ready;
    link.update(false, 5, 0b11, shared, host);
    link.update(false, 5, 0b11, shared, host);
    assert(link.exit() == TournamentLink::Exit::next && link.nextProgram() == 0x020E4F00);

    LinkRecord watching;
    watching.ownNumber = 6;
    TournamentLink spectator(watching, TournamentLink::Role::spectator);
    Host other;
    spectator.update(false, 1, 1, shared, other), spectator.update(false, 1, 1, shared, other);
    assert(other.events == std::vector<int>({301, 10, 6, 0xFFFF, 400, 16, 4, 32, 2, 0, 1, 100, 109, 104}));
}

} // namespace tournament_link_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct TournamentLinkCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::TournamentLink link;
    TournamentLinkCase(const uint8_t* save, uint32_t saveAt, int role)
        : LinkSaveBytes(save, saveAt), record(read(save)), link(record, spectrobes::TournamentLink::Role(role)) {}
};

extern "C" {

__declspec(dllexport) TournamentLinkCase* roundLinkCreate(const uint8_t* save, uint32_t saveAt, int role) {
    return new TournamentLinkCase(save, saveAt, role);
}
__declspec(dllexport) void roundLinkDestroy(TournamentLinkCase* visit) { delete visit; }
// `in`: pressed, the wireless state and the linked stations; `states`: each station's state and linked stations.
__declspec(dllexport) int roundLinkUpdate(TournamentLinkCase* visit, const int* in, const uint16_t* states, int* events, int* out,
                                          uint8_t* save) {
    tournament_link_test::Host host;
    std::array<spectrobes::LinkShared, 16> shared;
    for (unsigned i = 0; i < 16; ++i) shared[i] = {states[2 * i], states[2 * i + 1]};
    visit->link.update(in[0] != 0, in[1], uint16_t(in[2]), shared, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& link = visit->link;
    const int values[]{int(link.step()), int(link.exit()), int(link.nextProgram()), link.linkTimer(), link.settleTimer(),
                       link.page(), link.published().state, link.published().linked};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    return int(host.events.size());
}

}

#endif
