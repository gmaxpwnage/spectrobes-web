// The score board of a one-on-one wireless game (ASUE, overlay 7). After a battle the host runs the step program at
// 020E5590, the guest the one at 020E5098: they link up, the winner gets a mark, and the teams are healed for the next
// round. A game that is decided goes on to 020E5428 or 020E4F84, where the host chooses whether to play again.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "duel_setup.hpp"
#include "link_record.hpp"
#include "../items/list_pictures.hpp"
#include "wireless_sprites.hpp"
#include "../items/equipment_model.hpp"
#include "../graphics/scene_camera.hpp"

namespace spectrobes {

struct DuelResult {
    // 020BF3B8. The camera is set even when the prize pair is absent.
    template<class Host>
    static void prize(int result, int guard, int armor, Host& host) {
        SceneCamera camera;
        camera.lens.farZ = 8388608;
        camera.lens.scale = 9830;
        camera.eye.z = 204800;
        host.camera(camera);
        if (result != 1) return;
        for (int item : {guard, armor}) {
            const auto model = EquipmentModel::fromItem(host.item(item));
            host.place(model, 8192, -81920);
        }
    }
    // What a station shows while it waits for the other one. 28 is a guest that waits for the answer.
    enum Shown : uint16_t { linkedShown = 25, watching = 26, ready = 27, guestWaits = 28, againShown = 29, endShown = 30 };
    enum Outcome : uint16_t { won = 1, drawn = 0xFFFF };  // save+0x10E4, the battle's result for this player
    // Each player's team record (save+0x990, 888 bytes) has three members of 112 bytes from +44.
    struct Member {
        enum Kind : uint16_t { none, partner, spectrobe };
        uint16_t kind = none, species = 0, health = 0, maximum = 0;  // +44, +46, +48 and +50
        uint16_t element = 0;                                        // +36
    };
    using Team = std::array<Member, 3>;

    std::array<int8_t, 2> wins{};     // save+0x167B
    int needed = 1, round = 0;        // save+0x1678 and +0x167D
    int kind = 0;                     // save+0x1948: 0 for a game of two, 2 for a tournament
    uint16_t outcome = drawn;
    int winner = -1;                  // save+0x10E6, the number of the player
    bool hosted = false;              // save+0x164A
    int timer = 180;                  // work+0x2C80
    std::array<Team, 2> teams{};

    // The winner may go on, or the host after a draw. The other player waits.
    constexpr bool decides() const { return outcome == won || (outcome == drawn && hosted); }

    // 020C01D4. The mark appears after half of the time. True once the time is over.
    template <class Host> bool award(Host& host) {
        if (winner >= 0 && timer == 90) {
            host.mark(winner, wins[unsigned(winner)]);
            ++wins[unsigned(winner)];
            host.sound(2);
        }
        if (--timer) return false;
        if (decides()) host.message(0x46B);
        return true;
    }

    // 020C00DC. What this station shows, then whether both go on.
    constexpr uint16_t shows(bool touched) const { return touched && decides() ? ready : watching; }
    template <class Host> bool wait(uint16_t first, uint16_t second, Host& host) {
        const auto knows = [](uint16_t state) { return state == watching || state == ready; };
        if ((first != ready && second != ready) || !knows(first) || !knows(second)) return false;
        timer = 60;
        host.sound(2);
        return true;
    }

    // 020BFFC8. All health bars fill up within a second. At the end the player's own health is full, too.
    template <class Host> bool heal(Host& host) {
        for (auto& team : teams)
            for (auto& member : team)
                if (member.kind) member.health = uint16_t(member.health + (member.maximum - member.health) / timer);
        host.drawHealth();
        if (--timer) return false;
        host.restorePlayer();
        host.sound(2);
        return true;
    }

    // 020BF900 and 020BFC44. The next program: the menu of the next round, the question, or the tournament's table
    uint32_t next(bool hosting) {
        if (kind == 2) return 0x020E4EE8;
        if (kind) return 0;
        if (wins[0] >= needed || wins[1] >= needed) return hosting ? 0x020E5428 : 0x020E4F84;
        ++round;
        return hosting ? 0x020E4F00 : 0x020E4F3C;
    }

    // Playing again. 020BF2D8 waits before the host sees the question, 020BF030 lets the host answer.
    struct Again {
        static constexpr int delay = 180, patience = 1800;
        enum Answer : int { unanswered = -1, again = 0, end = 1 };
        bool yes = false;       // scene+0x1374
        Answer answer = unanswered;
        struct Input {
            bool pressed = false;
            int x = 0, y = 0;
            uint16_t keys = 0;
        };
        // Touch an answer to move to it, touch it again to confirm. What the host shows from then on, or 0
        template <class Host> uint16_t choose(const Input& in, Host& host) {
            const auto pick = [&](bool choice) {
                if (yes == choice) return true;
                host.sound(1);
                yes = choice;
                return false;
            };
            bool confirmed = false;
            if (in.pressed) {
                if (in.y < 162 || in.y >= 174) return 0;
                if (in.x >= 56 && in.x < 104) confirmed = pick(true);
                else if (in.x >= 152 && in.x < 200) confirmed = pick(false);
            } else if (in.keys == 1) {
                confirmed = true;
            } else if (in.keys == 32 && !yes) {
                pick(true);
            } else if (in.keys == 16 && yes) {
                pick(false);
            }
            return !confirmed ? 0 : yes ? againShown : endShown;
        }
        // 020BF230. Both stations follow the host's answer once all guests wait for it.
        template <class Host> bool follow(uint16_t shown, bool guestsWait, Host& host) {
            if ((shown != againShown && shown != endShown) || !guestsWait) return false;
            answer = shown == againShown ? again : end;
            host.sound(2);
            return true;
        }
    };

