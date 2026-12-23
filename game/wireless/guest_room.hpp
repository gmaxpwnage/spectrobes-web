#pragma once

#include <array>
#include <cstdint>

#include "link_record.hpp"
#include "link_scroll.hpp"

// A guest's waiting room (ASUE ARM9 overlay 7, the step program at 020E58CC).
// After the player joins a game in the list of nearby games, the scene connects
// to the host, shows who else has joined and waits until the host starts the
// game, or the player or the host gives up.
namespace spectrobes {

class GuestRoom {
public:
    enum class Step : uint8_t { setup, connecting, waiting, closing, fading, leaving, finished };
    enum Result : int { undecided = -1, back = 0, start = 1 };
    // Where the scene goes when the room is done: the communication menu anew
    // (scene 02074614 at 020E57E8) when the link gives up, the list of nearby
    // games (020E5740) after leaving, or the game itself (scene 02074998 at 020E5B0C).
    enum class Exit : uint8_t { none, gaveUp, hostList, game };
    // What the scene asks of the wireless library: to set it up anew (02024520),
    // to join (020252E4), to drop the link (02025058), or to try again (0202514C).
    enum class Request : uint8_t { reset, join, disconnect, retry };
    // What the host sends besides players (020CA224).
    enum Notice : int16_t { none = 0, ready = -4, starting = -3, hostLeft = -2, playerLeft = -1 };
    using Drag = LinkScroll::Drag;
    static constexpr int linkWait = 1800, leaveWait = 40, acceptSound = 2, backSound = 3;

    struct Input {
        bool pressed = false, held = false; // The pen.
        int x = 0, y = 0;
        bool back = false;                  // B, pressed in this frame.
    };
    // A message of the host: a player who joined (slot 0 and up, with the
    // slots taken), or a notice (a negative slot, with the slots that left).
    struct Message {
        uint16_t members = 0;
        int16_t slot = 0;
        LinkPlayer player;
    };

    // `host` is the chosen station: its name and its address.
    GuestRoom(LinkRecord& record, const LinkPlayer& host) : record(record), hostPlayer(host) {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    int leaveTimer() const { return timer; }
    int linkTimer() const { return linkLeft; }
    Notice notice() const { return heard; }
    Drag drag() const { return held; }
    int scroll() const { return scrolling.position; }
    int bar() const { return scrolling.bar; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    void setBrightness(int top, int bottom) { brightness = {top, bottom}; }

    // 020CA224: the wireless library passes on what the host sent.
    void receive(const Message& message) {
        if (message.slot >= 0 && message.slot < 16) {
            record.members |= message.members;
            record.players[message.slot] = message.player;
        } else if (message.slot == playerLeft) {
            record.members &= uint16_t(~message.members);
        } else if (message.slot >= ready) {
            heard = Notice(message.slot);
        }
    }

    // One frame of the program, then the scroll bar. `wireless` is the state of
    // the library (02025D64): 1 idle, 4 connected, 8 failed. `host` has
    // sound(number), request(Request) and joining(choice, limit), and
    // ownNumber() for this station's number in a game of 16.
    template<class Host>
    void update(const Input& input, int wireless, Host&& host) {
        if (current == Step::finished || leaving == Exit::gaveUp) return;
        forward = false;
        switch (current) {
        case Step::setup:  // 020C5A28
            outcome = undecided;
            record.members = 0;
            record.addPlayer(hostPlayer);
            linkLeft = linkWait;
            forward = true;
            break;
        case Step::connecting:  // 020C58BC
            if (linkLeft > 0) {
                --linkLeft;
                if (wireless == 1) {
                    host.request(Request::reset);
                    host.joining(record.choice, record.playerLimit);
                    host.request(Request::join);
                } else if (wireless == 4) {
                    forward = true;
                } else if (wireless == 8) {
                    host.request(Request::retry);
                }
            } else {
                giveUp(host);
            }
            break;
        case Step::waiting:  // 020C55F8
            wait(input, host);
            break;
        case Step::closing:  // 020C5590
            if (outcome == back || (outcome == start && heard == ready)) forward = true;
            break;
        case Step::fading:  // 020C5548
            if (outcome == back) forward = true;
            else if (outcome == start) fadeOut();
            break;
        case Step::leaving:  // 020C52AC
            if (timer > 0) --timer;
            if (linkLeft > 0) {
                --linkLeft;
                if (wireless == 1 && timer <= 0) {
                    if (outcome == start) record.begin(false, host.ownNumber());
                    leaving = outcome == start ? Exit::game : Exit::hostList;
                    forward = true;
                } else if (wireless == 4) {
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
        // The bar and its arrows only exist for six players or more, and they
        // stop with the program, which frees their data.
        if (current != Step::finished && record.playerLimit >= 6) scrolling.update(held, input.pressed, input.y, host);
    }

private:
    template<class Host>
    void leave(Result result, int sound, Host& host) {
        timer = leaveWait;
        linkLeft = linkWait;
        outcome = result;
        host.sound(sound);
        forward = true;
    }

    template<class Host>
    void wait(const Input& input, Host& host) {
        if (held != Drag::none) {
            if (!input.held) held = Drag::none;
        } else if (input.back || (input.pressed && input.x >= 208 && input.y < 24)) {
            leave(back, backSound, host);
        } else if (input.pressed) {
            held = LinkScroll::touched(input.x, input.y);
        }
        // 020C7224: the host starts the game or leaves it.
        if (heard == starting) leave(start, acceptSound, host);
        else if (heard == hostLeft) leave(back, backSound, host);
    }

    // 020C9E58: both screens fade to white, then the step moves on.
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
    LinkPlayer hostPlayer;
    Step current = Step::setup;
    Result outcome = undecided;
    Exit leaving = Exit::none;
    Notice heard = none;
    Drag held = Drag::none;
    LinkScroll scrolling;
    bool forward = false;
    int timer = 0, linkLeft = 0;
    std::array<int, 2> brightness{};
};

} // namespace spectrobes
