#pragma once

#include <array>
#include <bitset>
#include <cstdint>

#include "link_record.hpp"
#include "link_scroll.hpp"

// The host's own room (ASUE ARM9 overlay 7, the step program at 020E5800).
// The player opens a game: the wireless library announces it, guests join and
// leave, and the host sends every slot of the list to the guests in turn. Once
// enough players are in, the host starts the game.
namespace spectrobes {

class HostRoom {
public:
    enum class Step : uint8_t { setup, opening, room, closing, fading, leaving, finished };
    enum Result : int { undecided = -1, back = 0, start = 1 };
    // Where the scene goes: the communication menu anew (scene 02074614 at
    // 020E57E8) when the link gives up, the list of nearby games (020E5740)
    // after leaving, or the game itself (scene 02074998 at 020E5998).
    enum class Exit : uint8_t { none, gaveUp, hostList, game };
    // What the scene asks of the wireless library: to set it up anew (02024520),
    // to get ready (02025C7C), to start hosting (020254F4), to take guests or not
    // (02024640), to stop taking guests and only note who drops (020252D4 and
    // 020252C4 with 020C9FAC and 02024BDC), to stop noting it (020252C4 with
    // nothing), and to drop the link (02025058).
    enum class Request : uint8_t { reset, prepare, host, closeEntries, openEntries, lock, unlock, disconnect };
    // The notices sent instead of a slot, as GuestRoom::Notice.
    enum Notice : int16_t { none = 0, ready = -4, starting = -3, hostLeft = -2, emptySlot = -1 };
    using Drag = LinkScroll::Drag;
    static constexpr Drag startHeld = Drag(6); // The start button was pressed.
    static constexpr int linkWait = 1800, leaveWait = 40, acceptSound = 2, backSound = 3;

    struct Input {
        bool pressed = false, held = false; // The pen.
        int x = 0, y = 0;
        bool back = false;                  // B, pressed in this frame.
    };
    // What the host sends to all guests (020E9A60): the slot's bit, and the
    // slot with its player, or a notice.
    struct Message {
        uint16_t mask = 0;
        int16_t slot = 0;
        LinkPlayer player;
    };
    // A guest asking to join (the library's record of it).
    struct Guest {
        LinkPlayer player;
        uint16_t slot = 0;
        uint16_t kind = 0;
    };

