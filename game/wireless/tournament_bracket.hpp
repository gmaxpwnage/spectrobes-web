#pragma once

#include <array>
#include <bitset>
#include <cstdint>

#include "link_record.hpp"
#include "link_scroll.hpp"

// The table of a wireless game of 16 (ASUE ARM9 overlay 7): before the rounds
// the host gives every guest a place in the table, in the program at 020E5104,
// while the guests watch it fill in the one at 020E5B18. The host's screen has
// the list of guests below the table; a guest's row is picked with the pen and
// dropped on the button that seats it. The host can clear the table, start once
// every guest has a place, or go back to the rules before the first round.
//
// Every station carries out the host's commands from the shared states (see
// link_record.hpp) once all guests show the idle state 42: 43 to go back, 44 to
// start, 45 to clear the table, and 46 plus a slot to give that guest the next
// place. The host keeps showing its last command; the guests show 42.
namespace spectrobes {

class TournamentBracket {
public:
    enum class Step : uint8_t { setup, arranging, leaving, finished };
    enum Result : int { undecided = -1, back = 0, start = 1 };
    enum Command : uint16_t { idle = 42, leave = 43, begin = 44, clear = 45, seatFirst = 46, seatLast = 61 };
    using Drag = LinkScroll::Drag; // A guest's row, the bar or an arrow.
    // Where the scene goes: the communication menu anew (scene 02074614 at
    // 020E57E8) when the link gives up; back to the rules (020E5CC8 for the
    // host, 020E4EA0 for a guest); or on to the rounds, 020E5968 for the host,
    // 020E5068 for a guest with a place and 020E5854 for one without.
    enum class Exit : uint8_t { none, gaveUp, rules, rounds, unseated };
    // What the scene asks of the wireless library: to set it up anew
    // (02024520), to drop the link (02025058), to let in only the players of
    // the game (020252D4 with 020C9FB4) and to stop noting who drops (020252C4
    // with nothing).
    enum class Request : uint8_t { reset, disconnect, playersOnly, unlock };
    struct Input {
        bool pressed = false, held = false; // The pen.
        int x = 0, y = 0;
        int lastX = 0, lastY = 0; // Where it was in the frame before, for a release.
        bool back = false;        // B, pressed in this frame.
        bool turn = false;        // L or R, pressed in this frame.
    };
    static constexpr int linkWait = 1800, leaveWait = 40, rowHeight = 32, perPage = 8, listTop = 59, listHeight = 160;
    static constexpr int stepSound = 1, acceptSound = 2, refuseSound = 3;

    // `shown` is what this station shared when the program started; the host
    // keeps it until its first command.
    TournamentBracket(LinkRecord& record, bool hosting, uint16_t shown = 0) : record(record), hosting(hosting), own{shown, 0} {
        scrolling.end = 119, scrolling.barEnd = 101, scrolling.barTop = 72;
    }

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    int leaveTimer() const { return timer; }
    int linkTimer() const { return linkLeft; }
    int placed() const { return count; }
    int picked() const { return slot; }
    int cursor() const { return index; }
    int page() const { return shownPage; }
    Drag held() const { return drag; }
    int scroll() const { return scrolling.position; }
    int drawnScroll() const { return drawn; }
    int bar() const { return scrolling.bar; }
    LinkShared published() const { return own; }

