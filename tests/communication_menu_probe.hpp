#pragma once

#include <cassert>
#include <cmath>
#include <vector>

#include "../game/communication_menu.hpp"

namespace communication_menu_test {

using spectrobes::CommunicationMenu;

// The projection of the comparison. It mixes in the depth, so that the boxes of two models can overlap.
inline void project(int x, int y, int z, int& screenX, int& screenY) {
    screenX = 128 + ((x - z) >> 8);
    screenY = 96 - ((2 * z - y) >> 8);
}

struct Host {
    std::vector<int> sounds;
    void sound(int number) { sounds.push_back(number); }
    void project(int x, int y, int z, int& screenX, int& screenY) const { communication_menu_test::project(x, y, z, screenX, screenY); }
};

inline void testCommunicationMenu() {
    std::vector<int16_t> table(8192);
    for (int i = 0; i < 4096; ++i) {
        table[2 * i] = int16_t(std::lround(4096 * std::sin(i * 6.283185307179586 / 4096)));
        table[2 * i + 1] = int16_t(std::lround(4096 * std::cos(i * 6.283185307179586 / 4096)));
    }
    using Step = CommunicationMenu::Step;
    CommunicationMenu menu(table.data(), 1, 2, 0);
    Host host;
    CommunicationMenu::Input idle{};
    menu.update(idle, host);
    assert(menu.front() == 1 && menu.ring() == 43690 && menu.step() == Step::fadingIn);
    for (int i = 0; i < 4; ++i) menu.update(idle, host);
    assert(menu.step() == Step::choosing && menu.screenBrightness(0) == 0);
    // Right turns to the model before; 15 frames later it stands in front.
    CommunicationMenu::Input right{};
    right.right = true;
    menu.update(right, host);
    assert(menu.turning() && menu.target() == 0 && host.sounds == std::vector<int>{139});
    for (int i = 0; i < 15; ++i) menu.update(idle, host);
    assert(!menu.turning() && menu.front() == 0 && menu.ring() == 65535);
    // The model in front stands at the bottom of the ring; tapping it chooses it.
    const auto place = menu.place(0);
    int x, y;
    project(place[0], place[1], CommunicationMenu::normalDepth, x, y);
    CommunicationMenu::Input tap{};
    tap.pressed = true, tap.x = x, tap.y = y;
    menu.update(tap, host);
    assert(menu.touching() && menu.depth(0) == CommunicationMenu::pressedDepth);
    CommunicationMenu::Input up{};
    up.released = true, up.lastX = tap.x, up.lastY = tap.y;
    menu.update(up, host);
    assert(menu.result() == CommunicationMenu::chosen && host.sounds.back() == 2);
    menu.update(idle, host), menu.update(idle, host);
    assert(menu.step() == Step::finished && menu.savedChoice() == 0);
}

} // namespace communication_menu_test

#ifdef REFERENCE_TEST

extern "C" {

__declspec(dllexport) spectrobes::CommunicationMenu* menuCreate(const int16_t* table, int saved, int top, int bottom) {
    return new spectrobes::CommunicationMenu(table, unsigned(saved), top, bottom);
}
__declspec(dllexport) void menuDestroy(spectrobes::CommunicationMenu* menu) { delete menu; }
// `in`: pressed, released, held, x, y, last x, last y, A, B, right, left.
__declspec(dllexport) int menuUpdate(spectrobes::CommunicationMenu* menu, const int* in, int* sounds, int* out) {
    communication_menu_test::Host host;
    menu->update({in[0] != 0, in[1] != 0, in[2] != 0, in[3], in[4], in[5], in[6], in[7] != 0, in[8] != 0, in[9] != 0, in[10] != 0}, host);
    const int values[]{int(menu->step()), menu->result(), int(menu->front()), int(menu->target()), menu->turning(),
                       int(menu->growing()), int(menu->shrinking()), menu->touching() * 2 + menu->turnedOnce(),
                       int(menu->touched()), menu->ring(), menu->turnEnd(), menu->turnPosition(), menu->turnFramesLeft(),
                       menu->leaveTimer(), menu->depth(0), menu->depth(1), menu->depth(2), menu->screenBrightness(0),
                       menu->screenBrightness(1), int(menu->savedChoice()), menu->place(0)[0], menu->place(0)[1],
                       menu->place(1)[0], menu->place(1)[1], menu->place(2)[0], menu->place(2)[1]};
    std::copy(std::begin(values), std::end(values), out);
    std::copy(host.sounds.begin(), host.sounds.end(), sounds);
    return int(host.sounds.size());
}

}

#endif
