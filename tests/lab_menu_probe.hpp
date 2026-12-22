#pragma once

#include <cassert>
#include <vector>

#include "../game/lab_menu.hpp"

namespace lab_menu_test {

using spectrobes::LabMenu;
using spectrobes::labPages;
using spectrobes::mobilePages;

struct LabHost {
    std::vector<int> sounds;
    void sound(int id) { sounds.push_back(id); }
};

inline void testLabMenu() {
    LabHost host;
    LabMenu menu(labPages, 0, labPages.pages[0].turns);
    auto wait = [&](int frames) { while (frames--) menu.update({}, host); };
    auto until = [&](auto&& done) {
        for (int i = 0; i < 400 && !done(); ++i) menu.update({}, host);
        assert(done());
    };
    auto chosen = [&] { return menu.described().has_value(); };

    // The page opens with its fourth entry in front.
    until(chosen);
    assert(menu.ring() == LabMenu::Ring::ready && menu.front() == 4 && menu.marked() == 4);
    assert(menu.marker().x == 192 && menu.marker().y == 144 && menu.angle(4) == 270 * 182);

    // One step to the right, with the marker by way of the middle.
    LabMenu::Input input;
    input.right = true;
    menu.update(input, host);
    assert(!menu.front() && host.sounds.back() == LabMenu::turnSound);
    wait(9);
    assert(menu.front() == 1);
    until([&] { return menu.marked() == 0; });
    until(chosen);
    assert(menu.marked() == 1);

    // Its entry leaves the lab. The ring slides out first.
    input = {};
    input.confirm = true;
    menu.update(input, host);
    assert(host.sounds.back() == LabMenu::acceptSound);
    until([&] { return menu.ring() == LabMenu::Ring::closed; });
    assert(menu.chosen() == 1);

    // The fourth one opens the second page, and button B leads back.
    LabMenu second(labPages, 0, 1);
    auto run = [&](const LabMenu::Input& step) { second.update(step, host); };
    auto ready = [&] { for (int i = 0; i < 400 && !second.described(); ++i) run({}); assert(second.described()); };
    ready();
    run(input);
    while (second.page() == 0) run({});
    ready();
    assert(second.front() == 2);
    input = {};
    input.cancel = true;
    run(input);
    while (second.page() == 1) run({});
    ready();
    assert(second.front() == 4);

    // Both entries on the second page of the Mobile lead out of it.
    LabMenu mobile(mobilePages, 1, mobilePages.pages[1].turns);
    for (int i = 0; i < 400 && !mobile.described(); ++i) mobile.update({}, host);
    assert(mobile.front() == 1 && mobile.marker().x == 128 && mobile.marker().y == 48);
}

} // namespace lab_menu_test

struct LabMenuScene {
    lab_menu_test::LabHost host;
    spectrobes::LabMenu menu;
};

extern "C" {

__declspec(dllexport) LabMenuScene* labMenuCreate(bool mobile, int page, int turns) {
    return new LabMenuScene{{}, spectrobes::LabMenu(mobile ? spectrobes::mobilePages : spectrobes::labPages, page, turns)};
}
__declspec(dllexport) void labMenuDestroy(LabMenuScene* self) { delete self; }

// `input`: x, y, pressed, released, A, B, left, right, entries under the pen.
// Returns the number of sounds.
__declspec(dllexport) int labMenuUpdate(LabMenuScene* self, const int* in, int* sounds, int* state) {
    self->host.sounds.clear();
    self->menu.update({{in[0], in[1]}, in[2] != 0, in[3] != 0, in[4] != 0, in[5] != 0, in[6] != 0, in[7] != 0, unsigned(in[8])},
                      self->host);
    std::copy(self->host.sounds.begin(), self->host.sounds.end(), sounds);
    const auto& menu = self->menu;
    const int values[]{int(menu.ring()), menu.page(), menu.front(), menu.marked(), menu.described().value_or(-1),
                       menu.marker().x, menu.marker().y, menu.scroll().x, menu.scroll().y, menu.size(), menu.slide(),
                       menu.angle(1), menu.angle(2), menu.angle(3), menu.angle(4),
                       menu.pushed(1), menu.pushed(2), menu.pushed(3), menu.pushed(4)};
    std::copy(std::begin(values), std::end(values), state);
    return int(self->host.sounds.size());
}
__declspec(dllexport) int labMenuChosen(LabMenuScene* self) { return self->menu.chosen(); }

}
