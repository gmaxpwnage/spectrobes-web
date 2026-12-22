// The title screen looks for a nearby wireless game (ASUE, overlay 6, 020A2428 to 020A39E8).
//
// With no reward yet the title starts the wireless library, scans the channels one after the other and leaves
// 2 in the save's `saveState` when a station with one of the known game ids answers. The library calls back
// after each request; every callback starts the next one. The original can also host a game or share data
// (020E0B00, 020E0B30 and 020E0B38), but nothing in the overlay turns that on.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>

namespace spectrobes::title {

struct GameSearch {
    enum class State : uint32_t { stopped = 0, failed = 1, busy = 2, hosting = 3, joined = 4 };  // 020E0B14
    enum class Goal : uint32_t { off = 0, failed = 1, host = 3, join = 4 };                      // 020E0B24

    // The requests to the wireless library and the callbacks that they name.
    enum class Request {
        enable,        // 0204D7D4, 020A3358
        powerOn,       // 0204D744, 020A31E0
        listen,        // 0204CEF4, 020A3148
        scan,          // 0204D2EC, 020A2C9C
        endScan,       // 0204D124, 020A2BE4
        connect,       // 0204D048, 020A2A80
        setHost,       // 0204D504, 020A2FC4
        startHost,     // 0204D434, 020A2E6C
        port,          // 0204CE14, 020A27CC
        transfer,      // 0204DA48, 020A2934
        reset,         // 0204D654, 020A3064
        powerOff,      // 0204D6FC, 020A3170
        disable,       // 0204D78C, 020A32BC
        closePort,     // 0204CE14 without a callback
        finish,        // 0204C4AC
    };
    static constexpr int accepted = 0, waiting = 2;  // results: done, or a callback follows

    // What a callback gets: the error at +2, a code at +4, +8 or +10.
    struct Event {
        uint16_t error = 0, transfer = 0, code = 0, guest = 0;
    };
    struct Station {
        uint16_t infoLength = 0;  // +60
        uint32_t game = 0;        // +68
    };
    struct Host {
        std::function<int(Request)> request;
        std::function<uint16_t()> channels;   // 0204CB1C, a bit for each channel that may be used
        std::function<uint16_t()> scanTime;   // 0204C92C
        std::function<uint16_t()> hostPeriod; // 0204C9D0
        std::function<void()> found;          // the save's `saveState` becomes 2
    };

    static constexpr uint16_t firstChannel = 1;
    static constexpr std::array<uint32_t, 3> knownGames{0x40120, 18, 0x3FFF80};

    State state = State::stopped;
    Goal goal = Goal::off;
    uint16_t guest = 0;     // 020E0AF8
    uint16_t hosted = 0;    // 020E0AE8, counts the hosted games
    uint32_t error = 0;     // 020E0B4C
    uint16_t channel = 0, time = 0;  // of the scan
    uint16_t period = 0;    // of the hosted game

    // 020A3840 (the memory is the host's), then 020A35B0
    void open() { state = State::stopped, guest = 0, error = 0; }
    void join(const Host& h) { start(h, Goal::join); }      // 020A35B0
    void host(const Host& h) { start(h, Goal::host); }      // 020A363C

    // 020A3534. Each frame once the title wants the search to end. True after the library has stopped.
    bool close(const Host& h) {
        switch (state) {
        case State::stopped:  // 020A36C8, which also returns the memory
            h.request(Request::closePort);
            h.request(Request::finish);
            return true;
        case State::busy: goal = Goal::off; break;
        case State::hosting: case State::joined: giveUp(h); break;
        default: break;
        }
        return false;
    }

