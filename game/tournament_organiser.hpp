#pragma once

#include <array>
#include <bitset>
#include <cstdint>

#include "tournament_ranking.hpp"
#include "link_record.hpp"
#include "link_scroll.hpp"

// The organiser's screen while a round of a wireless game of 16 is played
// (ASUE ARM9 overlay 7, program 020E56E0). The DS that hosted the game keeps
// the table, takes the players' results as they come back (the library's
// connection check fills in save+0x1902 and the entrants' counters) and passes
// each result on to the guests that lack it. A clock runs while results are
// missing; after ten minutes, or earlier at the organiser's word once two
// minutes have passed, the guests still out are dropped. The organiser then
// starts the next round (command 64) once every guest knows all the results,
// or ends the game (65) when too few stations are left.
namespace spectrobes {

class TournamentOrganiser {
public:
    enum class Step : uint8_t { setup, running, fading, leaving, finished };
    enum Result : int { undecided = -1, nextRound = 1, end = 2 };
    enum Command : uint16_t { idle = 63, next = 64, stop = 65 };
    using Drag = LinkScroll::Drag;
    // Where the scene goes: the next round (020E4F6C), or the communication
    // menu (scene 02074614 at 020E57E8) with the link marked 3.
    enum class Exit : uint8_t { none, nextRound, menu };
    // What the screen asks of the wireless library: to set it up anew
    // (02024520) and to refuse every station from now on (020252D4 with 020C9FAC).
    enum class Request : uint8_t { reset, refuseAll };
    // A result passed on to the guests (020E9A80, sent with 0202521C).
    struct Report {
        uint16_t slot = 0, won = 0, score = 0; // The entrant's slot and counters[1] and [0].
    };
    // What the beacon tells (02024570): 1, the round is closing, and the current round.
    struct Beacon {
        uint16_t closing = 0, round = 0;
    };
    // What the table's screen leaves behind (work+0x1350 to +0x1358 and +0x1370).
    struct Carried {
        int page = 0, scroll = 0, drawn = 0, bar = 0;
    };
    struct Input {
        bool pressed = false, held = false; // The pen.
        int x = 0, y = 0;
        bool turn = false; // L or R, pressed in this frame.
    };
    static constexpr int leaveWait = 40, acceptSound = 2, rowHeight = 32, giveUpMinutes = 10, earliestMinutes = 2;

