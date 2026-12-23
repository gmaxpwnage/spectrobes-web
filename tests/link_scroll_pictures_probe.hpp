#pragma once
#include <cassert>
#include <cstring>
#include "../game/wireless/link_scroll_pictures.hpp"

namespace link_scroll_pictures_test {
using namespace spectrobes;
struct Host {
    int sounds = 0;
    void sound(int id) { assert(id == 1); ++sounds; }
};

inline void testScrollPictures() {
    LinkScroll scroll;
    LinkScrollPictures pictures(false);
    Host host;
    auto word = [](uint32_t at) { return at; };
    pictures.update(scroll, true, LinkScroll::Drag::down, true, 190, word, host);
    assert(scroll.position == 32 && scroll.bar == 9 && pictures.items[0].y == 56 * 65536);
    assert(host.sounds == 1 && pictures.items[2].bytes27[0] == 19);
    for (int i = 0; i < 19; ++i)
        pictures.update(scroll, true, LinkScroll::Drag::none, false, 0, word, host);
    assert(pictures.items[2].active == 0x020E5CF8 && pictures.items[0].y == 65 * 65536);
}

#ifdef REFERENCE_TEST
extern "C" void linkScrollPictures(int room, int init, void* items, int* state, int open, int held,
                                   int pressed, int y, const uint8_t* ram) {
    LinkScrollPictures pictures(room);
    LinkScroll scroll;
    Host host;
    static_assert(sizeof(pictures.items) == 228);
    if (!init) {
        std::memcpy(pictures.items.data(), items, sizeof(pictures.items));
        scroll.position = state[0];
        scroll.bar = state[1];
        pictures.update(scroll, open, LinkScroll::Drag(held), pressed, y, [&](uint32_t at) {
            uint32_t v;
            std::memcpy(&v, ram + (at - 0x02000000), 4);
            return v;
        }, host);
    }
    std::memcpy(items, pictures.items.data(), sizeof(pictures.items));
    state[0] = scroll.position;
    state[1] = scroll.bar;
    state[2] = host.sounds;
}
#endif
} // namespace link_scroll_pictures_test
