#pragma once

#include <cassert>
#include <vector>

#include "../game/trade_menu.hpp"
#include "link_record_bytes.hpp"

namespace trade_menu_test {
using Menu = spectrobes::TradeMenu;

struct Host {
    int state = 0, mask = 0;
    bool data = false;
    std::vector<int> events;
    int linkState() { return state; }
    int linked() { return mask; }
    void message(int id) { events.push_back(id); }
    void request(Menu::Request request) { events.push_back(100 + int(request)); }
    void describe(bool hosting, int kind) { events.push_back(hosting ? 200 : 300 + kind); }
    void configure(int limit, std::array<int, 5> sizes) {
        events.push_back(400 + limit);
        events.insert(events.end(), sizes.begin(), sizes.end());
    }
    void start() { events.push_back(500); }
    void join(const std::array<uint8_t, 6>& address) {
        events.push_back(501);
        events.insert(events.end(), address.begin(), address.end());
    }
    void freeTradeData() {
        if (data) events.push_back(502);
        data = false;
    }
    void sound(int number) { events.push_back(number); }
    void loadPair(int index, Menu::ModelPair pair) {
        events.insert(events.end(), {600 + index, pair.x, pair.y, pair.z, pair.speed});
    }
    void releasePair(int index) { events.push_back(700 + index); }
};

inline void testTradeMenu() {
    Host host;
    Menu menu(true);
    spectrobes::LinkRecord record;
    std::array<spectrobes::LinkShared, 16> shared{};
    shared[0] = {Menu::ready, 3};
    shared[1].state = Menu::ready;
    host.mask = 3;
    host.state = 5;
    for (int i = 0; i < 4; ++i) menu.frame(record, {}, shared, host);
    assert(menu.step == Menu::Step::choosing);
    menu.frame(record, {false, true, 112, 96}, shared, host);
    assert(menu.own.state == Menu::second);
    shared[0] = menu.own;
    menu.frame(record, {}, shared, host);
    assert(menu.step == Menu::Step::choosing);
    shared[1].state = Menu::idle;
    menu.frame(record, {}, shared, host);
    assert(menu.step == Menu::Step::leaving && record.tradeCategory == 1);
    for (int i = 0; i < 42; ++i) menu.frame(record, {}, shared, host);
    assert(menu.step == Menu::Step::finished && menu.exit == Menu::Exit::selectOffer);
}

#ifdef REFERENCE_TEST
struct Replay : guest_room_test::LinkSaveBytes, Host {
    spectrobes::LinkRecord record;
    Menu menu;
    Replay(const uint8_t* save, const int* initial)
        : LinkSaveBytes(save, 0), record(read(save)), menu(bool(initial[0])) {
        menu.brightness = {initial[1], initial[2]};
        menu.own = {uint16_t(initial[3]), uint16_t(initial[4])};
        data = initial[5];
    }
};

extern "C" __declspec(dllexport) Replay* tradeMenuCreate(const uint8_t* save, const int* initial) {
    return new Replay(save, initial);
}
extern "C" __declspec(dllexport) void tradeMenuDestroy(Replay* replay) { delete replay; }
extern "C" __declspec(dllexport) int tradeMenuFrame(Replay* replay, const int* input, const uint16_t* words,
                                                  int* out, int* events, uint8_t* save) {
    std::array<spectrobes::LinkShared, 16> shared{};
    for (int i = 0; i < 16; ++i) shared[i] = {words[2*i], words[2*i+1]};
    replay->events.clear();
    replay->mask = input[4];
    replay->state = input[5];
    auto& m = replay->menu;
    m.frame(replay->record, {bool(input[0]), bool(input[1]), input[2], input[3]}, shared, *replay);
    const int values[] = {int(m.step), m.result, m.timeout, m.delay, m.own.state, m.own.linked,
                          m.brightness[0], m.brightness[1], replay->data, int(m.exit)};
    std::copy(std::begin(values), std::end(values), out);
    std::copy(replay->events.begin(), replay->events.end(), events);
    replay->write(replay->record);
    std::copy(replay->bytes.begin(), replay->bytes.end(), save);
    return int(replay->events.size());
}
#endif
} // namespace trade_menu_test
