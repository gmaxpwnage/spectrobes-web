#pragma once

#include <cstdint>

#include "duel_setup.hpp"
#include "host_list.hpp"

// How a pair comes back from its battle in a wireless game of 16 (ASUE ARM9
// overlay 7, program 020E4EE8 after the score board). The two stations part,
// look for the organiser again and tell it the result. Then they watch the
// table like the spectators do (tournament_spectator.hpp, whose steps the
// program shares). A pair that comes back after the round has closed is out.
namespace spectrobes {

class TournamentReturn {
public:
    enum class Step : uint8_t { setup, message, parting, dropping, searching, stopping, joining, watching };
    enum class Exit : uint8_t { none, menu };  // The scene 02074614 at 020E57E8.
    using Request = DuelSetup::Request;
    static constexpr uint16_t partShown = 62;
    static constexpr int linkWait = 1800, resultKind = 10, playerLimit = 15;
    static constexpr int lostLink = 6;               // save+0x1B60
    static constexpr uint8_t organiserGame = 4;      // What the organiser's beacon has as its game.
    enum Text : int { parted = 0x491, joinedTitle = 0x48A, joinedText = 0x48B, none = 0x45E };

    // What the station tells the organiser while it joins (02024C80 with 4 bytes).
    struct Report {
        uint16_t number = 0;   // save+0x1906
        uint16_t outcome = 0;  // save+0x10E4, see DuelResult::Outcome
    };

    TournamentReturn(LinkRecord& record, uint16_t outcome) : record(record), report{record.ownNumber, outcome} {}

    Step step() const { return current; }
    Exit exit() const { return leaving; }
    int linkTimer() const { return left; }
    uint16_t shown() const { return own; }
    bool late() const { return tooLate; }  // scene+0x62C
    bool organiserFound() const { return found; }

    // 020CA5F8: a beacon of the station that the scan asks for (save+0x1696).
    void hear(const Beacon& beacon) {
        if (!beacon.open() || beacon.game() != organiserGame) return;
        organiser = beacon;
        found = true;
    }

    // One frame. `wireless`, `alone` and what the pair shows are as in
    // DuelSetup::update. `round` is save+0x167D. `host` has request(Request),
    // scan(), stopScan(), present(kind, Report, playerLimit) and message(title, text).
    template<class Host>
    void update(int wireless, bool alone, uint16_t first, uint16_t second, int round, Host&& host) {
        if (current == Step::watching || leaving != Exit::none) return;
        bool forward = false;
        switch (current) {
        case Step::setup:  // 020AC2EC with 020AE5B4
            record.reported = record.timedOut = 0;
            host.message(joinedTitle, joinedText);  // Replaced in the next frame.
            forward = true;
            break;
        case Step::message:  // 020ABFEC
            host.message(parted, none);
            forward = true;
            break;
        case Step::parting:  // 020ABF64
            if (first == partShown && second == partShown) {
                left = linkWait;
                if (record.hosted) host.request(Request::unlock);
                forward = true;
            } else {
                own = partShown;
            }
            break;
        case Step::dropping:  // 020ABE84. The host waits until its guest is gone.
            if (!countDown(host)) break;
            if (wireless == 1) forward = renew();
            else if (wireless == 5 && (alone || !record.hosted)) host.request(Request::disconnect);
            break;
        case Step::searching:  // 020ABD40
            if (!countDown(host)) break;
            if (wireless == 1) {
                found = false;
                host.scan();
            } else if (wireless == 2 && found) {
                // The organiser's beacon tells whether the round is closing, and its number.
                tooLate = organiser.choice() != 0 || half(Beacon::stateAt) != round;
                forward = renew();
            }
            break;
        case Step::stopping:  // 020ABC90
            if (!countDown(host)) break;
            if (wireless == 1) forward = renew();
            else if (wireless == 2) host.stopScan();
            break;
        case Step::joining:  // 020ABA4C
            if (tooLate) {
                giveUp(host);
            } else if (countDown(host)) {
                if (wireless == 1) {
                    host.present(resultKind, report, playerLimit);
                    host.request(Request::reset);
                    host.request(Request::join);  // Reports of other pairs come in from here on (020CA174).
                } else if (wireless == 5) {
                    host.message(joinedTitle, joinedText);
                    forward = true;
                }
            }
            break;
        case Step::watching:
            break;
        }
        if (forward) current = Step(int(current) + 1);
    }

private:
    int half(unsigned at) const { return organiser.bytes[at] | organiser.bytes[at + 1] << 8; }
    bool renew() {
        left = linkWait;
        return true;
    }
    template<class Host>
    bool countDown(Host& host) {
        if (left > 0) {
            --left;
            return true;
        }
        giveUp(host);
        return false;
    }
    template<class Host>
    void giveUp(Host& host) {
        host.request(Request::reset);
        record.linkOpen = lostLink;
        leaving = Exit::menu;
    }

    LinkRecord& record;
    Report report;
    Beacon organiser;
    Step current = Step::setup;
    Exit leaving = Exit::none;
    int left = 0;
    uint16_t own = 0;
    bool found = false, tooLate = false;
};

} // namespace spectrobes
