#pragma once

#include <cassert>
#include <vector>

#include "../game/host_list.hpp"

namespace host_list_test {

using spectrobes::Beacon;
using spectrobes::HostList;

struct Host {
    std::vector<int> sounds, requests;
    void sound(int number) { sounds.push_back(number); }
    void request(HostList::Request request) { requests.push_back(int(request)); }
};

inline Beacon station(uint8_t address, bool open, uint16_t choice = 1) {
    Beacon beacon;
    beacon.bytes[Beacon::addressAt] = address;
    beacon.bytes[Beacon::gameAt] = Beacon::spectrobes;
    beacon.bytes[Beacon::flagsAt] = open;
    beacon.bytes[Beacon::choiceAt] = uint8_t(choice);
    return beacon;
}

inline void testHostList() {
    using Step = HostList::Step;
    HostList list(1, 0, false);
    Host host;
    HostList::Input idle{};
    list.update(idle, 0, host);
    assert(list.playerLimit() == 2 && list.step() == Step::connecting);
    list.update(idle, 0, host), list.update(idle, 1, host), list.update(idle, 2, host);
    assert(list.wirelessOn() && host.requests == (std::vector<int>{0, 1}) && list.step() == Step::choosing);
    // Two stations, one of them for another kind of play; the first one closes again.
    list.hear(station(7, true)), list.hear(station(8, true, 2)), list.hear(station(9, true));
    assert(list.found() == 3);
    list.hear(station(7, false));
    assert(list.found() == 2);
    // The down arrow scrolls by a row.
    HostList::Input tap{};
    tap.pressed = tap.held = true, tap.x = 248, tap.y = 185;
    list.update(tap, 2, host);
    assert(list.drag() == HostList::Drag::down && list.scroll() == 32 && list.bar() == 9);
    list.update(idle, 2, host);
    assert(list.drag() == HostList::Drag::none && list.lifeLeft(1) == HostList::lifetime - 2);
    // The second row holds station 9 and scrolls back into view.
    tap.x = 100, tap.y = 48 + 32 - 32 + 5;
    list.update(tap, 2, host);
    assert(list.result() == HostList::join && list.chosen() == 1 && list.scroll() == 32);
    for (int i = 0; i < 45 && list.step() != Step::finished; ++i) list.update(idle, i < 2 ? 2 : 1, host);
    assert(list.step() == Step::finished && host.requests.back() == 2);
}

} // namespace host_list_test

#ifdef REFERENCE_TEST

extern "C" {

using spectrobes::Beacon;
using spectrobes::HostList;

__declspec(dllexport) HostList* hostsCreate(int choice, int limit, int on) { return new HostList(unsigned(choice), limit, on != 0); }
__declspec(dllexport) void hostsDestroy(HostList* list) { delete list; }
__declspec(dllexport) void hostsHear(HostList* list, const uint8_t* bytes) {
    Beacon beacon;
    std::copy_n(bytes, beacon.bytes.size(), beacon.bytes.begin());
    list->hear(beacon);
}
__declspec(dllexport) void hostsBeacon(HostList* list, int slot, uint8_t* bytes) {
    std::copy(list->beacon(unsigned(slot)).bytes.begin(), list->beacon(unsigned(slot)).bytes.end(), bytes);
}
// `in`: pressed, held, x, y, B and the wireless state. Sounds, then requests from 100 on.
__declspec(dllexport) int hostsUpdate(HostList* list, const int* in, int* events, int* out) {
    host_list_test::Host host;
    list->update({in[0] != 0, in[1] != 0, in[2], in[3], in[4] != 0}, in[5], host);
    int count = 0;
    for (int sound : host.sounds) events[count++] = sound;
    for (int request : host.requests) events[count++] = 100 + request;
    const int values[]{int(list->step()), list->result(), list->leaveTimer(), list->found(), list->chosen(), list->scroll(),
                       list->bar(), int(list->drag()), list->playerLimit(), list->wirelessOn()};
    std::copy(std::begin(values), std::end(values), out);
    for (unsigned i = 0; i < HostList::slots; ++i) out[10 + i] = list->lifeLeft(i);
    return count;
}

}

#endif
