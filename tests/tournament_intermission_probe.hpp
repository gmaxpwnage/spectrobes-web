#pragma once

#include <cassert>
#include <vector>
#include "link_record_bytes.hpp"
#include "../game/tournament_intermission.hpp"

namespace intermission_test {
using Screen = spectrobes::TournamentIntermission;
struct Host {
    int state = 0, event = 0;
    int list = -1, members = -1, offset = 0;
    void drawList(int position, uint16_t mask) { list = position; members = mask; }
    void scrollLayers(int y) { offset = y; }
    int linked() { return 1; }
    void showQuestion(bool) {}
    void sound(int) {}
    int linkState() { return state; }
    void request(Screen::Request action) { event = 1 + int(action); }
};

inline void testIntermission() {
    Screen screen;
    Host host;
    std::array<spectrobes::LinkShared, 16> shared{};
    shared[0] = {Screen::proceed, 3};
    assert(!screen.accept(shared, host));
    shared[1].state = Screen::idle;
    assert(screen.accept(shared, host));
    std::array<int, 2> brightness{};
    for (int i = 0; i < 40; ++i) assert(!screen.fade(brightness));
    assert(screen.fade(brightness));
    spectrobes::LinkRecord record;
    record.start[0] = 1;
    assert(screen.leave(Screen::Role::spectator, record, host) == Screen::Exit::standings);
}

#ifdef REFERENCE_TEST
extern "C" __declspec(dllexport) void intermissionStep(int stage, int* data, const uint16_t* words) {
    Screen screen{Screen::Result(data[0]), data[1], data[2]};
    std::array<int, 2> brightness{data[3], data[4]};
    spectrobes::LinkRecord record;
    record.start[0] = uint8_t(data[5]);
    record.start[5] = uint8_t(data[6]);
    record.linkOpen = data[7];
    record.wirelessOn = data[8];
    Host host{data[9]};
    if (stage == 0 || stage == 3) {
        std::array<spectrobes::LinkShared, 16> shared{};
        for (int i = 0; i < 16; ++i) shared[i] = {words[2*i], words[2*i+1]};
        if (stage == 0) {
            data[10] = screen.accept(shared, host);
        } else {
            screen.drag = spectrobes::LinkScroll::Drag(data[12]);
            screen.drawn = data[13];
            record.startMembers = uint16_t(data[14]);
            spectrobes::LinkShared own{};
            data[10] = screen.update(Screen::Role::spectator, record, shared, own, data[15],
                                     {bool(data[16]), bool(data[17]), data[18], data[19], 0}, host);
            data[12] = int(screen.drag);
            data[13] = screen.drawn;
            data[20] = own.state;
            data[21] = host.list;
            data[22] = host.members;
            data[23] = host.offset;
        }
    } else if (stage == 1) {
        data[10] = screen.fade(brightness);
    } else {
        data[10] = int(screen.leave(Screen::Role::spectator, record, host));
    }
    data[0] = screen.result;
    data[1] = screen.delay;
    data[2] = screen.timeout;
    data[3] = brightness[0];
    data[4] = brightness[1];
    data[6] = record.start[5];
    data[7] = record.linkOpen;
    data[8] = record.wirelessOn;
    data[11] = host.event;
}
struct Replay : guest_room_test::LinkSaveBytes {
    spectrobes::LinkRecord record;
    spectrobes::IntermissionScene scene;
    int mask = 0, state = 0, offset = 0;
    std::vector<int> events;
    Replay(const uint8_t* save, uint32_t base, const int* initial)
        : LinkSaveBytes(save, base), record(read(save)), scene(Screen::Role(initial[0])) {
        readOrder(record);
        scene.scrolling.position = initial[1];
        scene.screen.drawn = initial[2];
        scene.scrolling.bar = initial[3];
        scene.brightness = {initial[4], initial[5]};
        scene.own = {uint16_t(initial[6]), uint16_t(initial[7])};
    }
    void drawList(int scroll, uint16_t members) { events.insert(events.end(), {600 + scroll, members}); }
    void scrollLayers(int y) { offset = y; }
    int linked() { return mask; }
    void showQuestion(bool open) { events.push_back(open ? 200 : 201); }
    void sound(int number) { events.push_back(number); }
    int linkState() { return state; }
    void request(Screen::Request action) { events.push_back(100 + int(action)); }
};

extern "C" __declspec(dllexport) Replay* intermissionCreate(const uint8_t* save, uint32_t base, const int* initial) {
    return new Replay(save, base, initial);
}
extern "C" __declspec(dllexport) void intermissionDestroy(Replay* replay) { delete replay; }
extern "C" __declspec(dllexport) int intermissionFrame(Replay* replay, const int* input, const uint16_t* words,
                                                       int* out, int* events, uint8_t* save) {
    std::array<spectrobes::LinkShared, 16> shared{};
    for (int i = 0; i < 16; ++i) shared[i] = {words[2*i], words[2*i+1]};
    replay->events.clear();
    replay->mask = input[5];
    replay->state = input[6];
    auto& scene = replay->scene;
    scene.frame(replay->record, shared, {bool(input[0]), bool(input[1]), input[2], input[3], uint16_t(input[4])}, *replay);
    auto& screen = scene.screen;
    const int values[] = {int(scene.step), int(scene.exit), screen.result, screen.delay, screen.timeout,
        screen.confirming ? 5 : int(screen.drag), screen.yes, scene.scrolling.position, screen.drawn,
        scene.scrolling.bar, scene.own.state, scene.own.linked, scene.brightness[0], scene.brightness[1], replay->offset};
    std::copy(std::begin(values), std::end(values), out);
    std::copy(replay->events.begin(), replay->events.end(), events);
    replay->write(replay->record);
    std::copy(replay->bytes.begin(), replay->bytes.end(), save);
    return int(replay->events.size());
}
#endif
} // namespace intermission_test
