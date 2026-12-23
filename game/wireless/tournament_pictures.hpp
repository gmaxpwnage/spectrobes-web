// What the screens of a tournament over the wireless link show (ASUE, overlay 7): the sprites that 12 routines place
// (020A7F00 to 020B128C) and their callbacks (020A9984 to 020A9DD0, 020AB94C, 020AB9C0, 020B1E0C to 020B3BF0, 020CAD68
// to 020CB018), with the files and texts of each screen. The rules are in the tournament_*.hpp headers.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../items/list_pictures.hpp"
#include "wireless_sprites.hpp"

namespace spectrobes {

struct TournamentPictures {
    using Sprite = sprites::Sprite;
    enum Pen : uint8_t { guestHeld = 1, barHeld, upHeld, downHeld, asking };

    struct Entrant {
        int score = 0;   // counters[0] in the link record, 0 for none
        int result = 0;  // counters[1]: 1 won, 0xFFFF lost
    };
    // What the callbacks see and change
    struct View {
        bool open = true;               // The step of the scene still has its memory. Sprites of a closed one leave.
        int step = 0;                   // +1580
        int pen = 0, x = 0, y = 0;
        bool pressed = false;
        int command = 0;                // the organiser's (+4770)
        std::array<uint16_t, 16> shared{};  // what the linked stations show (+4770 + 4 * station)
        uint16_t linked = 0;            // +4772, one bit for each
        int page = 0;                   // Eight places of the table are shown at a time.
        int barAt = 0, scroll = 0;      // of the list of guests, 0 to 101 and 0 to 119
        std::array<int, 3> podium{};    // slots of the players
        bool podiumFull = false;        // +4972
        bool yes = false;               // +4980
        int guest = 0, row = 0;         // the guest whom the pen drags, and the place in the list
        bool cleared = false;           // The podium was just cleared.
        int seated = 0;                 // how many guests have a place in the table
        int round = 0;                  // save+0x167D
        uint16_t members = 0;           // who started, bit 0 for the organiser
        std::array<int, 16> table{};    // slots by place
        uint16_t playing = 0, reported = 0, late = 0;  // save+0x1900, +0x1902 and +0x1904
        std::array<Entrant, 16> entrants{};
        int own = 0;                    // the slot of this station's player
        int minutes = 0, seconds = 0, frames = 0;
        int signal = 0;                 // 0204CA74
        // 02057054
        constexpr int places() const {
            int count = 0;
            for (unsigned i = 1; i < 16; ++i) count += members >> i & 1;
            return count & ~1;
        }
        // 020CA99C. Every linked guest shows `state`.
        constexpr bool agreed(int state) const {
            for (unsigned i = 1; i < 16; ++i)
                if (linked >> i & 1 && shared[i] != state) return false;
            return true;
        }
    };

    // Results fly in from the side: 020B2AA8, 020B2B28, 020B2CD8, 020B2D58 and 020B28F0. The place is the resting one.
    // The table at `path` has a step for each word pair of the script.
    struct Flight {
        uint32_t path;
        int left, top;
    };
    static constexpr uint32_t wonPath = 0x020DEF14, lostPath = 0x020DF004, latePath = 0x020DF0F4;
    static constexpr Flight flight(uint32_t setup) {
        switch (setup) {
        case 0x020B2AA8: return {lostPath, -80, 24};
        case 0x020B2B28: return {lostPath, -80, 48};
        case 0x020B2CD8: return {wonPath, -80, 24};
        case 0x020B2D58: return {wonPath, -80, 48};
        default: return {latePath, -64, 48};
        }
    }
    template <class Word> static void place(uint32_t setup, Sprite& s, Word&& word) {
        const Flight f = flight(setup);
        s.field1C = uint32_t(s.data & 1 ? 256 : f.left) << 16;
        s.field20 = uint32_t(int(s.data >> 1) * 32 + f.top) << 16;
        fly(s, f.path, 0, word);
    }

