#pragma once

#include <cassert>

#include "../game/save/collection.hpp"
#include "../game/incubator/ring_menu.hpp"

namespace ring_menu_test {

using namespace spectrobes;
using namespace spectrobes::incubator;

inline void testRingMenu() {
    using Pen = RingMenu::Pen;
    using Event = RingMenu::Event;
    RingMenu menu(4, 12);
    auto play = [&](RingMenu::Input input = {}) { return menu.update(input, RingMenu::lightAt); };
    auto tap = [&](int x, int y, int movedX = 0) {
        play({Pen::down, x, y});
        play({Pen::move, x + movedX, y, movedX});
        return play({Pen::up, x, y});
    };
    auto settle = [&] {
        int frames = 0;
        while (menu.turning()) play(), ++frames;
        return frames;
    };
    // The light at the back needs two steps of twelve frames.
    assert(tap(128, 46) == Event::turned && settle() == 24 && menu.front() == 2);
    assert(menu.angle(2) == RingMenu::frontAngle);
    // A swipe to the right goes back by one, and a tap accepts.
    assert(tap(128, 108, 9) == Event::turned);
    settle();
    assert(menu.front() == 1 && tap(128, 108) == Event::accepted);
    // The buttons turn the same way.
    play({Pen::none, 0, 0, 0, true});
    settle();
    assert(menu.front() == 2);

    RingMenu chambers(4, 8, RingMenu::lampFrames);
    chambers.open(3);
    while (chambers.turning()) chambers.update({}, RingMenu::lightAt);
    assert(chambers.front() == 3);
}

#ifdef REFERENCE_TEST
struct Ring {
    RingMenu menu;
    RingMenu::Layout layout;
    int screen;
};
extern "C" Ring* ringCreate(int screen, int entries) {
    static constexpr RingMenu::Layout layouts[] = {RingMenu::lights, RingMenu::parts, RingMenu::chambers};
    return new Ring{screen == 2 ? RingMenu(4, 8, RingMenu::lampFrames) : RingMenu(uint8_t(entries), 12), layouts[screen], screen};
}
extern "C" void ringDestroy(Ring* ring) { delete ring; }
extern "C" void ringOpen(Ring* ring, int entry) { ring->menu.open(uint8_t(entry)); }
// Pen, x, y, movement, left, right, accept and the chamber under the pen.
extern "C" int ringUpdate(Ring* ring, int entries, const int* in) {
    auto hit = [&](int x, int y) -> std::optional<uint8_t> {
        if (ring->screen == 0) return RingMenu::lightAt(x, y);
        if (ring->screen == 1) return RingMenu::partAt(uint8_t(entries), x, y);
        if (in[7] < 0) return {};
        return uint8_t((in[7] + 4 - ring->menu.front()) % 4);
    };
    return int(ring->menu.update({RingMenu::Pen(in[0]), in[1], in[2], in[3], bool(in[4]), bool(in[5]), bool(in[6])}, hit));
}
extern "C" void ringRead(const Ring* ring, int entries, const int16_t* sinCos, int* out) {
    *out++ = ring->menu.front();
    *out++ = ring->menu.turning();
    for (int i = 0; i < entries; ++i) {
        const auto place = ring->menu.position(unsigned(i), ring->layout, {nullptr, sinCos});
        for (int value : {int(ring->menu.angle(unsigned(i))), int(place.x), int(place.y), int(place.z)}) *out++ = value;
    }
}
extern "C" int partsToWear(const uint8_t* counts, int species, uint8_t* out) {
    Collection collection;
    std::copy_n(counts, collection.partCounts.size(), collection.partCounts.begin());
    const auto parts = collection.partsToWear(uint16_t(species));
    std::copy(parts.begin(), parts.end(), out);
    return int(parts.size());
}
extern "C" void exchangePart(uint8_t* counts, int species, int worn, int wanted) {
    Collection collection;
    std::copy_n(counts, collection.partCounts.size(), collection.partCounts.begin());
    collection.exchangePart(uint16_t(species), unsigned(worn), unsigned(wanted));
    std::copy_n(collection.partCounts.begin(), collection.partCounts.size(), counts);
}
#endif

} // namespace ring_menu_test
