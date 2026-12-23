#pragma once

#include <array>
#include <cstdint>

#include "link_record.hpp"

// The menu before each round of a one-on-one wireless battle (ASUE ARM9 overlay
// 7): the host runs the step program at 020E4F00, the guest the one at
// 020E4F3C. The players pick the battle, a change of team or of items, or the
// host leaves. For a battle both stations build their team records and swap
// them through the library's block transfer before the battle scene starts.
//
// The stations agree through the states they share each frame (see
// rules_room.hpp): a step shows a number and moves on once both stations show
// it, 20 to leave, 22 to fight (21 when a player changes their mind), 23 when
// linked for the battle, and 24 when the transfer is over.
namespace spectrobes {

// What a linked battle keeps in the save besides the link record.
struct LinkBattleSave {
    std::array<std::array<uint8_t, 888>, 2> teams{}; // save+0x990: the host's team record, then the guest's.
    uint16_t battleArgument = 0; // save+0x10A8
    uint16_t battleMode = 0;     // save+0x10AA: 2 for a linked battle.
    uint16_t hp = 0, maxHp = 0;  // save+0x15FC and save+0x15FE

    // 0201683C: the battle's mode and argument, and marks cleared in both teams.
    void begin(uint16_t mode, uint16_t argument) {
        battleMode = mode;
        battleArgument = argument;
        for (auto& team : teams)
            for (unsigned i = 0x314; i < 0x318; ++i) team[i] = 0;
    }
};

class DuelSetup {
public:
    enum class Step : uint8_t {
        setup, fadingIn, choosing, confirming, preparing, settling, linking, sending, finishing, closing, leaving, finished
    };
    enum Result : int { undecided = -1, back = 0, battle = 1, team = 2, items = 3 };
    enum Shown : uint16_t { leaveShown = 20, changedMind = 21, battleShown = 22, linkedShown = 23, sentShown = 24 };
    // Where the scene goes: the communication menu anew (scene 02074614 at
    // 020E57E8) when the link gives up; the menu through the scene at 0207495C;
    // the battle (scene 02074DD0, then 020E5590 or 020E5098); the team
    // selection (020740B0) or the item screen (02073E1C), both coming back to
    // this program.
    enum class Exit : uint8_t { none, gaveUp, menu, battle, team, items };
    // What the scene asks of the wireless library: to set it up anew
    // (02024520), to get ready to host (02025C7C), to clear the game's
    // description (02025D84), to host (020254F4), to join the partner
    // (02026960), to try again (0202514C), to stop (02024FC8), to drop the link
    // (02025058), to stop noting who drops (020252C4 with nothing), to open the
    // block transfer (02050CB0 for the host, 02050BE8 for the guest), to send
    // the team (020CC080), to wait for the other's (020CBFD8) and to close the
    // transfer (020CC070 and 02050B24).
    enum class Request : uint8_t {
        reset, prepare, undescribe, host, join, retry, end, disconnect, unlock, openTransfer, sendTeam, listen, closeTransfer
    };
    // The battle's fields in the scene's work (work+0x12EC): the side, then three cleared.
    struct BattleLink {
        int side = 0, first = 0, second = 0, third = 0;
    };
    struct Input {
        bool pressed = false; // The pen, pressed in this frame.
        int x = 0, y = 0;
        bool back = false;    // B, pressed in this frame.
    };
    static constexpr int linkWait = 1800, leaveWait = 40, acceptSound = 2, backSound = 3;

    DuelSetup(LinkRecord& record, LinkBattleSave& save, bool hosting) : record(record), save(save), hosting(hosting) {}

    Step step() const { return current; }
    Result result() const { return outcome; }
    Exit exit() const { return leaving; }
    int leaveTimer() const { return timer; }
    int linkTimer() const { return linkLeft; }
    bool mindChanged() const { return cancel; }
    uint16_t shown() const { return own; }
    const BattleLink& battleLink() const { return fields; }
    int screenBrightness(unsigned screen) const { return brightness[screen]; }
    void setBrightness(int top, int bottom) { brightness = {top, bottom}; }

