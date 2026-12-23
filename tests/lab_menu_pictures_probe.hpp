// The pictures of the lab's and the Mobile's menus (overlay 6).
#pragma once

#include <cassert>
#include <vector>

#include "../game/lab/lab_menu_pictures.hpp"

namespace lab_menu_pictures_test {
using spectrobes::LabMenuPictures;
using spectrobes::MenuBackdrop;

inline void testLabMenuPictures() {
    using P = LabMenuPictures;
    MenuBackdrop b;
    b.update(4, -1);
    assert(b.frame == 31 && b.picture() == 7 && b.flip == 0xC00);
    std::vector<uint16_t> map(768), shown(768);
    map[767] = 5;
    b.draw(map.data(), shown.data());
    assert(shown[0] == (5 ^ 0xC00));
    assert(P::nameOffset(P::lab, 0, 1) == 16384 && P::placeOffset(P::mobile, 0, 1, false) == 12800);
    P::Arrows a;
    int most = 0;
    for (int i = 0; i < 200; ++i) a.update(), most = std::max(most, a.distance);
    assert(most == 14 && a.distance >= 0);
}
} // namespace lab_menu_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
int menuBackdropRun(int place, int way, int frame, const uint16_t* maps, uint16_t* shown, int* out) {
    spectrobes::MenuBackdrop b;
    b.frame = frame;
    b.update(place, way);
    b.draw(maps + 768 * b.picture(), shown);
    *out = b.set;
    return b.frame;
}
void menuLabels(int mobile, int page, int entry, const uint8_t* names, const uint8_t* places, uint8_t* tiles, int* out) {
    using P = spectrobes::LabMenuPictures;
    const auto& labels = mobile ? P::mobile : P::lab;
    P::cut(names, P::nameOffset(labels, page, entry), tiles);
    const auto& pages = mobile ? spectrobes::mobilePages : spectrobes::labPages;
    for (int i = 0; i < 5; ++i) {
        const int place = pages.pages[unsigned(page)].place[unsigned(i)];
        const auto at = spectrobes::LabMenu::placeOnMap(place);
        *out++ = place, *out++ = at.x, *out++ = at.y;
        tiles += 2048;
        if (place != spectrobes::MenuPage::nowhere) P::cut(places, P::placeOffset(labels, page, i, false), tiles);
    }
    tiles += 2048;
    P::cut(places, P::placeOffset(labels, page, entry, true), tiles);
}
void menuArrows(int* s) {
    spectrobes::LabMenuPictures::Arrows a{s[0], s[1], s[2], s[3]};
    a.update();
    for (int v : {a.step, a.way, a.waited, a.distance, a.leftX(), a.rightX()}) *s++ = v;
}
void menuSigns(int* s) {
    spectrobes::LabMenuPictures::Signs a{s[0], s[1], s[2]};
    a.update();
    for (int v : {a.step, a.waited, a.way, a.x()}) *s++ = v;
}
int menuSprites(int mobile, int page, int* out) {
    using P = spectrobes::LabMenuPictures;
    const auto& s = mobile ? P::mobileSprites : P::labSprites;
    int count = 0;
    const auto put = [&](int lower, uint32_t look, int x, int y) { for (int v : {lower, int(look), x, y}) out[count++] = v; };
    const auto start = spectrobes::LabMenu::placeOnMap(0);
    put(1, s.title.look, s.title.x, s.title.y);
    put(1, s.marker, start.x, start.y), put(1, s.cursor, start.x, start.y);
    for (const auto& p : s.panels) if (p.look) put(0, p.look, p.x, p.y);
    put(0, s.name, P::nameX, P::nameY), put(0, s.nameFrame, P::nameX, P::nameY);
    put(0, s.leftArrow, P::Arrows::left, P::Arrows::top), put(0, s.rightArrow, P::Arrows::right, P::Arrows::top);
    const auto& pages = mobile ? spectrobes::mobilePages : spectrobes::labPages;
    for (int i : pages.pages[unsigned(page)].place) put(1, s.place, spectrobes::LabMenu::placeOnMap(i).x, spectrobes::LabMenu::placeOnMap(i).y);
    put(1, s.lowerSign, P::hidden, P::signY), put(0, s.upperSign, P::hidden, P::signY);
    return count;
}
}
#endif
