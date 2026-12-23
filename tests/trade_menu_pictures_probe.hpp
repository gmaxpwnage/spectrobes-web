#pragma once

#include <cassert>
#include <cstring>
#include "../game/wireless/trade_menu_pictures.hpp"
#include "../game/wireless/duel_setup_pictures.hpp"
#include "../game/wireless/host_list_pictures.hpp"
#include "../game/wireless/waiting_room_pictures.hpp"
#include "../game/wireless/rules_room_pictures.hpp"

namespace trade_menu_pictures_test {
using Menu = spectrobes::TradeMenuPictures;
using Duel = spectrobes::DuelSetupPictures;
using Hosts = spectrobes::HostListPictures;
using Room = spectrobes::WaitingRoomPictures;
using Rules = spectrobes::RulesRoomPictures;

inline void testPictures() {
    spectrobes::sprites::Sprite s{};
    auto read = [](uint32_t at) { return at + 4; };
    Menu::update(s, Menu::second, true, 1, 1, 0, read);
    assert(s.active == 0x020E57B8 && s.script == s.active + 12 && s.wait == 1);
    s.wait = 8;
    Menu::update(s, Menu::second, true, 1, 1, 0, read);
    assert(s.wait == 8);
    Menu::update(s, Menu::second, false, 1, 1, 0, read);
    assert(s.flags == 2);
    Duel::update(s, Duel::team, true, 2, 0, read);
    assert(s.active == 0x020E5830);
    Duel::update(s, Duel::team, true, -1, 0, read);
    assert(s.active == Duel::pictures[Duel::team].look);
    Hosts::update(s, Hosts::cursor, true, -1, 4, 107, 0, read);
    assert(s.x == 21 * 65536 && s.y == 72 * 65536);
    Room::start(s, true, -1, 2, 3, read);
    assert(s.active == 0x020E5674);
    Rules::cursor(s, false, true, 0, 2, read);
    assert(s.active == 0x020E5650 && s.y == 115 * 65536);
}

#ifdef REFERENCE_TEST
extern "C" {
int wirelessMenuSetup(int screen, int hosting, int choice, int* out, int limit) {
    int n = 1;
    auto file = [&](Menu::File f) {
        out[n++] = f.number;
        out[n++] = f.tiles;
        out[n++] = f.layer;
    };
    if (screen == 4) Rules::files(choice, file);
    else if (screen == 3) file(Room::file);
    else if (screen == 2) for (auto f : Hosts::files) file(f);
    else if (screen == 1) Duel::files(choice, file);
    else for (auto f : Menu::files) file(f);
    out[0] = n;
    out[n++] = screen >= 2 ? -1 : Menu::clearedMap;
    const auto panels = screen == 4 ? Rules::texts : screen == 3 ? Room::texts(hosting, choice) :
                        screen == 2 ? Hosts::texts(choice) : screen == 1 ? Duel::texts : Menu::texts;
    for (auto t : panels) {
        auto p = t.panel;
        for (int v : std::array<int, 10>{t.source, p.mode, p.columns, p.lines, p.x, p.y, t.offset, p.layer, p.tile, p.size()})
            out[n++] = v;
    }
    auto place = [&](Menu::Picture p) {
        for (int v : std::array<int, 5>{p.lower, p.x, p.y, int(p.look), int(p.callback)}) out[n++] = v;
    };
    if (screen == 4) Rules::place(hosting, choice, place);
    else if (screen == 3) Room::place(hosting, choice, limit, place);
    else if (screen == 2) Hosts::place(choice, 0, place);
    else if (screen == 1) Duel::place(hosting, choice, place);
    else Menu::place(hosting, place);
    return n;
}
void wirelessMenuUpdate(int screen, void* item, int kind, int open, int result, int selection, int signal, const uint8_t* ram, int scroll) {
    spectrobes::sprites::Sprite s;
    static_assert(sizeof(s) == 76);
    std::memcpy(&s, item, sizeof(s));
    auto word = [&](uint32_t at) {
        uint32_t value;
        std::memcpy(&value, ram + (at - 0x02000000), sizeof(value));
        return value;
    };
    if (screen == 4 && (kind == 1 || kind == 2)) Rules::cursor(s, kind == 2, open, selection, scroll, word);
    else if (screen == 4 && kind == 3) Hosts::update(s, Hosts::back, open, result, selection, scroll, signal, word);
    else if ((screen == 3 && kind == 2) || (screen == 4 && kind == 4)) Room::start(s, open, result, selection, signal, word);
    else if (screen == 3 && kind == 6) Room::marker(s, open, scroll);
    else if (screen >= 2) Hosts::update(s, Hosts::Kind(kind), open, result, selection, scroll, signal, word);
    else if (screen == 1) Duel::update(s, Duel::Kind(kind), open, result, signal, word);
    else Menu::update(s, Menu::Kind(kind), open, result, selection, signal, word);
    std::memcpy(item, &s, sizeof(s));
}
}
#endif
} // namespace trade_menu_pictures_test
namespace trade_menu_pictures_test {
#ifdef REFERENCE_TEST
struct Settings {
    int* out;
    void number(int x, int y, int digits, int value) {
        for (int v : {x, y, digits, value}) *out++ = v;
    }
    void toggle(int x, int y, int tile) {
        for (int v : {x, y, tile}) *out++ = v;
    }
};
extern "C" void roomSettings(int rounds, int time, int flags, int* out) {
    Settings s{out};
    Rules::draw(rounds, time, flags, s);
}
struct Rows {
    int* out;
    const uint8_t* base;
    void clear(int layer, int y, int size) { *out++ = layer; *out++ = y; *out++ = size; }
    void name(int layer, int x, int y, int tile, const uint8_t* text, int offset) {
        for (int v : {layer, x, y, tile, int(text - base), offset, tile}) *out++ = v;
    }
    void digit(int layer, int x, int y, int tile) {
        for (int v : {layer, x, y, tile}) *out++ = v;
    }
    void copy(int layer, int y, int source, int size) {
        for (int v : {layer, y, source, size}) *out++ = v;
    }
};
extern "C" int nearbyRows(int choice, int scroll, int mask, const uint8_t* data, int limit, int* out) {
    std::array<spectrobes::Beacon, 16> stations;
    std::memcpy(stations.data(), data, sizeof(stations));
    Rows r{out, reinterpret_cast<const uint8_t*>(&stations)};
    Hosts::draw(choice, scroll, uint16_t(mask), stations.data(), limit, r);
    return int(r.out - out);
}
extern "C" int roomRows(int choice, int scroll, int mask, int* out) {
    std::array<spectrobes::LinkPlayer, 16> players{};
    Rows r{out, reinterpret_cast<const uint8_t*>(&players)};
    Hosts::room(choice, scroll, uint16_t(mask), players.data(), r);
    return int(r.out - out);
}
#endif
} // namespace trade_menu_pictures_test