    // One frame: the program's step, then on the host the scroll bar. The host's
    // steps also move the list's background with the scroll, 59 pixels above it.
    // `wireless` is the state of the library (02025D64), `linked` the stations
    // linked (02025D74) and `shared` what the stations shared. `host` has
    // sound(number), request(Request), drawTable(page) (020B41E4 for the host,
    // 020B4034 for a guest) and drawList(scroll) (020B3CB0).
    template<class Host>
    void update(const Input& input, int wireless, uint16_t linked, const std::array<LinkShared, 16>& shared, Host&& host) {
        if (current == Step::finished || leaving == Exit::gaveUp) return;
        bool forward = false;
        switch (current) {
        case Step::setup:  // 020B128C and 020B0604
            setUp(host);
            forward = true;
            break;
        case Step::arranging:  // 020B0F44 and 020B03D0
            forward = arrange(input, linked, shared, host);
            break;
        case Step::leaving:  // 020B0E20 and 020B027C
            forward = depart(wireless, linked == 1, host);
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
        // The scroll bar's sprites, while the program runs.
        if (hosting && current != Step::finished)
            scrolling.update(drag, input.pressed, input.y, host);
    }

private:
    // 020B438C, then the screens' drawing.
    template<class Host>
    void setUp(Host& host) {
        outcome = undecided;
        record.seats.fill(0);
        record.seated = 0;
        count = slot = index = shownPage = drawn = 0;
        scrolling.position = scrolling.bar = 0;
        drag = Drag::none;
        host.drawTable(shownPage);
        if (hosting) host.drawList(scrolling.position);
    }

    template<class Host>
    bool arrange(const Input& input, uint16_t linked, const std::array<LinkShared, 16>& shared, Host& host) {
        if (hosting) {
            own.linked = linked;
            if (drag == Drag::none) choose(input, host);
            else if (drag == Drag::row) drop(input);
            else if (!input.held) drag = Drag::none;
        } else {
            own.state = idle;
        }
        bool table = false, list = false;
        if (input.turn) {
            shownPage = (shownPage + 1) % 2;
            table = true;
        }
        const uint16_t command = shared[0].state;
        bool forward = false;
        if (command >= leave && command <= seatLast && guestsShow(shared, idle)) {
            if (command == leave) {
                timer = leaveWait;
                outcome = back;
                forward = true;
            } else if (command == begin) {
                if (hosting) host.request(Request::playersOnly), host.request(Request::unlock);
                timer = leaveWait;
                linkLeft = linkWait;
                outcome = start;
                forward = true;
            } else if (command == clear) {
                record.seats.fill(0);
                record.seated = 0;
                count = 0;
                table = list = true;
                host.sound(acceptSound);
            } else {
                // The next place. Past 16 the original writes on into the save;
                // the model keeps to the table.
                const int guest = command - seatFirst;
                if (count >= 0 && count < 16) record.seats[count] = guest;
                record.seated |= uint16_t(1u << guest);
                if (hosting) {
                    shownPage = count / perPage;
                    list = true;
                }
                ++count;
                table = true;
                host.sound(acceptSound);
            }
        }
        if (hosting) {
            if (scrolling.position / rowHeight != drawn / rowHeight) {
                drawn = scrolling.position;
                list = true;
            }
            if (table) host.drawTable(shownPage);
            if (list) host.drawList(scrolling.position);
        } else if (table) {
            host.drawTable(shownPage);
        }
        return forward;
    }

    // 020B20C4: the host's pen and B, with nothing held.
    template<class Host>
    void choose(const Input& input, Host& host) {
        const bool canLeave = int8_t(record.start[5]) == 0; // Only before the first round.
        if (input.back) {
            if (canLeave) own.state = leave;
            return;
        }
        if (!input.pressed) return;
        const int x = input.x, y = input.y;
        // The guests who started, an even number of them: with an odd number one is left out.
        const int guests = int(std::bitset<16>(record.startMembers & ~1u).count()) & ~1;
        if (x >= 208 && y < 24) {
            if (canLeave) own.state = leave;
        } else if (x >= 144 && x < 208 && y >= 2 && y < 34) {
            if (count == guests) own.state = begin;
            else host.sound(refuseSound);
        } else if (x >= 48 && x < 112 && y >= 2 && y < 34) {
            own.state = clear;
        } else if (x < 240 && y >= listTop && count < guests) {
            pick(x, y, host);
        } else if (x >= 240) {
            if (y >= 64 && y < 182) drag = Drag::bar;
            else if (y >= 56 && y < 64) drag = Drag::up;
            else if (y >= 182 && y < 190) drag = Drag::down;
        }
    }

    // A guest's row in the list, two to a row: one without a place is held,
    // and the list scrolls to show it.
    template<class Host>
    void pick(int x, int y, Host& host) {
        const int row = (y - listTop + scrolling.position) / rowHeight;
        index = x / 120 + 2 * row;
        const int entry = record.guestOrder[index];
        if (entry < 0) return;
        const int guest = record.entrants[entry].slot;
        const uint16_t mask = uint16_t(1u << guest);
        if (!(record.startMembers & mask)) return;
        if (record.seated & mask) {
            host.sound(refuseSound);
            return;
        }
        drag = Drag::row;
        slot = guest;
        const int below = row * rowHeight - scrolling.position;
        if (below < 0) scrolling.position += below;
        else if (below > listHeight) scrolling.position += below - listHeight;
        host.sound(stepSound);
    }

    // 020B2068: a held row let go on the button seats that guest.
    void drop(const Input& input) {
        if (input.held) return;
        if (input.lastX >= 116 && input.lastX < 140 && input.lastY >= 16 && input.lastY < 40) own.state = uint16_t(seatFirst + slot);
        drag = Drag::none;
    }

    template<class Host>
    bool depart(int wireless, bool alone, Host& host) {
        if (outcome == back) {
            if (timer > 0) {
                --timer;
                return false;
            }
            leaving = Exit::rules;
            return true;
        }
        if (outcome != start) return false;
        if (timer > 0) --timer;
        if (linkLeft > 0) {
            --linkLeft;
        } else {
            host.request(Request::reset);
            record.linkOpen = 0;
            leaving = Exit::gaveUp;
            return false;
        }
        if (wireless == 1) {
            if (timer > 0) return false;
            leaving = hosting || record.seated >> record.ownNumber & 1 ? Exit::rounds : Exit::unseated;
            return true;
        }
        if (wireless == 5 && (alone || !hosting)) host.request(Request::disconnect);
        return false;
    }

    LinkRecord& record;
    bool hosting;
    LinkShared own;
    Step current = Step::setup;
    Result outcome = undecided;
    Exit leaving = Exit::none;
    LinkScroll scrolling;
    Drag drag = Drag::none;
    int count = 0, slot = 0, index = 0, shownPage = 0, drawn = 0;
    int timer = 0, linkLeft = 0;
};

} // namespace spectrobes
