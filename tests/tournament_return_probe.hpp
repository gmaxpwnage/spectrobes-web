// A pair's way back to the organiser of a wireless game of 16 (overlay 7, program 020E4EE8).
#pragma once

#include <cassert>
#include <cstring>
#include <iterator>
#include <vector>

#include "../game/wireless/tournament_return.hpp"

namespace tournament_return_test {
using spectrobes::Beacon;
using spectrobes::LinkRecord;
using R = spectrobes::TournamentReturn;

// Requests, 20 the scan, 21 its end, 22 what it tells the organiser: kind, report and limit, 23 texts
struct Host {
    std::vector<int> events;
    void request(R::Request request) { events.push_back(int(request)); }
    void scan() { events.push_back(20); }
    void stopScan() { events.push_back(21); }
    void present(int kind, R::Report report, int limit) { events.insert(events.end(), {22, kind, report.number, report.outcome, limit}); }
    void message(int title, int text) { events.insert(events.end(), {23, title, text}); }
};

inline void testTournamentReturn() {
    const auto walk = [](bool closing, int round, LinkRecord& record) {
        record.hosted = 1, record.ownNumber = 3;
        R pair(record, 1);
        Host host;
        pair.update(5, true, 0, 0, 2, host), pair.update(5, true, 0, 0, 2, host);
        pair.update(5, true, R::partShown, 0, 2, host);
        assert(pair.step() == R::Step::parting && pair.shown() == R::partShown);
        pair.update(5, true, R::partShown, R::partShown, 2, host);
        pair.update(5, false, 0, 0, 2, host), pair.update(1, true, 0, 0, 2, host);
        assert(pair.step() == R::Step::searching && pair.linkTimer() == R::linkWait);
        pair.update(1, true, 0, 0, 2, host);
        Beacon beacon;
        beacon.bytes[Beacon::flagsAt] = 1, beacon.bytes[Beacon::gameAt] = Beacon::spectrobes;
        pair.hear(beacon);
        assert(!pair.organiserFound());
        beacon.bytes[Beacon::gameAt] = R::organiserGame, beacon.bytes[Beacon::choiceAt] = closing;
        beacon.bytes[Beacon::stateAt] = uint8_t(round);
        pair.hear(beacon);
        pair.update(2, true, 0, 0, 2, host), pair.update(1, true, 0, 0, 2, host), pair.update(1, true, 0, 0, 2, host);
        pair.update(5, true, 0, 0, 2, host);
        return pair.step();
    };
    LinkRecord record;
    assert(walk(false, 2, record) == R::Step::watching && !record.linkOpen);
    assert(walk(true, 2, record) == R::Step::joining && record.linkOpen == R::lostLink);
    record.linkOpen = 0;
    assert(walk(false, 3, record) == R::Step::joining && record.linkOpen == R::lostLink);
}
} // namespace tournament_return_test

#ifdef REFERENCE_TEST
struct TournamentReturnCase {
    using LinkRecord = spectrobes::LinkRecord;
    using R = spectrobes::TournamentReturn;
    LinkRecord record;
    R pair;
    TournamentReturnCase(int hosted, int number, int outcome)
        : record(make(hosted, number)), pair(record, uint16_t(outcome)) {}
    static LinkRecord make(int hosted, int number) {
        LinkRecord record;
        record.hosted = uint16_t(hosted), record.ownNumber = uint16_t(number), record.reported = record.timedOut = 9;
        return record;
    }
};
extern "C" {
TournamentReturnCase* returnCreate(int hosted, int number, int outcome) { return new TournamentReturnCase(hosted, number, outcome); }
void returnDestroy(TournamentReturnCase* visit) { delete visit; }
void returnHear(TournamentReturnCase* visit, const uint8_t* bytes) {
    spectrobes::Beacon beacon;
    std::memcpy(beacon.bytes.data(), bytes, beacon.bytes.size());
    visit->pair.hear(beacon);
}
int returnUpdate(TournamentReturnCase* visit, int wireless, int alone, int first, int second, int round, int* events, int* out) {
    tournament_return_test::Host host;
    auto& pair = visit->pair;
    pair.update(wireless, alone != 0, uint16_t(first), uint16_t(second), round, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const int values[]{int(pair.step()), int(pair.exit()), pair.linkTimer(), pair.shown(), pair.late(), pair.organiserFound(),
                       visit->record.linkOpen, visit->record.reported, visit->record.timedOut};
    std::copy(std::begin(values), std::end(values), out);
    return int(host.events.size());
}
}
#endif