    // The link of the stations after the battle, and its end once the players stop.
    struct Link {
        using Request = DuelSetup::Request;
        enum class Exit : uint8_t { none, gaveUp, menu };  // scenes 02074614 and 0207495C, both at 020E57E8
        int left = 1800;           // scene+0x638
        uint16_t shown = 0;        // scene+0x12E8
        bool forward = false;      // The step is over.
        Exit exit = Exit::none;
        uint32_t program = 0;      // The next program, if the step chose one.

        // 020BFD68 for the host, 020BFA24 for the guest. The sign and layers 0 and 1 below leave once both are there.
        template <class Host> void join(LinkRecord& record, bool hosting, int wireless, uint16_t first, uint16_t second, Host& host) {
            if (!countDown(record, host)) return;
            if (wireless == 5) {
                if (first == linkedShown && second == linkedShown) {
                    host.hideWaiting();
                    forward = true;
                } else {
                    shown = linkedShown;
                }
            } else if (hosting && wireless == 1) {
                host.request(Request::prepare);
            } else if (hosting && wireless == 7) {
                if (record.choice == 0 || record.choice == 2) record.kind = kindAfter(record);
                host.request(Request::undescribe);
                host.playerLimit(1);
                host.request(Request::reset);
                host.request(Request::unlock);  // From here the library reports who drops (020252C4 with 02024BDC).
                host.request(Request::host);
            } else if (!hosting && wireless == 1) {
                host.joining(kindAfter(record));
                host.playerLimit(1);
                host.request(Request::reset);
                host.request(Request::join);
            } else if (!hosting && wireless == 8) {
                host.request(Request::retry);
            }
        }

        // 020BEE88 and 020BEC84, after the prize models have moved. Another game starts with the menu of the round.
        template <class Host> void leave(LinkRecord& record, bool hosting, int answer, int wireless, bool alone, Host& host) {
            if (answer == Again::again) {
                forward = true;
                program = hosting ? 0x020E5CC8 : 0x020E4EA0;
            } else if (answer == Again::end && countDown(record, host)) {
                if (wireless == 0) {
                    forward = true;
                    exit = Exit::menu;
                } else if (wireless == 1) {
                    host.request(Request::end);
                    record.wirelessOn = 0;
                } else if (wireless == 5 && (alone || !hosting)) {
                    host.request(Request::disconnect);
                }
            }
        }

    private:
        // Games of two and of the tournament have kinds of their own while the results are up.
        static uint16_t kindAfter(const LinkRecord& record) { return record.choice == 0 ? 7 : 8; }
        template <class Host> bool countDown(LinkRecord& record, Host& host) {
            if (left > 0) {
                --left;
                return true;
            }
            host.request(Request::reset);
            record.linkOpen = 0;
            exit = Exit::gaveUp;
            return false;
        }
    };

    // Pictures
    struct Record {
        bool lower;
        int16_t x, y;
        uint32_t look, update = 0x020CB018, data = 0;
    };
    // The wins of a player are marks from the right, in the player's line (020C0A60). The mark depends on the game.
    static constexpr Record mark(int kind, int player, int number) {
        return {true, int16_t(224 - 32 * number), int16_t(60 + 80 * player), kind == 2 ? 0x020E5CECu : 0x020E5164u};
    }
    std::vector<Record> board() const {
        std::vector<Record> all{{true, 128, 90, 0x020E5158}, {true, 14, 24, 0x020E5C74}, {true, 14, 104, 0x020E53F8}};
        for (int player = 0; player < 2; ++player)
            for (int i = 0; i < wins[unsigned(player)]; ++i) all.push_back(mark(kind, player, i));
        return all;
    }
    static constexpr Record waitingSign{true, 128, 96, 0x020E5410, 0x020CB018, 0};  // until the other station is there, and with a message
    static constexpr Record answerCursor{true, 152, 172, 0x020E4F54, 0x020BF898, 0};
    static constexpr std::array<int, 2> cursorPlace(bool yes) { return {yes ? 56 : 152, 162}; }

