#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <optional>

#include "link_record.hpp"

// The links before each round of a wireless game of 16 (ASUE ARM9 overlay 7).
// Once the table is set, every station links anew:
//
// - the organiser, the DS that hosted the game, hosts all of them again under
//   the kind 10 (program 020E5968) and goes on to 020E56E0 after 300 frames;
// - a guest with a place links with the guest beside it in the table under the
//   kind 11, the lower slot hosting (020E5068); once the host's player taps the
//   screen both go on to the menu of the round (020E4F00 for the host,
//   020E4F3C for the guest, see duel_setup.hpp);
// - a guest without a place joins the organiser to watch (020E5854) and goes
//   on to 020E59B0 after 300 frames.
namespace spectrobes {

class TournamentLink {
public:
    enum class Role : uint8_t { organiser, player, spectator };
    enum class Step : uint8_t { setup, linking, waiting, leaving, finished };
    enum class Exit : uint8_t { none, gaveUp, next };
    // What the scene asks of the wireless library: to set it up anew
    // (02024520), to get ready to host (02025C7C), to host (020254F4), to join
    // the other player (02026960 with save+0x1644) or the organiser (with
    // save+0x1696), to try again (0202514C), to let in only the game's players
    // (020252D4 with 020C9FB4) or only the other player (with 02024B4C), to
    // note who drops (020252C4 with 02024BDC), and to hear the organiser
    // (02025280 with 020CA174).
    enum class Request : uint8_t {
        reset, prepare, host, joinPartner, joinOrganiser, retry, playersOnly, partnerOnly, noteDrops, listen
    };
    // What a station tells about itself when it hosts or joins (02025D84 and 02024C80).
    struct Words {
        uint16_t first = 0, second = 0;
    };
    // The library's player limit (02024D28) and five sizes of its frames
    // (02024D08, 02024CF8, 02024CE8, 02024CD8 and 02024CC8).
    struct Frames {
        int limit = 0;
        std::array<int, 5> sizes{};
    };
    static constexpr uint16_t organiserKind = 10, matchKind = 11, ready = 66, go = 67;
    static constexpr int linkWait = 1800, settleWait = 300;
    static constexpr Frames everyone{16, {4, 32, 2, 0, 1}}, pair{2, {4, 0, 1, 0, 1}};

    // `shown` is what this station shared when the program started.
    TournamentLink(LinkRecord& record, Role role, uint16_t shown = 0) : record(record), role(role), own{shown, 0} {}

    Step step() const { return current; }
    Exit exit() const { return leaving; }
    uint32_t nextProgram() const { return next; }
    int linkTimer() const { return linkLeft; }
    int settleTimer() const { return settle; }
    int page() const { return shownPage; } // The page of the table that shows the match.
    LinkShared published() const { return own; }

    // One frame. `wireless` is the state of the library (02025D64), `linked`
    // the stations linked (02025D74) and `shared` what the stations shared.
    // `host` has request(Request), describe(optional<Words>), joining(kind,
    // optional<Words>) and configure(Frames).
    template<class Host>
    void update(bool pressed, int wireless, uint16_t linked, const std::array<LinkShared, 16>& shared, Host&& host) {
        if (current == Step::finished || leaving == Exit::gaveUp) return;
        bool forward = false;
        switch (current) {
        case Step::setup:  // 020AFC3C, 020AE978 and 020AF468
            setUp();
            forward = true;
            break;
        case Step::linking:  // 020AFA88, 020AE708 and 020AF2E4
            if (countDown(host)) forward = link(wireless, linked, host);
            break;
        case Step::waiting:
            if (role == Role::player) {  // 020AE670
                if (record.hosted) {
                    own.linked = linked;
                    if (pressed) own.state = go;
                } else {
                    own.state = ready;
                }
                forward = shared[0].state == go && guestsShow(shared, ready);
            } else {  // 020AFA40 and 020AF29C
                forward = --settle == 0;
            }
            break;
        case Step::leaving:  // 020AFA10, 020AE60C and 020AF260
            if (role == Role::spectator) host.request(Request::listen);
            next = role == Role::organiser ? 0x020E56E0 : role == Role::spectator ? 0x020E59B0
                 : record.hosted ? 0x020E4F00 : 0x020E4F3C;
            leaving = Exit::next;
            forward = true;
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
    }

private:
    void setUp() {
        if (role == Role::player) pairUp();
        if (role == Role::organiser) record.reported = record.timedOut = 0;
        if (role != Role::player) settle = settleWait;
        linkLeft = linkWait;
    }

    // 020AE978: the guest beside this one in the table is the other player;
    // the lower slot hosts. The pair's record names the host's player first.
    void pairUp() {
        // A station always finds itself; the original leaves the pair undefined otherwise.
        int seat = 0;
        while (seat < 15 && record.seats[seat] != record.ownNumber) ++seat;
        const int other = record.seats[seat % 2 == 0 ? seat + 1 : seat - 1];
        shownPage = seat / 2 / 4;
        const int own = record.ownNumber;
        record.hosted = own < other ? 1 : 0;
        record.partnerAddress = record.entrants[other].player.address;
        const int hostSide = record.hosted ? own : other, guestSide = record.hosted ? other : own;
        record.pairNames[0] = record.entrants[hostSide].player.name;
        record.start[3] = uint8_t(record.entrants[hostSide].counters[0]);
        record.pairNames[1] = record.entrants[guestSide].player.name;
        record.start[4] = uint8_t(record.entrants[guestSide].counters[0]);
    }

    template<class Host>
    bool link(int wireless, uint16_t linked, Host& host) {
        const bool hosting = role == Role::organiser || (role == Role::player && record.hosted);
        if (hosting) {
            if (wireless == 1) {
                host.request(Request::prepare);
            } else if (wireless == 5) {
                return role == Role::organiser || std::bitset<16>(linked).count() == 2;
            } else if (wireless == 7) {
                if (role == Role::organiser) {
                    record.kind = organiserKind;
                    host.describe(Words{0, uint16_t(int8_t(record.start[5]))}); // Current round, counted from zero.
                } else {
                    record.kind = matchKind;
                    host.describe(std::nullopt);
                }
                host.configure(role == Role::organiser ? everyone : pair);
                host.request(Request::reset);
                host.request(role == Role::organiser ? Request::playersOnly : Request::partnerOnly);
                host.request(Request::noteDrops);
                host.request(Request::host);
            }
            return false;
        }
        if (wireless == 1) {
            if (role == Role::spectator) {
                host.joining(organiserKind, Words{record.ownNumber, 0xFFFF});
                host.configure(everyone);
                host.request(Request::reset);
                host.request(Request::listen);
                host.request(Request::joinOrganiser);
            } else {
                host.joining(matchKind, std::nullopt);
                host.configure(pair);
                host.request(Request::reset);
                host.request(Request::joinPartner);
            }
        } else if (wireless == 8 && role == Role::player) {
            host.request(Request::retry);
        } else if (wireless == 5) {
            return true;
        }
        return false;
    }

    // The link has 1800 frames; then the scene gives up and goes back to the
    // communication menu (scene 02074614 at 020E57E8).
    template<class Host>
    bool countDown(Host& host) {
        if (linkLeft > 0) {
            --linkLeft;
            return true;
        }
        host.request(Request::reset);
        record.linkOpen = 0;
        leaving = Exit::gaveUp;
        return false;
    }

    LinkRecord& record;
    Role role;
    LinkShared own;
    Step current = Step::setup;
    Exit leaving = Exit::none;
    uint32_t next = 0;
    int linkLeft = 0, settle = 0, shownPage = 0;
};

} // namespace spectrobes