    template <class Word, class Event> static void update(uint32_t callback, Sprite& s, View& v, Word&& word, Event&& event) {
        using list_screen::move;
        using list_screen::show;
        using wireless::hide;
        if (!wireless::stays(s, v.open)) return;
        const int data = int(s.data);
        const bool dragging = v.pen == guestHeld;
        const auto lookOf = [&](uint32_t table, int i) { show(s, word(table + 4 * uint32_t(i)), word); };
        const auto ended = [&] { return word(s.script) == 0x0201D3BC; };  // The script stands on its last command.
        const auto seat = [&](int i) { return v.table[unsigned(i + 8 * v.page)]; };
        const auto has = [](uint16_t mask, int slot) { return (mask >> slot & 1) != 0; };
        const auto result = [&](uint32_t path, bool shown) {
            if (!shown) return hide(s);
            if (s.wait == 1) fly(s, path, (s.script - word(s.active + 8)) / 8, word);
        };
        switch (callback) {
        case 0x020CB018: return;
        // The strength of the signal, in three sizes
        case 0x020CAD68: return lookOf(0x020DAB18, v.signal);
        case 0x020CAE00: return lookOf(0x020DAAF8, v.signal);
        case 0x020CAE98: return lookOf(0x020DAAE8, v.signal);
        case 0x020CAF30: if (!v.step) show(s, 0x020E5218, word); return;
        case 0x020CAFA4: if (!v.step) show(s, 0x020E55FC, word); return;
        case 0x020AB94C: if (v.step == 1) show(s, 0x020E51F4, word); return;
        case 0x020AB9C0:  // the cursor of the question
            return v.pen == asking ? move(s, v.yes ? 48 : 160, 110) : hide(s);

        // The podium: the button that ends the placing, the one that clears, and the places that are free
        case 0x020A9984:
            if (s.active == 0x020E4EC4) {
                if (ended()) show(s, 0x020E556C, word);
            } else if (!v.podiumFull) {
                show(s, 0x020E5578, word);
            } else if ((v.command & 0xF000) != 0x1000) {
                show(s, 0x020E556C, word);
            } else if (v.agreed(71)) {
                show(s, 0x020E4EC4, word);
            }
            return;
        case 0x020A9AC8:
            if (v.cleared) v.cleared = false, s.active = 0x020E51DC, list_screen::restart(s, word);
            if (s.active == 0x020E51DC && ended()) show(s, 0x020E57DC, word);
            return;
        case 0x020A9B80: if (!dragging || v.podium[unsigned(data)]) hide(s); return;
        case 0x020B2F00: return player(s, v, v.podium[unsigned(data)], 0x020DCF68, 0x020DCF24, word);
        case 0x020B330C: return score(s, v, v.podium[unsigned(data)], v.podium[unsigned(data)] == v.own ? 0x020DBCEC : 0x020DBCC8, word);

        // The list of guests: the frame in the list, the guest there and the one that the pen drags
        case 0x020A9C10: case 0x020B242C: return dragging ? move(s, v.row % 2 * 120 + 1, v.row / 2 * 32 + 56 - v.scroll) : hide(s);
        case 0x020A9CD0: case 0x020B24E8:
            if (!dragging) return hide(s);
            lookOf(0x020E6104, v.guest);
            return move(s, v.row % 2 * 120 + 4, v.row / 2 * 32 + 60 - v.scroll);
        case 0x020A9DD0: case 0x020B3BF0:
            if (!dragging) return hide(s);
            lookOf(0x020E6104, v.guest);
            return move(s, v.x - 12, v.y - 12);
        case 0x020B35A0: return updateArrow(s, 0x020E5824, 0x020E4E94, v.pen == downHeld && v.pressed, 32, v, word, event);
        case 0x020B3710: return updateArrow(s, 0x020E5548, 0x020E4E7C, v.pen == upHeld && v.pressed, -32, v, word, event);
        case 0x020B3880:
            if (v.pen == barHeld) v.barAt = std::clamp(v.y - 72, 0, 101), v.scroll = v.barAt * 119 / 101;
            else v.barAt = v.scroll * 101 / 119;
            show(s, v.pen == barHeld ? 0x020E4E70 : 0x020E53D4, word);
            s.y = (v.barAt + 64) << 16;
            return;

        // The table before the first round
        case 0x020B1E0C:  // Start, once every place is taken
            if (s.active != 0x020E4EC4) show(s, v.seated == v.places() ? 0x020E556C : 0x020E5578, word);
            if (v.command == 44 && v.agreed(42)) show(s, 0x020E4EC4, word);
            return;
        case 0x020B1F40:  // Clear
            if (v.command == 45 && v.agreed(42)) s.active = 0x020E51DC, list_screen::restart(s, word);
            if (s.active == 0x020E51DC && ended()) show(s, 0x020E57DC, word);
            return;
        case 0x020B200C: if (!dragging) hide(s); return;
        case 0x020B25E0:  // the next free place
            lookOf(0x020D95D4, v.seated % 2);
            move(s, v.seated % 2 ? 145 : 0, v.seated % 8 / 2 * 32 + 60 + data);
            if (v.seated / 8 != v.page || v.seated == v.places()) hide(s);
            return;

        // The table: who plays, the results and the clock
        case 0x020B2724: return lookOf(0x020DBD10, v.round);
        case 0x020B27DC: return result(latePath, has(v.late, seat(data)));
        case 0x020B2970: return result(lostPath, has(v.reported, seat(data)) && v.entrants[unsigned(seat(data))].result == 0xFFFF);
        case 0x020B2BA8: return result(wonPath, has(v.reported, seat(data)) && v.entrants[unsigned(seat(data))].result == 1);
        case 0x020B2DD8: {  // between two players: still at it if `data` is 4 or more
            const int a = seat(data % 4 * 2), b = seat(data % 4 * 2 + 1);
            if (a <= 0 || b <= 0) return hide(s);
            return show(s, data / 4 && !has(v.reported, a) && !has(v.reported, b) ? 0x020E51A0 : 0x020E5D04, word);
        }
        case 0x020B3020: return player(s, v, seat(data), 0x020DCEE0, 0x020DCE9C, word);
        case 0x020B3440: {  // The scores of winners look different if `data` is 8 or more.
            const int slot = seat(data % 8);
            const bool winner = data / 8 && has(v.reported, slot) && v.entrants[unsigned(slot)].result == 1;
            return score(s, v, slot, winner ? 0x020DBCA4 : 0x020DBC80, word);
        }
        case 0x020B314C: {
            const int value = data < 2 ? v.frames * 100 / 60 : data < 4 ? v.seconds : v.minutes;
            return lookOf(0x020DC054, (data % 2 ? value / 10 : value) % 10);
        }
        case 0x020B39F8:  // End the round without the others: after two minutes, while some are out
            if ((v.minutes < 2) || v.playing == v.reported) return leave(s, v);
            if (v.command == 64 && v.agreed(63)) show(s, 0x020E520C, word);
            return;
        case 0x020B3B00:  // On to the next round
            if (v.playing != v.reported) return leave(s, v);
            if (v.command == 64 && v.agreed(63)) show(s, 0x020E4EC4, word);
            return;
        }
    }

