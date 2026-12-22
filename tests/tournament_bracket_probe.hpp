#pragma once

#include <cassert>
#include <vector>

#include "../game/tournament_bracket.hpp"
#include "link_record_bytes.hpp"

namespace tournament_bracket_test {

using spectrobes::LinkRecord;
using spectrobes::LinkShared;
using spectrobes::TournamentBracket;

// Sounds, requests from 100, the table drawn at 500 plus its page, the list at 600 plus its scroll.
struct Host {
    std::vector<int> events;
    void sound(int number) { events.push_back(number); }
    void request(TournamentBracket::Request request) { events.push_back(100 + int(request)); }
    void drawTable(int page) { events.push_back(500 + page); }
    void drawList(int scroll) { events.push_back(600 + scroll); }
};

inline void testTournamentBracket() {
    using Step = TournamentBracket::Step;
    LinkRecord record;
    record.startMembers = 0b1111; // The host and three guests: two take part.
    for (int i = 0; i < 16; ++i) record.entrants[i].slot = uint16_t(i);
    record.guestOrder = {1, 2, 3, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    TournamentBracket bracket(record, true);
    Host host;
    std::array<LinkShared, 16> shared{};
    shared[0].linked = 0b1111;
    for (auto& station : shared) station.state = TournamentBracket::idle;
    TournamentBracket::Input idle{}, press{};
    bracket.update(idle, 5, 0b1111, shared, host);
    assert(bracket.step() == Step::arranging && host.events == std::vector<int>({500, 600}));
    // The second guest's row, held and dropped on the button.
    press.pressed = press.held = true, press.x = 150, press.y = 60;
    bracket.update(press, 5, 0b1111, shared, host);
    assert(bracket.held() == TournamentBracket::Drag::row && bracket.picked() == 2 && bracket.cursor() == 1);
    TournamentBracket::Input lifted{};
    lifted.lastX = 120, lifted.lastY = 20;
    bracket.update(lifted, 5, 0b1111, shared, host);
    assert(bracket.published().state == TournamentBracket::seatFirst + 2);
    shared[0].state = bracket.published().state;
    host.events.clear();
    bracket.update(idle, 5, 0b1111, shared, host);
    assert(record.seats[0] == 2 && record.seated == 0b100 && bracket.placed() == 1 && host.events == std::vector<int>({2, 500, 600}));
    // A guest taken already is refused; with one place left the table cannot start.
    shared[0].state = TournamentBracket::idle;
    host.events.clear();
    bracket.update(press, 5, 0b1111, shared, host);
    assert(host.events == std::vector<int>({3}));
    TournamentBracket::Input begin{};
    begin.pressed = true, begin.x = 150, begin.y = 10;
    bracket.update(begin, 5, 0b1111, shared, host);
    assert(bracket.published().state == TournamentBracket::seatFirst + 2 && host.events.back() == 3);
    record.seats[1] = 1, record.seated |= 0b10;
    shared[0].state = TournamentBracket::begin;
    bracket.update(idle, 5, 0b1111, shared, host);
    assert(bracket.step() == Step::leaving && bracket.result() == TournamentBracket::start);
}

} // namespace tournament_bracket_test

#ifdef REFERENCE_TEST

using guest_room_test::LinkSaveBytes;

struct TournamentBracketCase : LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::TournamentBracket bracket;
    static spectrobes::LinkRecord withOrder(const LinkSaveBytes& bytes) {
        auto record = read(bytes.bytes.data());
        bytes.readOrder(record);
        return record;
    }
    TournamentBracketCase(const uint8_t* save, uint32_t saveAt, bool hosting)
        : LinkSaveBytes(save, saveAt), record(withOrder(*this)), bracket(record, hosting) {}
};

extern "C" {

__declspec(dllexport) TournamentBracketCase* bracketCreate(const uint8_t* save, uint32_t saveAt, int hosting) {
    return new TournamentBracketCase(save, saveAt, hosting != 0);
}
__declspec(dllexport) void bracketDestroy(TournamentBracketCase* visit) { delete visit; }
// `in`: pressed, held, x, y, last x and y, B, L or R, the wireless state and the linked stations;
// `states`: each station's state and linked stations.
__declspec(dllexport) int bracketUpdate(TournamentBracketCase* visit, const int* in, const uint16_t* states, int* events, int* out,
                                        uint8_t* save) {
    using spectrobes::TournamentBracket;
    tournament_bracket_test::Host host;
    std::array<spectrobes::LinkShared, 16> shared;
    for (unsigned i = 0; i < 16; ++i) shared[i] = {states[2 * i], states[2 * i + 1]};
    TournamentBracket::Input input;
    input.pressed = in[0] != 0, input.held = in[1] != 0, input.x = in[2], input.y = in[3];
    input.lastX = in[4], input.lastY = in[5], input.back = in[6] != 0, input.turn = in[7] != 0;
    visit->bracket.update(input, in[8], uint16_t(in[9]), shared, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const auto& bracket = visit->bracket;
    const int values[]{int(bracket.step()), bracket.result(), int(bracket.exit()), bracket.leaveTimer(), bracket.linkTimer(),
                       bracket.placed(), bracket.picked(), bracket.cursor(), bracket.page(), int(bracket.held()),
                       bracket.scroll(), bracket.drawnScroll(), bracket.bar(), bracket.published().state, bracket.published().linked};
    std::copy(std::begin(values), std::end(values), out);
    visit->write(visit->record);
    std::copy(visit->bytes.begin(), visit->bytes.end(), save);
    return int(host.events.size());
}

}

#endif