    // The callback of `request`
    void answer(Request request, const Event& e, const Station& station, const Host& h) {
        const bool off = goal == Goal::off, hostGoal = goal == Goal::host, joinGoal = goal == Goal::join;
        switch (request) {
        case Request::enable:
        case Request::powerOff:
            if (e.error) state = State::failed;
            else if (off) later(h, Request::disable);
            else if (hostGoal || joinGoal) later(h, Request::powerOn);
            break;
        case Request::powerOn:
            if (e.error) state = State::failed;
            else if (off) later(h, Request::powerOff);
            else if (hostGoal) { if (listen(h)) prepareHost(h); }
            else if (joinGoal) { if (listen(h)) firstScan(h); }
            break;
        case Request::listen:  // the library reports a fault on its own
            if (e.error == 8) goal = Goal::failed, state = State::failed;
            break;
        case Request::scan:
            if (e.error) stop(h);
            else if (off || hostGoal) hostGoal ? endScan(h) : reset(h);
            else if (joinGoal) scanned(e, station, h);
            break;
        case Request::endScan:
            if (e.error) stop(h);
            else if (off) later(h, Request::powerOff);
            else if (hostGoal) prepareHost(h);
            else if (joinGoal) orStop(h, Request::connect);
            break;
        case Request::connect:
            if (e.error) stop(h);
            else if (off || hostGoal) { if (state != State::busy) reset(h); }
            else if (joinGoal) connected(e, h);
            break;
        case Request::setHost:
            if (e.error) stop(h);
            else if (off || joinGoal) reset(h);
            else if (hostGoal) orStop(h, Request::startHost);
            break;
        case Request::startHost:
            if (e.error) { stop(h); break; }
            if (e.code != 0) break;  // guests come and go
            guest = 0;
            if (off || joinGoal) reset(h);
            else if (hostGoal) transfer(h);
            break;
        case Request::transfer:
            if (e.error) {
                if (e.error != 9 && e.error != 13 && e.error != 15) giveUp(h);
            } else if (e.transfer == 10) {
                if (off) reset(h);
                else if (hostGoal || joinGoal) error = 1, state = State(goal);
            }
            break;
        case Request::reset:
            if (e.error) { state = State::failed; break; }
            guest = 0;
            if (off) later(h, Request::powerOff);
            else if (hostGoal) prepareHost(h);
            else if (joinGoal) firstScan(h);
            break;
        case Request::disable:
            if (e.error) { state = State::failed; break; }
            if (off || hostGoal || joinGoal) state = State::stopped;
            if (hostGoal) host(h);
            else if (joinGoal) join(h);
            break;
        default: break;  // 020A27CC only passes data to the shared part
        }
    }

private:
    void start(const Host& h, Goal wanted) {
        // What already runs is left alone.
        if (state == State::failed || uint32_t(state) == uint32_t(wanted)) return;
        const State before = state;
        if (before != State::busy) state = State::busy;
        goal = wanted;
        if (before == State::stopped) later(h, Request::enable);
        else if (before != State::busy) reset(h);
    }
    // 020A26EC, 020A2724, 020A275C and 020A2794
    void later(const Host& h, Request request) {
        if (h.request(request) != waiting) state = State::failed;
    }
    // 020A2660. A failure is not forgotten.
    void reset(const Host& h) {
        if (state != State::failed) state = State::busy;
        later(h, Request::reset);
    }
    void stop(const Host& h) { goal = Goal::off, reset(h); }
    void giveUp(const Host& h) { state = State::busy, stop(h); }
    void orStop(const Host& h, Request request) {
        if (h.request(request) != waiting) stop(h);
    }
    // 020A26B4
    bool listen(const Host& h) {
        if (h.request(Request::listen) == accepted) return true;
        state = State::failed;
        return false;
    }
    void endScan(const Host& h) { orStop(h, Request::endScan); }
    // 020A34D4
    void prepareHost(const Host& h) {
        period = h.hostPeriod();
        ++hosted;
        orStop(h, Request::setHost);
    }
    // 020A344C
    void firstScan(const Host& h) {
        channel = firstChannel;
        time = h.scanTime();
        orStop(h, Request::scan);
    }
    // 020A33C8. The next channel in use after this one, from 1 to 16
    void nextChannel(const Host& h) {
        const unsigned allowed = h.channels();
        for (unsigned i = 0; allowed && i < 16; ++i) {
            const unsigned next = (channel + i) % 16;
            if (allowed >> next & 1) {
                channel = uint16_t(next + 1);
                return;
            }
        }
    }
    void scanned(const Event& e, const Station& station, const Host& h) {
        if (e.code != 4 && e.code != 5) return giveUp(h);
        const bool known = std::find(knownGames.begin(), knownGames.end(), station.game) != knownGames.end();
        if (e.code == 5 && station.infoLength >= 8 && known) {
            h.found();
            return endScan(h);
        }
        nextChannel(h);
        orStop(h, Request::scan);
    }
    void connected(const Event& e, const Host& h) {
        switch (e.code) {
        case 6: case 8: case 26: break;
        case 7:
            guest = e.guest;
            if (state != State::joined) transfer(h);
            break;
        case 9:
            goal = Goal::off;
            if (state != State::busy) reset(h);
            break;
        default: giveUp(h);
        }
    }
    // 020A249C
    void transfer(const Host& h) {
        if (h.request(Request::port) != accepted) return stop(h);
        orStop(h, Request::transfer);
    }
};

} // namespace spectrobes::title