    struct Record {
        bool upper;
        int16_t x, y;
        uint32_t look, update, data = 0, setup = 0;
    };
    // The routines that set up a step of a scene
    enum class Screen : uint8_t {
        ceremony, thanks, podium, betweenGuest, betweenOrganiser, waiting, waitingList, link, paired, linkedOrganiser, table, tableOrganiser
    };
    static constexpr std::array<uint32_t, 12> routines{0x020A7F00, 0x020A8C08, 0x020A9184, 0x020AA8E4, 0x020AB3C8, 0x020AC2EC, 0x020AD7A4, 0x020AE978,
        0x020AF468, 0x020AFC3C, 0x020B0604, 0x020B128C};
    // `english`: save+0x1C60 is 1. `rank` is the player's place on the podium, or -1. `pair` is the player's pair in
    // the table.
    static std::vector<Record> sprites(Screen screen, bool english, int rank = -1, int pair = 0) {
        std::vector<Record> all;
        const auto add = [&](std::initializer_list<Record> more) { all.insert(all.end(), more); };
        constexpr uint32_t still = 0x020CB018;
        constexpr uint32_t cups[]{0x020E5404, 0x020E4F0C, 0x020E53EC};
        const Record signal{true, 240, 176, 0x020E4FB4, 0x020CAE98};
        const auto scrollBar = [&] {
            add({{false, 246, 64, 0x020E53D4, 0x020B3880}, {false, 246, 56, 0x020E5548, 0x020B3710}, {false, 246, 182, 0x020E5824, 0x020B35A0}});
        };
        const auto podiumPlaces = [&] {
            for (int i = 0; i < 3; ++i) add({{true, int16_t(32 + 16 * i), int16_t(16 + 32 * i), cups[i], still}});
            for (uint32_t i = 0; i < 3; ++i) add({{true, int16_t(72 + 16 * i), int16_t(16 + 32 * i), 0x020E5368, 0x020B2F00, i}});
            for (uint32_t i = 0; i < 3; ++i) add({{true, int16_t(99 + 16 * i), int16_t(16 + 32 * i), 0x020E5470, 0x020B330C, i}});
        };
        const auto header = [&](bool upper) {
            add({{upper, 208, int16_t(upper ? 33 : 174), 0x020E505C, still},
                {upper, int16_t(english ? 215 : 219), int16_t(upper ? 13 : english ? 153 : 158), 0x020E514C, 0x020B2724}});
        };
        const auto eight = [&](bool upper, int top, uint32_t look, uint32_t update, uint32_t first, uint32_t setup, int left, int right) {
            for (uint32_t i = 0; i < 8; ++i) add({{upper, int16_t(i % 2 ? right : left), int16_t(top + i / 2 * 32), look, update, first + i, setup}});
        };
        const auto results = [&](bool upper, int top) {
            eight(upper, top, 0x020E55CC, 0x020B2BA8, 0, upper ? 0x020B2D58 : 0x020B2CD8, 32, 155);
            eight(upper, 48, 0x020E523C, 0x020B2970, 0, upper ? 0x020B2B28 : 0x020B2AA8, 32, 155);
        };
        const auto players = [&](bool upper, bool playing) {
            const int top = upper ? 48 : 24;
            eight(upper, top, 0x020E5488, 0x020B3440, playing ? 8 : 0, 0, 32, 155);
            eight(upper, top, 0x020E50E0, 0x020B3020, 0, 0, 8, 232);
            for (uint32_t i = 0; i < 4; ++i) add({{upper, 112, int16_t(top + 32 * i), 0x020E5D04, 0x020B2DD8, i + (playing ? 4 : 0)}});
            add({{upper, 1, int16_t(upper ? 175 : 1), 0x020E51AC, still}});
        };
        const Record banner{false, 152, 34, 0x020E56EC, still};
        switch (screen) {
        case Screen::ceremony:
            add({{false, 128, 96, rank < 0 ? 0x020E4F24u : 0x020E4F18u, still}});
            if (rank >= 0) {
                add({{false, 8, 8, cups[rank], still}, {false, 140, 9, 0x020E5368, 0x020B2F00, uint32_t(rank)},
                    {false, 163, 8, 0x020E5470, 0x020B330C, uint32_t(rank)}});
            }
            podiumPlaces();
            break;
        case Screen::thanks: scrollBar(), add({banner, signal}); break;
        case Screen::podium:
            podiumPlaces();
            add({{true, 240, 176, 0x020E595C, 0x020CAD68}, {false, 0, 0, 0x020E50C8, 0x020A9DD0}});
            for (uint32_t i = 0; i < 3; ++i) add({{false, int16_t(72 + 36 * i), 0, 0x020E56D4, 0x020A9B80, i}});
            add({{false, 80, 0, 0x020E58FC, still}, {false, 116, 0, 0x020E5938, still}, {false, 152, 0, 0x020E598C, still},
                {false, 8, 2, 0x020E57DC, 0x020A9AC8}, {false, 184, 2, 0x020E5578, 0x020A9984}, banner, {false, 0, 0, 0x020E50C8, 0x020A9CD0},
                {false, 0, 0, 0x020E5014, 0x020A9C10}});
            scrollBar();
            break;
        case Screen::betweenGuest: add({signal, banner}), scrollBar(); break;
        case Screen::betweenOrganiser:
            add({{true, 0, 0, 0x020E5008, 0x020AB9C0}, signal, {false, 208, 0, 0x020E559C, 0x020CAF30}, {false, 144, 2, 0x020E5A58, 0x020AB94C}, banner});
            scrollBar();
            break;
        case Screen::waiting: add({signal}), header(false), results(false, 24), players(false, true); break;
        case Screen::waitingList:
            header(true), results(true, 48);
            eight(true, 48, 0x020E51C4, 0x020B27DC, 0, 0x020B28F0, 32, 155);
            players(true, true);
            add({signal});
            for (uint32_t i = 0; i < 6; ++i) add({{false, std::array<int16_t, 6>{104, 96, 80, 72, 56, 48}[i], 18, 0x020E5434, 0x020B314C, i}});
            add({{false, 24, 16, 0x020E58E4, still}, {false, 144, 2, 0x020E556C, 0x020B3B00}, {false, 116, 2, 0x020E57AC, 0x020B39F8}, banner});
            scrollBar();
            break;
        case Screen::link: {
            const uint32_t first = uint32_t(pair % 4);
            add({signal, {false, 196, 75, 0x020E53BC, still}, {false, int16_t(english ? 180 : 215), int16_t(english ? 62 : 66), 0x020E514C, 0x020B2724},
                {false, int16_t(english ? 114 : 147), int16_t(english ? 56 : 61), 0x020E5038, still}, {false, 32, 28, 0x020E5488, 0x020B3440, 2 * first + 8},
                {false, 155, 28, 0x020E5488, 0x020B3440, 2 * first + 9}, {false, 8, 28, 0x020E50E0, 0x020B3020, 2 * first},
                {false, 232, 28, 0x020E50E0, 0x020B3020, 2 * first + 1}, {false, 112, 28, 0x020E5D04, 0x020B2DD8, first + 4}});
            break;
        }
        case Screen::paired: add({signal}), header(false), players(false, false); break;
        case Screen::linkedOrganiser:
            header(true), players(true, true);
            add({signal, {false, 128, 96, 0x020E5878, still}, {false, 0, 144, 0x020E5860, still}, banner});
            break;
        case Screen::table: add({signal}), header(false), add({{false, 0, 36, 0x020E4F90, 0x020B25E0, uint32_t(-24)}}), players(false, false); break;
        case Screen::tableOrganiser:
            header(true), add({{true, 0, 60, 0x020E4F90, 0x020B25E0}}), players(true, false);
            add({signal, {false, 0, 0, 0x020E50C8, 0x020B3BF0}, {false, 208, 0, 0x020E559C, 0x020CAF30}, {false, 108, 8, 0x020E56D4, 0x020B200C},
                {false, 116, 0, 0x020E56A4, still}, {false, 48, 2, 0x020E57DC, 0x020B1F40}, {false, 144, 2, 0x020E5578, 0x020B1E0C}, banner});
            scrollBar();
            add({{false, 0, 0, 0x020E50C8, 0x020B24E8}, {false, 0, 0, 0x020E5014, 0x020B242C}});
            break;
        }
        return all;
    }
    // 020B128C. Only the first round can still be left, so later ones have no button for it.
    static bool leaves(const Record& r) { return r.update == 0x020CAF30; }