    TournamentOrganiser(LinkRecord& record, const Carried& carried, uint16_t shown = 0)
        : record(record), own{shown, 0}, shownPage(carried.page), drawn(carried.drawn) {
        scrolling.end = 119, scrolling.barEnd = 101, scrolling.barTop = 72;
        scrolling.position = carried.scroll, scrolling.bar = carried.bar;
    }

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    int leaveTimer() const { return timer; }
    int held() const { return closing ? 6 : int(drag); } // 6 while the round closes.
    int page() const { return shownPage; }
    int scroll() const { return scrolling.position; }
    int drawnScroll() const { return drawn; }
    int bar() const { return scrolling.bar; }
    bool sending() const { return sent; }
    uint16_t lastReported() const { return seenReported; }
    std::array<int, 3> clock() const { return {minutes, seconds, frames}; }
    LinkShared published() const { return own; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    void setBrightness(int top, int bottom) { brightness = {top, bottom}; }

    // 020CA1E4: the library has sent the last report.
    void sendDone() { sent = false; }
    // For tests: the clock moved on (buffer+0x470C to +0x4714).
    void setClock(int newMinutes, int newSeconds, int newFrames) { minutes = newMinutes, seconds = newSeconds, frames = newFrames; }

    // One frame: the program's step, then the scroll bar. `linked` is the
    // stations linked (02025D74), `canSend` whether the library takes data
    // (02024E94) and `shared` what the stations shared. `host` has
    // sound(number), request(Request), announce(Beacon), send(Report) that
    // says whether it was taken, drawTable(page, marked) (020B41E4) and
    // drawList(scroll, reported) (020B3CB0).
    template<class Host>
    void update(const Input& input, uint16_t linked, bool canSend, const std::array<LinkShared, 16>& shared, Host&& host) {
        if (current == Step::finished) return;
        bool forward = false;
        switch (current) {
        case Step::setup:  // 020AD7A4 with 020AE5B4
            record.reported = record.timedOut = 0;
            outcome = undecided;
            drag = Drag::none;
            closing = sent = false;
            seenReported = 0;
            minutes = seconds = frames = 0;
            host.drawTable(shownPage, record.seated);
            forward = true;
            break;
        case Step::running:  // 020AD0B8
            forward = run(input, linked, canSend, shared, host);
            break;
        case Step::fading:  // 020AD07C
            if (outcome == end) fadeOut(forward);
            else forward = true;
            break;
        case Step::leaving:  // 020ACFA8
            forward = depart(host);
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
        if (current != Step::finished) scrolling.update(closing ? Drag::none : drag, input.pressed, input.y, host);
    }

private:
    template<class Host>
    bool run(const Input& input, uint16_t linked, bool canSend, const std::array<LinkShared, 16>& shared, Host& host) {
        own.linked = linked;
        const bool missing = record.seated != record.reported;
        if (minutes < giveUpMinutes && missing && ++frames >= 60) {
            frames = 0;
            if (++seconds >= 60) {
                seconds = 0;
                if (++minutes >= giveUpMinutes) close(host);
            }
        }
        if (closing) {
            if (canSend && everyoneKnows(linked, shared)) own.state = next;
        } else if (drag == Drag::none) {
            choose(input, linked, canSend, shared, host);
        } else if (!input.held) {
            drag = Drag::none;
        }
        bool table = false, list = false;
        if (input.turn) {
            shownPage = (shownPage + 1) % 2;
            table = true;
        }
        if (!sent && canSend) passOn(linked, shared, host);
        if (scrolling.position / rowHeight != drawn / rowHeight) {
            drawn = scrolling.position;
            list = true;
        }
        if (record.reported != seenReported) {
            table = list = true;
            rankGuests(record);
            seenReported = record.reported;
        }
        if (table) {
            // Who still plays, and the winners among those who reported.
            uint16_t marked = record.seated & ~record.reported;
            for (int slot = 0; slot < 16; ++slot)
                if (record.reported >> slot & 1 && record.entrants[slot].counters[1] == 1) marked |= uint16_t(1u << slot);
            host.drawTable(shownPage, marked);
        }
        if (list) host.drawList(scrolling.position, uint16_t(~record.reported));
        // 020AE514: the host's command, once every guest is idle.
        const uint16_t command = shared[0].state;
        if ((command == next || command == stop) && guestsShow(shared, idle)) {
            timer = leaveWait;
            outcome = command == next ? nextRound : end;
            host.sound(acceptSound);
            return true;
        }
        return false;
    }

    template<class Host>
    void choose(const Input& input, uint16_t linked, bool canSend, const std::array<LinkShared, 16>& shared, Host& host) {
        if (!input.pressed) return;
        const int x = input.x, y = input.y;
        const bool missing = record.seated != record.reported;
        if (x >= 144 && x < 208 && y >= 2 && y < 34 && !missing) {
            // The next round, once every guest knows all the results.
            if (canSend && everyoneKnows(linked, shared)) own.state = next;
        } else if (x >= 128 && x < 240 && y >= 2 && y < 34 && missing) {
            // Close the round early, or end the game with too few left.
            if (minutes < earliestMinutes) return;
            if (std::bitset<16>(linked).count() < 3) {
                own.state = stop;
                return;
            }
            close(host);
            closing = true;
        } else if (x >= 240) {
            if (y >= 64 && y < 182) drag = Drag::bar;
            else if (y >= 56 && y < 64) drag = Drag::up;
            else if (y >= 182 && y < 190) drag = Drag::down;
        }
    }

    // No more stations come in, the beacon says so, and the guests still out are dropped.
    template<class Host>
    void close(Host& host) {
        host.request(Request::refuseAll);
        host.announce(Beacon{1, uint16_t(int8_t(record.start[5]))});
        record.timedOut = record.seated & ~record.reported;
    }

    // Every guest the library links has shared all the results.
    bool everyoneKnows(uint16_t linked, const std::array<LinkShared, 16>& shared) const {
        for (unsigned slot = 1; slot < 16; ++slot)
            if (linked >> slot & 1 && shared[slot].linked != record.reported) return false;
        return true;
    }

    // The first linked guest that lacks a result gets the lowest one it lacks.
    template<class Host>
    void passOn(uint16_t linked, const std::array<LinkShared, 16>& shared, Host& host) {
        for (unsigned slot = 1; slot < 16; ++slot) {
            if (!(linked >> slot & 1)) continue;
            const uint16_t lacking = record.reported & ~shared[slot].linked;
            if (!lacking) continue;
            int entrant = 0;
            while (!(lacking >> entrant & 1)) ++entrant;
            const auto& counters = record.entrants[entrant].counters;
            if (host.send(Report{uint16_t(entrant), counters[1], counters[0]})) sent = true;
            return;
        }
    }

    template<class Host>
    bool depart(Host& host) {
        if (outcome == nextRound) {
            if (timer > 0) {
                --timer;
                return false;
            }
            record.startMembers &= ~record.timedOut; // They take no further part.
            leaving = Exit::nextRound;
            return true;
        }
        if (outcome == end) {
            host.request(Request::reset);
            record.linkOpen = 3;
            leaving = Exit::menu;
            return true;
        }
        return false;
    }

    // 020C9E58
    void fadeOut(bool& forward) {
        if (brightness[0] == 31 && brightness[1] == 31) forward = true;
        for (int& level : brightness)
            if (level < 31) ++level;
    }

    LinkRecord& record;
    LinkShared own;
    Step current = Step::setup;
    Result outcome = undecided;
    Exit leaving = Exit::none;
    LinkScroll scrolling;
    Drag drag = Drag::none;
    bool closing = false, sent = false;
    uint16_t seenReported = 0;
    int shownPage = 0, drawn = 0, timer = 0;
    int minutes = 0, seconds = 0, frames = 0;
    std::array<int, 2> brightness{};
};

} // namespace spectrobes
