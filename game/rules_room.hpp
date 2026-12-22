#pragma once

#include <array>
#include <bitset>
#include <cstdint>

#include "link_record.hpp"

// The rules room between wireless games (ASUE ARM9 overlay 7): after a game the
// players link up again, the host sets the rules of the next round and starts
// it, or everyone goes back to the communication menu. The host runs the step
// program at 020E5CC8, the guests the one at 020E4EA0.
//
// The stations run in lockstep. Every frame the library shares four bytes from
// each of them (020A70A8): a state, and from the host the bitmap of linked
// stations. The host's state is the command it chose last; every station
// carries it out once all guests show state 4 (idle), and goes on doing so
// while the command stands.
namespace spectrobes {

// Where the scene goes when a game ends (020C5200 for the host, 020C5154 for a
// guest): the rules room for the two kinds of play that have rounds, and the
// scene at 02074920 with the program at 020E508C or 020E50A4 for the other.
struct AfterGame {
    uint32_t program = 0;    // The next program in this scene, or 0.
    uint32_t scene = 0;      // The next scene, or 0.
    uint32_t sceneProgram = 0; // save+0x163C: the program that scene starts.
};

inline AfterGame afterGame(LinkRecord& record, bool hosting) {
    record.backFromGame = 1;
    AfterGame next;
    if (record.choice == 0 || record.choice == 2) {
        next.program = hosting ? 0x020E5CC8 : 0x020E4EA0;
    } else if (record.choice == 1) {
        next.scene = 0x02074920;
        next.sceneProgram = hosting ? 0x020E508C : 0x020E50A4;
    }
    return next;
}

class RulesRoom {
public:
    enum class Step : uint8_t { setup, fadingIn, linking, choosing, closing, leaving, finished };
    enum Result : int { undecided = -1, back = 0, start = 1 };
    // The commands of the host, and the guests' idle state.
    enum Command : uint16_t {
        idle = 4, leave = 5, pickRounds = 6, fewerRounds = 7, moreRounds = 8, pickSecond = 9, lowerSecond = 10,
        raiseSecond = 11, pickFirstSwitch = 12, flipFirstSwitch = 13, flipFirstSwitchToo = 14, pickSecondSwitch = 15,
        flipSecondSwitch = 16, flipSecondSwitchToo = 17, begin = 18
    };
    // Where the scene goes: the communication menu anew (scene 02074614 at
    // 020E57E8) when the link gives up, the menu through the scene at 0207495C,
    // or the next round's program.
    enum class Exit : uint8_t { none, gaveUp, menu, nextRound };
    // What the scene asks of the wireless library: to set it up anew (02024520),
    // to get ready to host (02025C7C), to clear the game's description
    // (02025D84), to host again for known players only (020254F4 with 020CA434
    // and 02024BDC), to join the host again (02026960), to try again
    // (0202514C), to stop (02024FC8), to drop the link (02025058), and to stop
    // noting who drops (020252C4 with nothing).
    enum class Request : uint8_t { reset, prepare, undescribe, host, rejoin, retry, end, disconnect, unlock };
    using Shared = LinkShared;
    struct Input {
        bool pressed = false; // The pen, pressed in this frame.
        int x = 0, y = 0;
        bool back = false;    // B, pressed in this frame.
    };
    static constexpr int linkWait = 1800, leaveWait = 40, stepSound = 1, acceptSound = 2, backSound = 3;

