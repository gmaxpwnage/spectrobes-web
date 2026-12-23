#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cstdint>
#include <cstring>

#include "link_scroll.hpp"

// The list of nearby games (ASUE ARM9 overlay 7, the step program at 020E5740).
// It follows the communication menu: the wireless library looks for other DS
// systems that offer the same kind of play, and the player joins one, opens a
// game of their own or goes back.
namespace spectrobes {

// What another DS announces, as the game keeps it (192 bytes).
struct Beacon {
    std::array<uint8_t, 192> bytes{};

    static constexpr unsigned addressAt = 4, gameAt = 0x4A, flagsAt = 0x4B, choiceAt = 80, stateAt = 82;
    static constexpr uint8_t spectrobes = 26;  // The number of this game.

    uint8_t game() const { return bytes[gameAt]; }
    bool open() const { return bytes[flagsAt] & 1; }  // Still takes players.
    uint16_t choice() const { return uint16_t(bytes[choiceAt] | bytes[choiceAt + 1] << 8); }
    bool sameStation(const Beacon& other) const {
        return std::memcmp(&bytes[addressAt], &other.bytes[addressAt], 6) == 0;
    }
};

class HostList {
public:
    enum class Step : uint8_t { setup, connecting, choosing, disconnecting, deciding, finished };
    // `back` returns to the menu (020E57E8), `own` opens a game (020E5800) and
    // `join` joins the chosen one (020E58CC).
    enum Result : int { undecided = -1, back = 0, own = 1, join = 2 };
    // What the pen holds: a chosen row, the scroll bar or one of its arrows.
    using Drag = LinkScroll::Drag;
    // What the scene asks of the wireless library.
    enum class Request : uint8_t { start, search, stopSearch, end };
    static constexpr unsigned slots = 16;
    static constexpr int lifetime = 1800, leaveWait = 40, rowHeight = LinkScroll::rowHeight;
    static constexpr int acceptSound = 2, backSound = 3;

    struct Input {
        bool pressed = false, held = false; // The pen.
        int x = 0, y = 0;
        bool back = false;                  // B, pressed in this frame.
    };

    // `choice` is what the player chose in the menu (save+0x1948). The save also
    // holds how many may play together (save+0x1950) and whether the wireless
    // library runs (save+0x1B64); the list changes both.
    HostList(unsigned choice, int playerLimit, bool wirelessOn)
        : choice(choice), limit(playerLimit), wirelessRunning(wirelessOn) {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    int leaveTimer() const { return timer; }
    uint16_t found() const { return uint16_t(occupied.to_ulong()); }
    int lifeLeft(unsigned slot) const { return lives[slot]; }
    const Beacon& beacon(unsigned slot) const { return beacons[slot]; }
    int chosen() const { return selected; }
    int scroll() const { return scrolling.position; }
    int bar() const { return scrolling.bar; }
    Drag drag() const { return held; }
    int playerLimit() const { return limit; }
    bool wirelessOn() const { return wirelessRunning; }

    // 020CA668: the wireless library heard a beacon.
    void hear(const Beacon& heard) {
        if (occupied.count() >= slots || heard.game() != Beacon::spectrobes || heard.choice() != uint16_t(choice))
            return;
        unsigned freeSlot = 0;
        for (int i = slots - 1; i >= 0; --i) {
            if (!occupied[i]) {
                freeSlot = unsigned(i);
                continue;
            }
            if (!beacons[i].sameStation(heard)) continue;
            // A known station: it lives on, or leaves the list once it is full.
            if (heard.open()) {
                std::memcpy(&beacons[i].bytes[Beacon::stateAt], &heard.bytes[Beacon::stateAt], 2);
                lives[i] = lifetime;
            } else {
                occupied[i] = false;
            }
            return;
        }
        if (!heard.open()) return;
        beacons[freeSlot] = heard;
        lives[freeSlot] = lifetime;
        occupied[freeSlot] = true;
    }

    // One frame of the program, then the scroll bar and its arrows. `wireless` is
    // the state of the library (02025D64): 0 stopped, 1 ready, 2 searching. `host`
    // has sound(number) and request(Request).
    template<class Host>
    void update(const Input& input, int wireless, Host&& host) {
        if (current == Step::finished) return;
        forward = false;
        switch (current) {
        case Step::setup:  // 020C78A0
            if (choice <= 1) limit = 2;
            else if (choice == 2) limit = 16;
            outcome = undecided;
            occupied.reset();
            selected = -1;
            forward = true;
            break;
        case Step::connecting:  // 020C7810
            if (wireless == 0) {
                host.request(Request::start);
                wirelessRunning = true;
            } else if (wireless == 1) {
                host.request(Request::search);
            } else if (wireless == 2) {
                forward = true;
            }
            break;
        case Step::choosing:  // 020C744C
            choose(input, host);
            break;
        case Step::disconnecting:  // 020C7408
            if (wireless == 1) forward = true;
            else if (wireless == 2) host.request(Request::stopSearch);
            break;
        case Step::deciding:  // 020C72C8
            if (outcome == back) {
                if (timer > 0) --timer;
                if (wireless == 0 && timer <= 0) forward = true;
                else if (wireless == 1) host.request(Request::end), wirelessRunning = false;
            } else if (outcome == own || outcome == join) {
                if (timer > 0) --timer;
                else forward = true;
            }
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
        // The bar stops with the program, which frees its data.
        if (current != Step::finished) scrolling.update(held, input.pressed, input.y, host);
    }

private:
    template<class Host>
    void leave(Result result, int sound, Host& host) {
        timer = leaveWait;
        outcome = result;
        host.sound(sound);
        forward = true;
    }

    template<class Host>
    void choose(const Input& input, Host& host) {
        const int x = input.x, y = input.y;
        if (held != Drag::none) {
            if (!input.held) held = Drag::none;
        } else if (input.back || (input.pressed && x >= 208 && y < 24)) {
            leave(back, backSound, host);
        } else if (input.pressed) {
            if (x >= 24 && x < 152 && y >= 6 && y < 38) {
                leave(own, acceptSound, host);
            } else if (x >= 24 && x < 232 && y >= 48 && y < 192) {
                int& scrolled = scrolling.position;
                const int row = (y - 48 + scrolled) / rowHeight;
                if (occupied[row]) {
                    // The chosen row scrolls into view.
                    const int above = row * rowHeight - scrolled;
                    if (above < 0) scrolled += above;
                    else if (above > 112) scrolled += above - 112;
                    leave(join, acceptSound, host);
                    selected = row;
                    held = Drag::row;
                }
            } else {
                held = LinkScroll::touched(x, y);
            }
        }
        // A station that is not heard for 1800 frames leaves the list.
        for (unsigned i = 0; i < slots; ++i)
            if (occupied[i] && --lives[i] <= 0) occupied[i] = false;
    }

    unsigned choice;
    Step current = Step::setup;
    Result outcome = undecided;
    int limit;
    bool wirelessRunning;
    bool forward = false;
    int timer = 0, selected = 0;
    LinkScroll scrolling;
    Drag held = Drag::none;
    std::bitset<slots> occupied;
    std::array<int, slots> lives{};
    std::array<Beacon, slots> beacons{};
};

} // namespace spectrobes
