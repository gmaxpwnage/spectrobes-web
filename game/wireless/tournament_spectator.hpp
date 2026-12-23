#pragma once

#include <array>
#include <cstdint>

#include "link_record.hpp"

// A left-out guest's screen while a round of a wireless game of 16 is played
// (ASUE ARM9 overlay 7, program 020E59B0). It shows the table as the
// organiser's reports come in (020CA174), shares which results it knows, and
// follows the organiser to the next round (command 64, 020E5074) or out of the
// game (65), like the organiser's screen in tournament_organiser.hpp.
namespace spectrobes {

class TournamentSpectator {
public:
    enum class Step : uint8_t { setup, watching, fading, leaving, finished };
    enum Result : int { undecided = -1, nextRound = 1, end = 2 };
    enum Command : uint16_t { idle = 63, next = 64, stop = 65 };
    enum class Exit : uint8_t { none, nextRound, menu };
    enum class Request : uint8_t { reset };
    static constexpr int leaveWait = 40, acceptSound = 2, vblankMode = 2;

    TournamentSpectator(LinkRecord& record, int page, uint16_t shown = 0) : record(record), own{shown, 0}, shownPage(page) {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    int leaveTimer() const { return timer; }
    int page() const { return shownPage; }
    uint16_t lastReported() const { return seenReported; }
    LinkShared published() const { return own; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    void setBrightness(int top, int bottom) { brightness = {top, bottom}; }

    // 020CA174: a report from the organiser, the entrant's slot and counters[1] and [0].
    void receive(uint16_t slot, uint16_t won, uint16_t score) {
        record.entrants[slot].counters = {score, won};
        record.reported |= uint16_t(1u << slot);
    }

    // One frame. `turn` is L or R pressed in this frame and `shared` what the
    // stations shared. `host` has sound(number), request(Request) and
    // drawTable(page, reported) (020B4034).
    template<class Host>
    void update(bool turn, const std::array<LinkShared, 16>& shared, Host&& host) {
        if (current == Step::finished) return;
        bool forward = false;
        switch (current) {
        case Step::setup:  // 020AC2EC with 020AE5B4; the VBlank work switches to mode 2.
            record.reported = record.timedOut = 0;
            outcome = undecided;
            seenReported = 0;
            host.drawTable(shownPage, record.reported);
            forward = true;
            break;
        case Step::watching:  // 020AC200
            forward = watch(turn, shared, host);
            break;
        case Step::fading:  // 020AC1BC
            if (outcome == end) fadeOut(forward);
            else forward = true;
            break;
        case Step::leaving:  // 020AC0D4
            if (outcome == nextRound) {
                if (timer > 0) {
                    --timer;
                } else {
                    // Players who were seated and did not report take no further part.
                    record.startMembers &= record.reported | ~record.seated;
                    leaving = Exit::nextRound;
                    forward = true;
                }
            } else if (outcome == end) {
                host.request(Request::reset);
                record.linkOpen = 3;
                leaving = Exit::menu;
                forward = true;
            }
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
    }

private:
    template<class Host>
    bool watch(bool turn, const std::array<LinkShared, 16>& shared, Host& host) {
        own.state = idle;
        bool table = false;
        if (turn) {
            shownPage = (shownPage + 1) % 2;
            table = true;
        }
        own.linked = record.reported;
        if (record.reported != seenReported) {
            table = true;
            seenReported = record.reported;
        }
        if (table) host.drawTable(shownPage, record.reported);
        // 020AE514
        const uint16_t command = shared[0].state;
        if ((command == next || command == stop) && guestsShow(shared, idle)) {
            timer = leaveWait;
            outcome = command == next ? nextRound : end;
            host.sound(acceptSound);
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
    uint16_t seenReported = 0;
    int shownPage = 0, timer = 0;
    std::array<int, 2> brightness{};
};

} // namespace spectrobes