    // One frame. `wireless` is the state of the library (02025D64), `alone`
    // whether no guest is linked (02025D74 == 1), `hostShows` and `guestShows`
    // what the two stations shared, and `sent` whether the transfer is over
    // (020E9A4C). `host` has sound(number), request(Request), playerLimit(n),
    // joining(kind), buildTeam(side) (020168A0) and received(side), the other
    // station's team record.
    template<class Host>
    void update(const Input& input, int wireless, bool alone, uint16_t hostShows, uint16_t guestShows, bool sent, Host&& host) {
        if (current == Step::finished || leaving == Exit::gaveUp) return;
        forward = backward = false;
        switch (current) {
        case Step::setup:  // 020C2AC0 and 020C1D4C
            outcome = undecided;
            forward = true;
            break;
        case Step::fadingIn:  // 020C9F04
            if (!brightness[0] && !brightness[1]) forward = true;
            for (int& level : brightness)
                if (level) --level;
            break;
        case Step::choosing:  // 020C27AC and 020C1AF8
            choose(input, hostShows, host);
            break;
        case Step::confirming:  // 020C2534 and 020C1890
            confirm(input, hostShows, guestShows, host);
            break;
        case Step::preparing:  // 020C24A0 and 020C17F8
            if (outcome == battle) {
                fields = {hosting ? 0 : 1, 0, 0, 0};
                save.begin(2, 0);
                save.hp = save.maxHp;
                host.buildTeam(side());
                linkLeft = linkWait;
            }
            forward = true;
            break;
        case Step::settling:  // 020C23C4 and 020C1728
            if (outcome != battle) {
                forward = true;
            } else if (countDown(host)) {
                if (wireless == 1) {
                    linkLeft = linkWait;
                    forward = true;
                } else if (wireless == 5 && (alone || !hosting)) {
                    host.request(Request::disconnect);
                }
            }
            break;
        case Step::linking:  // 020C21B0 and 020C1538
            if (outcome != battle) forward = true;
            else if (countDown(host)) link(wireless, hostShows == linkedShown && guestShows == linkedShown, host);
            break;
        case Step::sending:  // 020C2150 and 020C14D8
            if (outcome != battle || sent) forward = true;
            break;
        case Step::finishing:  // 020C2078 and 020C1410
            if (outcome != battle) {
                forward = true;
            } else if (hostShows == sentShown && guestShows == sentShown) {
                host.request(Request::closeTransfer);
                record.wirelessOn = 1;
                save.teams[1 - side()] = host.received(1 - side());
                if (hosting) host.request(Request::unlock);
                linkLeft = linkWait;
                forward = true;
            } else {
                own = sentShown;
            }
            break;
        case Step::closing:  // 020C2000 and 020C1398
            linkLeft = linkWait;
            if (outcome < back || outcome > items) forward = true;
            else if (timer > 0) --timer;
            else fadeOut();
            break;
        case Step::leaving:  // 020C1D8C and 020C113C
            leave(wireless, alone, host);
            break;
        case Step::finished:
            break;
        }
        if (forward) current = Step(int(current) + 1);
        else if (backward) current = Step(int(current) - 1);
    }

private:
    int side() const { return hosting ? 0 : 1; }
    uint16_t battleKind() const { return record.choice == 0 ? 5 : 6; }

    template<class Host>
    void pick(Result result, int sound, Host& host) {
        timer = leaveWait;
        if (result == back) linkLeft = linkWait;
        if (result == back || result == battle) cancel = false;
        outcome = result;
        host.sound(sound);
        forward = true;
    }

    // The host leaves with B or the corner; a guest follows when the host shows 20.
    template<class Host>
    void choose(const Input& input, uint16_t hostShows, Host& host) {
        const bool leave = hosting ? input.back || (input.pressed && input.x >= 208 && input.y < 24) : hostShows == leaveShown;
        if (leave) {
            if (record.choice == 0) pick(back, backSound, host);
            return;
        }
        if (!input.pressed || input.x < 112 || input.x >= 240) return;
        if (input.y >= 40 && input.y < 72) pick(battle, acceptSound, host);
        else if (input.y >= 96 && input.y < 128) pick(team, acceptSound, host);
        else if (input.y >= 152 && input.y < 184) pick(items, acceptSound, host);
    }