    // The files of a step. `data` is the second address of a layer: palettes for the layers 0 to 3, a map for others.
    enum class To : uint8_t { data, tiles, slot };
    struct File {
        int number;
        To to;
        int layer;
    };
    static std::vector<File> files(Screen screen, bool placed = false) {
        constexpr auto data = To::data, tiles = To::tiles, slot = To::slot;
        std::vector<File> all;
        const auto add = [&](std::initializer_list<File> more) { all.insert(all.end(), more); };
        const auto touchTable = [&] {
            add({{0x706, data, 0}, {0x6FC, tiles, 5}, {0x73F, slot, 14}, {0x731, data, 15}, {0x735, data, 16}, {0x724, data, 17}, {0x707, data, 1}, {0x6F7, tiles, 12}});
        };
        switch (screen) {
        case Screen::ceremony:
            if (placed) add({{0x706, data, 0}, {0x6FB, tiles, 5}, {0x737, data, 15}, {0x738, data, 16}, {0x724, data, 17}});
            add({{0x70B, data, 1}, {0x6FD, tiles, 12}, {0x706, data, 2}, {0x6FB, tiles, 9}, {0x732, slot, 18}, {0x734, data, 19}, {0x736, data, 20},
                {0x724, data, 21}, {0x70B, data, 3}, {0x6FD, tiles, 13}});
            break;
        case Screen::podium:
            add({{0x706, data, 2}, {0x6FB, tiles, 8}, {0x732, data, 18}, {0x734, data, 19}, {0x736, data, 20}, {0x70B, data, 3}, {0x6FD, tiles, 13}, {0x73C, data, 15}});
            break;
        case Screen::betweenGuest: add({{0x70C, data, 0}, {0x6FE, tiles, 5}, {0x73E, slot, 14}, {0x73D, data, 15}, {0x70A, data, 1}, {0x6FF, tiles, 12}}); break;
        case Screen::betweenOrganiser:
            add({{0x706, data, 2}, {0x6F6, tiles, 8}, {0x71F, data, 18}, {0x720, data, 19}, {0x723, data, 20}, {0x724, data, 21}, {0x73D, data, 15}});
            break;
        case Screen::waiting:
            add({{0x706, data, 2}, {0x6F6, tiles, 8}, {0x71F, data, 18}, {0x720, data, 19}, {0x723, data, 20}, {0x724, data, 21}, {0x707, data, 3}, {0x6F7, tiles, 13}});
            touchTable();
            break;
        case Screen::link: add({{0x708, data, 0}, {0x6F8, tiles, 5}, {0x739, slot, 14}, {0x73A, data, 15}, {0x73B, data, 16}}); break;
        case Screen::table: touchTable(); break;
        case Screen::tableOrganiser:
            add({{0x706, data, 2}, {0x6FC, tiles, 8}, {0x733, data, 18}, {0x731, data, 19}, {0x735, data, 20}, {0x724, data, 21}, {0x707, data, 3}, {0x6F7, tiles, 13},
                {0x70C, data, 0}, {0x6FE, tiles, 5}, {0x73E, slot, 14}, {0x740, data, 15}, {0x70A, data, 1}, {0x6FF, tiles, 12}});
            break;
        default: break;  // They go on with the pictures of the step before.
        }
        return all;
    }

