#pragma once

#include "tournament_ranking.hpp"
#include "link_scroll.hpp"

namespace spectrobes {

// Overlay 7, between rounds of a game of 16. Both screens accept the same
// commands. Organiser 020E4F6C and spectator 020E5074 use different exit programs.
struct TournamentIntermission {
    enum Command : uint16_t { idle = 68, quit = 69, proceed = 70 };
    enum Result : int { waiting = -1, quitting = 0, advancing = 1 };
    enum class Exit { stay, menu, table, standings };
    enum class Request { stopSending, reset, disconnect, cancel };

    Result result = waiting;
    int delay = 0, timeout = 0;
    enum class Role { spectator, organiser };
    using Drag = LinkScroll::Drag;
    Drag drag = Drag::none;
    int drawn = 0;
    struct Input {
        bool pressed = false, held = false;
        int x = 0, y = 0;
        uint16_t keys = 0;
    };
    bool confirming = false, yes = false;

    // 020AA8E4 and 020AB3C8. Clear the previous report bonus before sorting.
    template<class Host>
    void setup(LinkRecord& record, int scroll, Host& host) {
        record.reported = 0;
        result = waiting;
        drag = Drag::none;
        confirming = false;
        rankGuests(record);
        host.drawList(scroll, record.startMembers);
    }

    // 020AB204. Left selects Yes and right selects No. No starts selected.
    template<class Host>
    void ask(const LinkRecord& record, Host& host) {
        if (int8_t(record.start[5]) >= int8_t(record.start[0]) - 1) return;
        host.showQuestion(true);
        yes = false;
        confirming = true;
    }

    // 020AA740 and 020AAED4. The organiser keeps publishing its last command
    // until the shared copy comes back. The spectator publishes idle each frame.
    template<class Host>
    bool update(Role role, const LinkRecord& record, const std::array<LinkShared, 16>& shared,
                LinkShared& own, int scroll, const Input& input, Host& host) {
        const bool organiser = role == Role::organiser;
        if (organiser) own.linked = host.linked();
        else own.state = idle;
        const int x = input.x, y = input.y;
        if (confirming) {
            if ((input.keys == 32 && !yes) || (input.keys == 16 && yes)) {
                host.sound(1);
                yes = !yes;
            } else if (input.keys == 1) {
                if (yes) own.state = quit;
                else {
                    host.showQuestion(false);
                    confirming = false;
                }
            }
        } else if (drag == Drag::none) {
            if (organiser && ((input.keys & 2) || (input.pressed && x >= 208 && x < 256 && y < 24))) {
                ask(record, host);
            } else if (organiser && input.pressed && x >= 144 && x < 208 && y >= 2 && y < 34) {
                own.state = proceed;
            } else if (input.pressed && x >= 240 && x < 256) {
                if (y >= 64 && y < 182) drag = Drag::bar;
                else if (y >= 56 && y < 64) drag = Drag::up;
                else if (y >= 182 && y < 190) drag = Drag::down;
            }
        } else if (drag != Drag::row && !input.held) {
            drag = Drag::none;
        }
        if (drawn / LinkScroll::rowHeight != scroll / LinkScroll::rowHeight) {
            drawn = scroll;
            host.drawList(scroll, record.startMembers);
        }
        const bool forward = accept(shared, host);
        host.scrollLayers(scroll - 59);
        return forward;
    }

    // 020AB8B4. The organiser's second word determines which guests must agree.
    template<class Host>
    bool accept(const std::array<LinkShared, 16>& shared, Host& host) {
        const auto command = shared[0].state;
        if ((command != quit && command != proceed) || !guestsShow(shared, idle)) return false;
        if (command == quit) {
            host.request(Request::stopSending);
            timeout = 1800;
            result = quitting;
        } else {
            result = advancing;
        }
        delay = 40;
        return true;
    }

    // 020AA6D0 and 020AAE64. Fade starts on the frame after the counter reaches zero.
    bool fade(std::array<int, 2>& brightness) {
        if (result == waiting) return false;
        if (delay > 0) {
            --delay;
            return false;
        }
        if (result == advancing) return true;
        const bool done = brightness[0] == 31 && brightness[1] == 31;
        for (int& level : brightness)
            if (level < 31) ++level;
        return done;
    }

    // 020AA54C and 020AACD4. Only poll the library (02025D64) while waiting for shutdown.
    template<class Host>
    Exit leave(Role role, LinkRecord& record, Host& host) {
        if (result == advancing) {
            ++record.start[5];
            return int8_t(record.start[5]) < int8_t(record.start[0]) ? Exit::table : Exit::standings;
        }
        if (result != quitting) return Exit::stay;
        if (timeout <= 0) {
            host.request(Request::reset);
            record.linkOpen = 0;
            return Exit::menu;
        }
        --timeout;
        switch (host.linkState()) {
        case 0:
            record.linkOpen = 5;
            return Exit::menu;
        case 1:
            host.request(Request::disconnect);
            record.wirelessOn = 0;
            break;
        case 5:
            if (role == Role::spectator || host.linked() == 1) host.request(Request::cancel);
            break;
        }
        return Exit::stay;
    }
};

// The scene runner advances one step per frame. The three scroll sprites run
// afterwards, so a drag changes the list drawn on the following frame.
struct IntermissionScene {
    using Screen = TournamentIntermission;
    enum class Step { setup, running, fading, leaving, finished };
    Screen::Role role;
    Screen screen{};
    LinkScroll scrolling{119, 101, 72};
    LinkShared own{};
    std::array<int, 2> brightness{};
    Step step = Step::setup;
    Screen::Exit exit = Screen::Exit::stay;

    explicit IntermissionScene(Screen::Role role) : role(role) {}

    template<class Host>
    void frame(LinkRecord& record, const std::array<LinkShared, 16>& shared, const Screen::Input& input, Host& host) {
        switch (step) {
        case Step::setup:
            screen.setup(record, scrolling.position, host);
            if (role == Screen::Role::spectator) host.scrollLayers(scrolling.position - 59);
            step = Step::running;
            break;
        case Step::running:
            if (screen.update(role, record, shared, own, scrolling.position, input, host)) step = Step::fading;
            break;
        case Step::fading:
            if (screen.fade(brightness)) step = Step::leaving;
            break;
        case Step::leaving:
            exit = screen.leave(role, record, host);
            if (exit != Screen::Exit::stay) step = Step::finished;
            break;
        case Step::finished:
            return;
        }
        if (step != Step::finished) scrolling.update(screen.drag, input.pressed, input.y, host);
    }
};

} // namespace spectrobes