    RulesRoom(LinkRecord& record, bool hosting) : record(record), hosting(hosting) {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    uint32_t nextProgram() const { return next; }
    int leaveTimer() const { return timer; }
    int linkTimer() const { return linkLeft; }
    int row() const { return cursor; }
    Shared published() const { return own; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    void setBrightness(int top, int bottom) { brightness = {top, bottom}; }

    // 020CA434: only the guests of the last game may link again.
    bool rejoin(const LinkPlayer& guest, uint16_t kind) const {
        if (kind != record.kind) return false;
        for (int slot = 1; slot < record.playerLimit && slot < 16; ++slot)
            if (record.members >> slot & 1 && record.players[slot].address == guest.address) return true;
        return false;
    }
    // 02024BDC: a guest dropped out.
    void drop() { record.guestDropped = 1; }

    // One frame. `wireless` is the state of the library (02025D64): 0 off,
    // 1 idle, 5 linked, 7 ready to host, 8 failed. `linked` is its bitmap of
    // linked stations (02025D74), `shared` what the stations shared. `host` has
    // sound(number), request(Request) and playerLimit(limit), and for a guest
    // joining(kind).
    template<class Host>
    void update(const Input& input, int wireless, uint16_t linked, const std::array<Shared, 16>& shared, Host&& host) {
        if (current == Step::finished || leaving == Exit::gaveUp) return;
        forward = false;
        switch (current) {
        case Step::setup:  // 020C39F8 and 020C4324, with 020C4E80
            for (unsigned i = 3; i < 6; ++i) record.start[i] = 0;
            outcome = undecided;
            linkLeft = linkWait;
            cursor = 0;
            forward = true;
            break;
        case Step::fadingIn:  // 020C9F04
            if (!brightness[0] && !brightness[1]) forward = true;
            for (int& level : brightness)
                if (level) --level;
            break;
        case Step::linking:
            if (linkLeft <= 0) {
                giveUp(host);
                break;
            }
            --linkLeft;
            if (hosting) hostAgain(wireless, linked, host);
            else joinAgain(wireless, host);
            break;
        case Step::choosing:
            if (hosting) {
                own.linked = linked;  // 020C3D18
                choose(input);
            } else {
                own.state = idle;  // 020C37C0
            }
            carryOut(shared, host);
            break;
        case Step::closing:  // 020C3CA8 and 020C3750
            if (timer > 0) --timer;
            else if (outcome == back) fadeOut();
            else if (outcome == start) forward = true;
            break;
        case Step::leaving:  // 020C3B40 and 020C35F4
            if (outcome == back) {
                if (linkLeft <= 0) {
                    giveUp(host);
                    break;
                }
                --linkLeft;
                if (wireless == 0) {
                    leaving = Exit::menu;
                    forward = true;
                } else if (wireless == 1) {
                    host.request(Request::end);
                    record.wirelessOn = 0;
                } else if (wireless == 5 && (!hosting || linked == 1)) {
                    host.request(Request::disconnect);
                }
            } else if (outcome == start) {
                forward = true;
                if (record.choice == 0) next = hosting ? 0x020E4F00 : 0x020E4F3C;
                else if (record.choice == 2) next = hosting ? 0x020E5104 : 0x020E5B18;
                if (next) leaving = Exit::nextRound;
            }
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
    }

private:
    // The kinds of play of the rounds after the first.
    uint16_t laterKind() const { return record.choice == 0 ? 3 : 4; }

    // 020C40C4: the host opens the game again, and waits for all its players.
    template<class Host>
    void hostAgain(int wireless, uint16_t linked, Host& host) {
        if (wireless == 1) {
            host.request(Request::prepare);
        } else if (wireless == 7) {
            if (record.choice == 0 || record.choice == 2) record.kind = laterKind();
            host.request(Request::undescribe);
            host.playerLimit(record.playerLimit);
            host.request(Request::reset);
            host.request(Request::host);
        } else if (wireless == 5) {
            if (std::bitset<16>(record.members).count() == std::bitset<16>(linked).count()) forward = true;
        }
    }

    // 020C37E8: a guest joins its host again.
    template<class Host>
    void joinAgain(int wireless, Host& host) {
        if (wireless == 1) {
            host.joining(laterKind());
            host.playerLimit(record.playerLimit);
            host.request(Request::reset);
            host.request(Request::rejoin);
        } else if (wireless == 5) {
            forward = true;
        } else if (wireless == 8) {
            host.request(Request::retry);
        }
    }

    // 020C3D18: the host's command, kept until the next one.
    void choose(const Input& input) {
        const int x = input.x, y = input.y;
        auto in = [&](int left, int right, int top, int bottom) { return x >= left && x < right && y >= top && y < bottom; };
        if (input.back) {
            own.state = leave;
            return;
        }
        if (!input.pressed) return;
        // The arrows of each row only answer on the row that is chosen.
        const struct { int left, top, row; Command command; } arrows[] = {
            {136, 64, 0, fewerRounds}, {208, 64, 0, moreRounds}, {136, 96, 1, lowerSecond}, {208, 96, 1, raiseSecond},
            {136, 128, 2, flipFirstSwitch}, {208, 128, 2, flipFirstSwitchToo}, {136, 160, 3, flipSecondSwitch},
            {208, 160, 3, flipSecondSwitchToo}};
        if (in(208, 256, 0, 24)) {
            own.state = leave;
            return;
        }
        if (in(96, 144, 6, 38)) {
            own.state = begin;
            return;
        }
        for (const auto& arrow : arrows) {
            if (in(arrow.left, arrow.left + 16, arrow.top, arrow.top + 16) && cursor == arrow.row) {
                own.state = arrow.command;
                return;
            }
        }
        const Command rows[] = {pickRounds, pickSecond, pickFirstSwitch, pickSecondSwitch};
        for (int i = 0; i < 4; ++i) {
            if (in(24, 232, 56 + 32 * i, 88 + 32 * i)) {
                own.state = rows[i];
                return;
            }
        }
    }

    // 020C44D4: every station carries out the host's command once all guests are idle.
    template<class Host>
    void carryOut(const std::array<Shared, 16>& shared, Host& host) {
        if (!guestsShow(shared, idle)) return;
        const bool single = record.choice == 0, sixteen = record.choice == 2;
        auto adjust = [&](unsigned setting, int by, int low, int high) {
            if (!single && !sixteen) return;
            // Kept in a signed byte; each way only checks the end it runs into.
            int value = int8_t(uint8_t(record.start[setting] + by));
            if (by < 0 && value < low) value = high;
            else if (by > 0 && value > high) value = low;
            record.start[setting] = uint8_t(value);
        };
        switch (shared[0].state) {
        case leave:
            host.request(Request::unlock);
            timer = leaveWait;
            linkLeft = linkWait;
            finish(back, backSound, host);
            break;
        case begin:
            timer = leaveWait;
            finish(start, acceptSound, host);
            break;
        case fewerRounds:
        case moreRounds:
            cursor = 0;
            adjust(0, shared[0].state == fewerRounds ? -1 : 1, single ? 1 : 3, single ? 5 : 7);
            host.sound(stepSound);
            break;
        case lowerSecond:
        case raiseSecond:
            cursor = 1;
            adjust(1, shared[0].state == lowerSecond ? -1 : 1, 0, single ? 5 : 3);
            host.sound(stepSound);
            break;
        case flipFirstSwitch:
        case flipFirstSwitchToo:
            cursor = 2;
            record.start[2] ^= 1;
            host.sound(stepSound);
            break;
        case flipSecondSwitch:
        case flipSecondSwitchToo:
            cursor = 3;
            record.start[2] ^= 2;
            host.sound(stepSound);
            break;
        case pickRounds:
        case pickSecond:
        case pickFirstSwitch:
        case pickSecondSwitch:
            cursor = (shared[0].state - pickRounds) / 3;
            host.sound(stepSound);
            break;
        default:
            break;
        }
    }

    template<class Host>
    void finish(Result result, int sound, Host& host) {
        outcome = result;
        host.sound(sound);
        forward = true;
    }

    // 020C9E58
    void fadeOut() {
        if (brightness[0] == 31 && brightness[1] == 31) forward = true;
        for (int& level : brightness)
            if (level < 31) ++level;
    }

    template<class Host>
    void giveUp(Host& host) {
        host.request(Request::reset);
        record.linkOpen = 0;
        leaving = Exit::gaveUp;
    }

    LinkRecord& record;
    bool hosting;
    Step current = Step::setup;
    Result outcome = undecided;
    Exit leaving = Exit::none;
    Shared own;
    bool forward = false;
    int timer = 0, linkLeft = 0, cursor = 0;
    uint32_t next = 0;
    std::array<int, 2> brightness{};
};

} // namespace spectrobes
