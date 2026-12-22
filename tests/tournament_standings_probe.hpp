#pragma once

#include <cassert>
#include <vector>
#include "../game/tournament_standings.hpp"
#include "link_record_bytes.hpp"

namespace standings_test {
using Screen = spectrobes::TournamentStandings;
struct Host {
    int mask = 1, state = 0, offset = 0;
    std::vector<int> events;
    void drawList(int scroll, uint16_t members, uint16_t chosen) {
        events.insert(events.end(), {600 + scroll, members, chosen});
    }
    void drawPlaces(int layer, const std::array<int, 3>& places) {
        events.insert(events.end(), {200 + layer, places[0], places[1], places[2]});
    }
    void clearButton() { events.push_back(210); }
    void scrollLayers(int y) { offset = y; }
    int linked() { return mask; }
    void sound(int number) { events.push_back(number); }
    int linkState() { return state; }
    void request(Screen::Request action) { events.push_back(100 + int(action)); }
    void message(int id) { events.push_back(id); }
    void music(int id) { events.push_back(id); }
    spectrobes::Bytes equipment{};
    spectrobes::Bytes wornItem(int index) const { return equipment.slice(index * 80, 80); }
    void model(int index, const spectrobes::EquipmentModel& model, int scale, int y) {
        events.insert(events.end(), {300 + index, model.model, model.texture, scale, y});
        events.insert(events.end(), model.tracks.begin(), model.tracks.end());
        events.insert(events.end(), model.start.begin(), model.start.end());
    }
    void releaseModel(int index) { events.push_back(400 + index); }
};

inline void testStandings() {
    spectrobes::LinkRecord record;
    record.members = record.startMembers = 0x21;
    record.guestOrder.fill(-1);
    record.guestOrder[0] = 5;
    record.entrants[5].slot = 5;
    Screen screen(Screen::Role::organiser);
    Host host;
    std::array<spectrobes::LinkShared, 16> shared{};
    screen.frame(record, shared, {}, host);
    screen.frame(record, shared, {true, true, 12, 61}, host);
    screen.frame(record, shared, {false, false, 0, 0, 116, 8}, host);
    assert(screen.places[1] == 5 && screen.chosen == 32);
    screen.frame(record, shared, {true, true, 184, 2}, host);
    assert(screen.own.state == 0x1050);
    shared[0] = {screen.own.state, 0x21};
    screen.frame(record, shared, {}, host);
    assert(screen.step == Screen::Step::selecting);
    shared[5].state = Screen::idle;
    screen.frame(record, shared, {}, host);
    assert(screen.step == Screen::Step::closing && screen.timeout == 1800);
}

#ifdef REFERENCE_TEST
extern "C" __declspec(dllexport) void equipmentModel(const uint8_t* row, int* out) {
    auto model = spectrobes::EquipmentModel::fromItem({row, 80});
    out[0] = model.model;
    out[1] = model.texture;
    std::copy(model.tracks.begin(), model.tracks.end(), out + 2);
    std::copy(model.start.begin(), model.start.end(), out + 6);
}

struct Replay : guest_room_test::LinkSaveBytes, Host {
    spectrobes::LinkRecord record;
    Screen scene;
    Replay(const uint8_t* save, uint32_t base, const int* initial)
        : LinkSaveBytes(save, base), record(read(save)), scene(Screen::Role(initial[0])) {
        readOrder(record);
        scene.scrolling.position = initial[1];
        scene.drawn = initial[2];
        scene.scrolling.bar = initial[3];
        scene.brightness = {initial[4], initial[5]};
        scene.own = {uint16_t(initial[6]), uint16_t(initial[7])};
    }
};

extern "C" __declspec(dllexport) Replay* standingsCreate(const uint8_t* save, uint32_t base, const int* initial, const uint8_t* items) {
    auto* replay = new Replay(save, base, initial);
    replay->equipment = {items, 160};
    return replay;
}
extern "C" __declspec(dllexport) void standingsDestroy(Replay* replay) { delete replay; }
extern "C" __declspec(dllexport) int standingsFrame(Replay* replay, const int* input, const uint16_t* words,
                                                   int* out, int* events, uint8_t* save) {
    std::array<spectrobes::LinkShared, 16> shared{};
    for (int i = 0; i < 16; ++i) shared[i] = {words[2*i], words[2*i+1]};
    replay->events.clear();
    replay->mask = input[7];
    replay->state = input[8];
    auto& s = replay->scene;
    s.frame(replay->record, shared, {bool(input[0]), bool(input[1]), input[2], input[3], input[4], input[5],
                                    uint16_t(input[6])}, *replay);
    const int values[] = {int(s.step), int(s.exit), s.timeout, s.timer, s.picked, s.index, int(s.drag),
        s.scrolling.position, s.drawn, s.scrolling.bar, s.own.state, s.own.linked, s.brightness[0],
        s.brightness[1], replay->offset, s.places[0], s.places[1], s.places[2], s.chosen};
    std::copy(std::begin(values), std::end(values), out);
    std::copy(replay->events.begin(), replay->events.end(), events);
    replay->write(replay->record);
    std::copy(replay->bytes.begin(), replay->bytes.end(), save);
    return int(replay->events.size());
}
#endif
} // namespace standings_test
