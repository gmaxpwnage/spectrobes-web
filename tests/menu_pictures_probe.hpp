// The sprites over the title's menu (overlay 6).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/title/menu_pictures.hpp"
#include "screen_probe.hpp"

namespace menu_pictures_test {
using spectrobes::title::MenuPictures;

inline void testMenuPictures() {
    std::array<spectrobes::sprites::Sprite, 6> s;
    MenuPictures p;
    for (int i = 0; i < 3; ++i) p.labels[i] = &s[i], p.icons[i] = &s[3 + i];
    p.stage = MenuPictures::Stage::reset;
    MenuPictures::Menu menu;
    menu.count = 1, menu.page = 2;
    p.steps.fill(MenuPictures::off);
    p.frame(menu, {});
    assert(p.stage == MenuPictures::Stage::arrive && s[0].y == MenuPictures::away && p.moveOn);
    assert(p.frame(menu, {}) && s[0].y == MenuPictures::row && p.steps[0] == MenuPictures::appear);
    // Each icon starts when the clock of the one before has run.
    p.visible = 1;
    for (int i = 0; i < 20; ++i) p.frame(menu, {});
    assert(p.steps[1] == MenuPictures::appear && p.steps[2] == MenuPictures::appear && p.shown == p.page);
}
} // namespace menu_pictures_test

#ifdef REFERENCE_TEST
// `scene`: the menu's 0x2000 bytes. `items`: 18 sprites in the order arrows, labels, icons, cursor, map, letters.
extern "C" int menuPicturesRun(int what, uint8_t* scene, uint8_t* items, uint32_t itemBase, int cursor) {
    using namespace spectrobes;
    using title::MenuPictures;
    std::array<sprites::Sprite, 18> list;
    for (unsigned i = 0; i < list.size(); ++i) std::memcpy(&list[i], items + 76 * i, 76);
    MenuPictures p;
    MenuPictures::Menu m;
    const auto fields = [&](bool save) {
        const screen_test::Codec c{scene + 0xA50, save};  // from the letters on
        const auto pointer = [&](int at, sprites::Sprite*& s) {
            uint32_t v = s ? itemBase + 76 * uint32_t(s - list.data()) : 0;
            c(at, v);
            s = v ? &list[(v - itemBase) / 76] : nullptr;
        };
        for (int i = 0; i < 2; ++i) pointer(0x28 + 4 * i, p.arrows[i]), pointer(0xA8 + 4 * i, p.map[i]);
        c(0x30, p.direction), c(0x31, p.sway), c(0x32, p.frames), c(0x34, p.offset), c(0x38, p.homes[0]), c(0x40, p.homes[1]);
        for (int i = 0; i < 3; ++i) {
            pointer(0x48 + 4 * i, p.labels[i]), pointer(0x8C + 4 * i, p.icons[i]);
            c(0x98 + i, p.phases[i]), c(0x9C + i, p.steps[i]);
        }
        c(0x9B, p.moving), c(0x9F, p.current), c(0xA0, p.visible), c(0xA4, p.page), c(0xA5, p.shown), c(0xA6, p.clock);
        auto stage = uint8_t(p.stage);
        c(0xC8, stage), p.stage = MenuPictures::Stage(stage);
        pointer(0xCC, p.cursor);
        for (int i = 0; i < 5; ++i) pointer(4 * i, p.letters[i]);
    };
    fields(false);
    std::memcpy(&m.page, scene + 0x1E14, 1), std::memcpy(&m.count, scene + 0x1E1C, 4), std::memcpy(&m.turning, scene + 0x1C86, 1);
    std::memcpy(&m.speed, scene + 0x1C60, 2), std::memcpy(&m.direction, scene + 0x1C68, 2);
    for (int i = 0; i < 3; ++i) std::memcpy(&m.indices[i], scene + 0xB54 + 752 * i + 626, 2);
    m.cursor = cursor == 2;
    int asked = 0;
    switch (what) {
    case 0:
        if (p.frame(m, [&](MenuPictures::Stage stage) { asked = 1 + int(stage); })) scene[0x1C84] = 2;
        break;
    case 1: p.placeLabels(m); break;
    case 2: p.hideLetters(); break;
    case 3: p.removeLetters(); break;
    case 4: p.landLetters(); break;
    }
    if (p.moveOn) scene[0x1E10] = 1;
    fields(true);
    for (unsigned i = 0; i < list.size(); ++i) std::memcpy(items + 76 * i, &list[i], 76);
    return asked;
}
#endif