    // Texts are drawn in one piece (020CB614 for a message, 020CB44C for a name, 020CB4E0 for a message with two
    // numbers of up to three digits).
    struct Text {
        int message;  // 0 clears the panel.
        list_screen::Panel panel;
        bool count = false;  // with the number of stations that started, and 16
    };
    static std::vector<Text> texts(Screen screen, bool lastRound = false) {
        constexpr list_screen::Panel title{8, 788, 2, 17, 0, 0, 0, 0}, second{8, 822, 2, 17, 0, 0, 0, 0}, help{8, 864, 5, 28, 0, 0, 0, 0};
        constexpr list_screen::Panel touched{5, 864, 5, 32, 0, 0, 8, 0};
        const Text count{0x45F, second, true};
        switch (screen) {
        case Screen::ceremony: return {{0x499, {9, 864, 5, 28, 0, 0, 0, 0}}};
        case Screen::thanks: return {{0x498, help}};
        case Screen::podium: return {{0x494, help}};
        case Screen::betweenGuest: return {{0x491, title}, {0x492, help}, {0, touched}};
        case Screen::betweenOrganiser: return {{0, title}, {lastRound ? 0x48D : 0x48C, help}, count};
        case Screen::waiting: return {{0x48A, title}, {0x48B, help}, count};
        case Screen::waitingList: case Screen::tableOrganiser: return {{0, touched}};
        case Screen::link: return {{0x484, title}, {0x485, help}};
        case Screen::paired: return {{0x484, title}, {0x45E, help}};
        case Screen::linkedOrganiser: return {{0x45E, {5, 864, 5, 32, 0, 0, 18, 0}}};
        case Screen::table: return {{0x481, title}, {0x482, help}, count};
        }
        return {};
    }
    // The names of the eight players in view, or of the three on the podium (020AA490), a line of tiles each
    static constexpr list_screen::Panel name(int layer, int place) { return {uint8_t(layer), uint16_t(288 + 32 * place), 1, 10, 0, 2, 0, 0}; }

private:
    template <class Word> static void fly(Sprite& s, uint32_t path, uint32_t step, Word&& word) {
        const uint32_t x = word(path + 8 * step);
        s.x = int32_t(s.data & 1 ? s.field1C - x : s.field1C + x);
        s.y = int32_t(s.field20 + word(path + 8 * step + 4));
    }
    // The number of a slot, another one for the player's own
    template <class Word> static void player(Sprite& s, const View& v, int slot, uint32_t own, uint32_t others, Word&& word) {
        if (slot <= 0) return wireless::hide(s);
        list_screen::show(s, word((slot == v.own ? own : others) + 4 * uint32_t(slot)), word);
    }
    template <class Word> static void score(Sprite& s, const View& v, int slot, uint32_t looks, Word&& word) {
        if (slot <= 0 || !v.entrants[unsigned(slot)].score) return wireless::hide(s);
        list_screen::show(s, word(looks + 4 * uint32_t(v.entrants[unsigned(slot)].score)), word);
    }
    // A button that was used goes for good.
    static void leave(Sprite& s, const View& v) {
        if (v.command == 64 && v.agreed(63)) s.flags |= 2;
        wireless::hide(s);
    }
    // 020B3614 and 020B3784
    template <class Word, class Event>
    static void updateArrow(Sprite& s, uint32_t normal, uint32_t lit, bool touched, int step, View& v, Word&& word, Event&& event) {
        if (touched) {
            v.scroll = step > 0 ? std::min(v.scroll + step, 119) : std::max(v.scroll + step, 0);
            if (s.active != lit) list_screen::show(s, lit, word), s.bytes27[0] = 20;
            v.barAt = v.scroll * 101 / 119;
            event.sound(1);
        }
        if (s.active == lit && !--s.bytes27[0]) list_screen::show(s, normal, word);
    }
};

} // namespace spectrobes