    // `own` is this DS: the owner's nickname and the station's address.
    HostRoom(LinkRecord& record, const LinkPlayer& own) : record(record), ownPlayer(own) {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    int leaveTimer() const { return timer; }
    int linkTimer() const { return linkLeft; }
    Notice notice() const { return heard; }
    Drag drag() const { return held; }
    int scroll() const { return scrolling.position; }
    int bar() const { return scrolling.bar; }
    uint16_t shown() const { return drawn; }
    uint16_t sending() const { return pending; }
    uint16_t unsent() const { return notSent; }
    int nextSlot() const { return next; }
    bool lastSent() const { return delivered; }
    bool answered() const { return acknowledged; }
    int announced() const { return count; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    void setBrightness(int top, int bottom) { brightness = {top, bottom}; }

    // The number of players that a game needs: two for one-on-one play, three
    // or more for a game of 16.
    unsigned needed() const { return record.choice <= 1 ? 2 : 3; }
    bool canStart() const {
        const unsigned players = unsigned(std::bitset<16>(record.members).count());
        return record.choice <= 1 ? players == 2 : record.choice == 2 && players >= 3;
    }

    // 020CA4F4: a guest asks to join. While the game is being started the
    // library is told to turn everyone away (020C9FAC).
    template<class Host>
    bool join(const Guest& guest, Host& host) {
        if (gate != Gate::open) return false;
        if (guest.kind != record.kind) return false;
        if (std::bitset<16>(record.members).count() >= unsigned(record.playerLimit)) return false;
        record.members |= uint16_t(1u << guest.slot);
        if (std::bitset<16>(record.members).count() >= unsigned(record.playerLimit)) host.request(Request::closeEntries);
        record.players[guest.slot] = guest.player;
        return true;
    }

    // 020CA3C8: a guest dropped out. Once the start is on its way, the save
    // only notes it (02024BDC), and when the guests are ready nothing at all.
    template<class Host>
    void drop(unsigned slot, Host& host) {
        if (gate == Gate::locked) record.guestDropped = 1;
        if (gate != Gate::open) return;
        record.members &= uint16_t(~(1u << slot));
        if (int(std::bitset<16>(record.members).count()) < record.playerLimit) host.request(Request::openEntries);
    }

    // 020CA208: the library changed the beacon.
    void beaconChanged() { record.beaconBusy = 0; }

    // 020CA328: the library sent the last message, or failed to.
    void sent(bool done) {
        if (done) {
            delivered = true;
            notSent &= uint16_t(~pending);
            if (message.slot >= ready && message.slot <= hostLeft) heard = Notice(message.slot);
        } else {
            delivered = false;
        }
        acknowledged = true;
        pending = 0;
    }

    // One frame of the program, then the scroll bar. `wireless` is the state of
    // the library (02025D64): 1 idle, 4 hosting, 7 ready to host. `alone` is
    // 02025D74 == 1: no guest is linked, so nothing can be sent. `host` has
    // sound(number), request(Request), playerLimit(limit), describe(count) for
    // the game's description (020254F4's data, 02025D84), announce(count, open)
    // for the beacon (02024570), send(message) that tells whether the library
    // took it (0202521C), and ownNumber().
    template<class Host>
    void update(const Input& input, int wireless, bool alone, Host&& host) {
        if (current == Step::finished || leaving == Exit::gaveUp) return;
        forward = false;
        switch (current) {
        case Step::setup:  // 020C6E0C
            record.beaconBusy = 0;
            outcome = undecided;
            record.members = 0;
            record.addPlayer(ownPlayer);
            linkLeft = linkWait;
            forward = true;
            break;
        case Step::opening:  // 020C6C58
            if (linkLeft > 0) {
                --linkLeft;
                if (wireless == 1) {
                    host.request(Request::prepare);
                } else if (wireless == 4) {
                    forward = true;
                } else if (wireless == 7) {
                    if (record.choice <= 2) record.kind = uint16_t(record.choice);
                    count = int(std::bitset<16>(record.members).count());
                    host.describe(count);
                    host.playerLimit(record.playerLimit);
                    host.request(Request::reset);
                    host.request(Request::host);
                }
            } else {
                giveUp(host);
            }
            break;
        case Step::room:  // 020C63A0
            room(input, alone, host);
            break;
        case Step::closing:  // 020C618C
            if (outcome == back) {
                forward = true;
            } else if (outcome == start) {
                if (pending == 0 && !alone) {
                    // The slots once more, and then that the game starts.
                    const bool slotLeft = next < record.playerLimit;
                    send(slotLeft ? slotOf(next) : ready, host);
                    if (slotLeft && delivered) ++next;
                }
                if (std::bitset<16>(record.members).count() < needed()) {
                    giveUp(host);
                } else if (heard == ready) {
                    host.request(Request::unlock);
                    gate = Gate::closed;
                    forward = true;
                }
            }
            break;
        case Step::fading:  // 020C6144
            if (outcome == back) forward = true;
            else if (outcome == start) fadeOut();
            break;
        case Step::leaving:  // 020C5E90
            if (timer > 0) --timer;
            if (linkLeft > 0) {
                --linkLeft;
                if (wireless == 1 && timer <= 0) {
                    if (outcome == start) record.begin(true, host.ownNumber());
                    leaving = outcome == start ? Exit::game : Exit::hostList;
                    forward = true;
                } else if (wireless == 4 && alone) {
                    host.request(Request::disconnect);
                }
            } else {
                giveUp(host);
            }
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
        if (current != Step::finished && record.playerLimit >= 6) scrolling.update(held, input.pressed, input.y, host);
    }

private:
    enum class Gate : uint8_t { open, locked, closed };

    // The message for a slot: its player, or that it is empty.
    int16_t slotOf(int slot) const { return record.members >> slot & 1 ? int16_t(slot) : emptySlot; }

    // 0202521C: one message to all guests, about the slot `next`.
    template<class Host>
    void send(int16_t slot, Host& host) {
        message.mask = uint16_t(1u << next);
        message.slot = slot;
        message.player = next < 16 ? record.players[next] : LinkPlayer{};
        if (host.send(message)) pending = message.mask;
    }

    template<class Host>
    void room(const Input& input, bool alone, Host& host) {
        Notice notice = none;  // What to send instead of a slot in this frame.
        if (held == Drag::none) {
            const bool leave = input.back || (input.pressed && input.x >= 208 && input.y < 24);
            if (leave) {
                // The guests hear it first, unless there are none.
                notice = hostLeft;
                if (alone) heard = hostLeft;
            } else if (input.pressed) {
                if (input.x >= 96 && input.x < 144 && input.y >= 6 && input.y < 38) {
                    if (canStart()) {
                        host.request(Request::closeEntries);
                        host.request(Request::lock);
                        gate = Gate::locked;
                        held = startHeld;
                    }
                } else {
                    held = LinkScroll::touched(input.x, input.y);
                }
            }
        } else if (held == startHeld) {
            notice = starting;
        } else if (!input.held) {
            held = Drag::none;
        }

        // The beacon tells how many have joined, and whether there is room.
        bool changed = false;
        const uint16_t joined = record.members & ~drawn;
        if (joined && !record.beaconBusy) {
            notSent |= joined;
            drawn = record.members;
            changed = true;
        }
        if ((drawn & ~record.members) && !record.beaconBusy) {
            drawn = record.members;
            changed = true;
        }
        if (changed) {
            count = int(std::bitset<16>(record.members).count());
            record.beaconBusy = 1;
            host.announce(count, count < record.playerLimit);
        }

        // One slot a frame goes out to the guests, unless the last is still on its way.
        if (pending == 0 && !alone) {
            send(notice != none ? notice : slotOf(next), host);
            if (++next >= record.playerLimit) next = 0;
        }

        // 020C7224
        if (heard == starting) {
            next = 0;
            acknowledged = false;
            leave(start, acceptSound, host);
        } else if (heard == hostLeft) {
            leave(back, backSound, host);
        }
    }

    template<class Host>
    void leave(Result result, int sound, Host& host) {
        timer = leaveWait;
        linkLeft = linkWait;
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
        leaving = Exit::gaveUp; // The scene changes; the step stays.
    }

    LinkRecord& record;
    LinkPlayer ownPlayer;
    Step current = Step::setup;
    Result outcome = undecided;
    Exit leaving = Exit::none;
    Notice heard = none;
    Drag held = Drag::none;
    Gate gate = Gate::open;
    LinkScroll scrolling;
    Message message;
    bool forward = false, delivered = false, acknowledged = false;
    uint16_t drawn = 0, pending = 0, notSent = 0;
    int next = 0, timer = 0, linkLeft = 0, count = 0;
    std::array<int, 2> brightness{};
};

} // namespace spectrobes