    template<class Host>
    void confirm(const Input& input, uint16_t hostShows, uint16_t guestShows, Host& host) {
        if (outcome == back) {
            if (timer > 0) {
                --timer;
                return;
            }
            if (hostShows == leaveShown && guestShows == leaveShown) {
                if (hosting) host.request(Request::unlock);
                linkLeft = linkWait;
                host.sound(backSound);
                forward = true;
            }
            own = leaveShown;
        } else if (outcome == battle) {
            if (hostShows == battleShown && guestShows == battleShown) {
                if (hosting) host.request(Request::unlock);
                timer = 0;
                linkLeft = linkWait;
                host.sound(acceptSound);
                forward = true;
                return;
            }
            // Another choice while the other player decides takes the battle back.
            if (input.pressed && input.x >= 112 && input.x < 240 &&
                ((input.y >= 96 && input.y < 128) || (input.y >= 152 && input.y < 184)))
                cancel = true;
            if (!cancel) {
                own = battleShown;
            } else {
                own = changedMind;
                outcome = undecided;
                host.sound(acceptSound);
                backward = true;
            }
        } else {
            forward = true;
        }
    }

    template<class Host>
    void link(int wireless, bool linked, Host& host) {
        if (hosting && wireless == 1) {
            host.request(Request::prepare);
        } else if (hosting && wireless == 7) {
            if (record.choice == 0 || record.choice == 2) record.kind = battleKind();
            host.request(Request::undescribe);
            host.playerLimit(2);
            host.request(Request::reset);
            host.request(Request::openTransfer);
            record.wirelessOn = 2;
            host.request(Request::sendTeam);
            host.request(Request::host);
        } else if (!hosting && wireless == 1) {
            host.joining(battleKind());
            host.playerLimit(2);
            host.request(Request::reset);
            host.request(Request::openTransfer);
            record.wirelessOn = 2;
            host.request(Request::sendTeam);
            host.request(Request::join);
        } else if (!hosting && wireless == 8) {
            host.request(Request::retry);
        } else if (wireless == 5) {
            if (linked) {
                host.request(Request::listen);
                forward = true;
            } else {
                own = linkedShown;
            }
        }
    }

    template<class Host>
    void leave(int wireless, bool alone, Host& host) {
        if (outcome == team || outcome == items) {
            leaving = outcome == team ? Exit::team : Exit::items;
            forward = true;
            return;
        }
        if (outcome != back && outcome != battle) return;
        if (!countDown(host)) return;
        if (wireless == 0 && outcome == back) {
            leaving = Exit::menu;
            forward = true;
        } else if (wireless == 1 && outcome == back) {
            host.request(Request::end);
            record.wirelessOn = 0;
        } else if (wireless == 1) {
            leaving = Exit::battle;
            forward = true;
        } else if (wireless == 5 && (alone || !hosting)) {
            host.request(Request::disconnect);
        }
    }

    // The link has 1800 frames for each step; then the scene gives up.
    template<class Host>
    bool countDown(Host& host) {
        if (linkLeft > 0) {
            --linkLeft;
            return true;
        }
        host.request(Request::reset);
        record.linkOpen = 0;
        leaving = Exit::gaveUp;
        return false;
    }

    // 020C9E58
    void fadeOut() {
        if (brightness[0] == 31 && brightness[1] == 31) forward = true;
        for (int& level : brightness)
            if (level < 31) ++level;
    }

    LinkRecord& record;
    LinkBattleSave& save;
    bool hosting;
    Step current = Step::setup;
    Result outcome = undecided;
    Exit leaving = Exit::none;
    BattleLink fields;
    uint16_t own = 0;
    bool forward = false, backward = false, cancel = false;
    int timer = 0, linkLeft = 0;
    std::array<int, 2> brightness{};
};

} // namespace spectrobes