    // The upper screen has the own team below and the other player's above, three places each (020C03C0).
    static constexpr int player(int half, int own) { return half == own ? 0 : 1; }
    struct Place {
        int16_t x, y;
        uint32_t look;
        uint16_t nameTile;          // on layer 5
        uint8_t healthColumn, healthLine;
        uint16_t bar;               // on the map of layer 15
    };
    static constexpr std::array<Place, 6> places{{{112, 112, 0x020E5BFC, 0x320, 17, 19, 0x28E}, {24, 120, 0x020E547C, 0x326, 6, 20, 0x2A3},
        {200, 120, 0x020E5314, 0x32C, 28, 20, 0x2B9}, {112, 16, 0x020E5A34, 0x306, 17, 7, 0x10E}, {24, 8, 0x020E5308, 0x300, 6, 6, 0x0E3},
        {200, 8, 0x020E5320, 0x30C, 28, 6, 0x0F9}}};
    static constexpr int portraitTile(int place, int strip) { return 0x0D + 16 * place - 4 * strip; }  // layer 12
    static constexpr int palette(int place) { return 8 + place; }
    static constexpr int partnerName = 0x44B;
    static constexpr uint32_t defeatedLook = 0x020E5350, defeatedUpdate = 0x020C0BE4;
    // Defeated members have a mark, which leaves when they are healed.
    static std::vector<Record> members(const std::array<Team, 2>& teams, int own) {
        std::vector<Record> all;
        for (int half = 0; half < 2; ++half)
            for (int i = 0; i < 3; ++i) {
                const int from = player(half, own);
                const Member& member = teams[unsigned(from)][unsigned(i)];
                const Place& place = places[unsigned(3 * half + i)];
                if (!member.kind) continue;
                if (!member.health) all.push_back({false, place.x, place.y, defeatedLook, defeatedUpdate, uint32_t(3 * from + i)});
                all.push_back({false, place.x, place.y, place.look});
            }
        all.push_back({false, 240, 176, 0x020E52D8, 0x020CAE00});
        return all;
    }
    static void updateDefeated(sprites::Sprite& s, bool open, const std::array<Team, 2>& teams) {
        if (!wireless::stays(s, open)) return;
        const Member& member = teams[s.data / 3][s.data % 3];
        if (member.kind && member.health) s.flags |= 2;
    }
    // 020BF898
    static void updateCursor(sprites::Sprite& s, bool open, bool yes) {
        if (!wireless::stays(s, open)) return;
        const auto at = cursorPlace(yes);
        list_screen::move(s, at[0], at[1]);
    }
    // 020C08BC. Three digits, and a bar of four tiles out of 32 (`bars` is 020DF4CC).
    static constexpr uint16_t digitTiles = 0x32E0;
    static constexpr uint32_t bars = 0x020DF4CC;
    template <class Half, class Put> static void drawHealth(const std::array<Team, 2>& teams, int own, Half&& half, Put&& put) {
        for (int place = 0; place < 6; ++place) {
            const Member& member = teams[unsigned(player(place / 3, own))][unsigned(place % 3)];
            const Place& at = places[unsigned(place)];
            const int health = member.kind ? member.health : 0, maximum = member.kind ? member.maximum : 1;
            for (int i = 0, value = health; i < 3; ++i, value /= 10) put(32 * at.healthLine + at.healthColumn - i, uint16_t(digitTiles + value % 10));
            const int length = health * 31 / maximum;
            for (int i = 0; i < 4; ++i) put(at.bar + i, half(bars + 8 * uint32_t(length) + 2 * uint32_t(i)));
        }
    }

    // 020C0C9C and 020BF654. Palettes and maps, and the tiles of a layer
    struct File {
        int number;
        bool tiles;
        int layer;
    };
    static constexpr std::array<File, 13> files{{{0x700, false, 0}, {0x6F2, true, 5}, {0x70E, false, 15}, {0x70F, false, 16}, {0x710, false, 17}, {0x701, false, 1},
        {0x6F0, true, 12}, {0x702, false, 2}, {0x6F3, true, 8}, {0x712, false, 19}, {0x713, false, 20}, {0x714, false, 21}, {0x703, false, 3}}};
    static constexpr File lastFile{0x6F4, true, 13};
    static constexpr std::array<File, 2> questionFiles{{{0x70B, false, 1}, {0x6FD, true, 12}}};
    using Panel = list_screen::Panel;
    static constexpr Panel upperName(int name, int own) { return {6, uint16_t(name == own ? 0x332 : 0x312), 1, 10, 0, 2, 0, 0}; }
    static constexpr Panel lowerName(int name) { return {10, uint16_t(768 + 30 * name), 2, 15, 0, 0, 0, 0}; }
    static constexpr Panel message{8, 828, 6, 24, 0, 0, 4, 0};      // 0x45E to clear it, 0x46B "touch the screen"
    static constexpr int question = 0x46C;                          // with the answers 0x46D and 0x46E below
    static constexpr std::array<int, 2> answers{48, 144};           // their middle
    static constexpr int answerLine = 18;
    // The sign of the question's screen (020BF590)
    static constexpr std::array<Record, 2> verdict(uint16_t outcome) {
        return {{{false, 128, 96, outcome == won ? 0x020E4F30u : 0x020E4F24u}, {false, 240, 176, 0x020E595C, 0x020CAD68}}};
    }
};

} // namespace spectrobes
