// The small panels of the incubator (overlay 2).
#pragma once

#include <cassert>

#include "../game/incubator/panel_pictures.hpp"
#include "screen_probe.hpp"

namespace panel_pictures_test {
using namespace spectrobes;

inline void testPanelPictures() {
    using namespace incubator;
    PanelHost host;
    std::vector<unsigned> sounds;
    host.screen.sound = [&](unsigned, unsigned sound) { sounds.push_back(sound); };
    // The A button that opened the question does not answer it in the same frame.
    Panel r;
    r.step = Panel::ask;
    sprites::Sprite button;
    host.input.keys = 1;
    runPanelSprite(0x020A57F4, button, r, host);
    assert(r.step == Panel::ask && sounds.empty());
    runPanelSprite(0x020A57F4, button, r, host);
    assert(r.step == Panel::accepted && sounds.size() == 1 && sounds[0] == 2);
}
} // namespace panel_pictures_test

#ifdef REFERENCE_TEST
// `layout`: 0 evolution, 1 chamber, 2 parts, 3 a record's own data, 4 a number in place of it.
extern "C" int panelPictureRun(int layout, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                               uint8_t* buffers, uint32_t* out, uint8_t* flag) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    incubator::PanelHost host;
    host.screen = engine.host();
    host.fadeOut = [&] { engine.log(23); };
    host.erase = [&](uint32_t at, unsigned n) { engine.log(20, at, n); };
    host.show = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(22, from, to, n); };
    host.blank = [&](uint32_t at, unsigned n) { engine.log(24, at, n); };
    host.move = [&](uint32_t from, uint32_t to, unsigned n) { engine.log(21, from, to, n); };
    host.dismissed = [&] { std::memset(flag, 0, 4); };
    host.input = {engine.read<uint16_t>(0x02089BD6), engine.read<int16_t>(0x02089BFC), engine.read<int16_t>(0x02089BFE),
                  engine.read<uint16_t>(0x02084602), false};
    bool known = false;
    if (layout >= 5) {
        known = screen_test::with<sprites::Window>(item, [&](auto& w) {
            if (layout == 6) return incubator::runChamberMessage(callback, w, bytes[2], host);
            uint32_t pointer;
            std::memcpy(&pointer, bytes, 4);
            const int chosen = engine.read<int8_t>(pointer);
            return incubator::runPanelWindow(callback, w, w.data + (callback == 0x020AB654 ? 0 : 4 + 24 * chosen), bytes[76 + chosen], host);
        });
        return known ? engine.count : -1;
    }
    incubator::Panel r;
    const auto fields = [&](bool save) {
        const screen_test::Codec c{bytes, save};
        uint8_t step = uint8_t(r.step);
        if (layout == 0) c(1, r.busy), c(2, step), r.step = step;
        if (layout == 1) c(0, r.leaving), c(6, r.step);
        if (layout == 2) c(0, r.leaving), c(1, r.closed);
        if (layout == 3) c(0, r.kind), c(2, r.picture);
    };
    fields(false);
    if (layout == 3) r.second = bytes[3];
    known = screen_test::with<sprites::Sprite>(item, [&](auto& s) {
        r.choice = s.data;
        return incubator::runPanelSprite(callback, s, r, host) || incubator::runDigit(callback, s, bytes[0], host.screen);
    });
    fields(true);
    return known ? engine.count : -1;
}

extern "C" int panelPlacementRun(int which, int* out) {
    using namespace spectrobes::incubator;
    using screen_test::copyPlacements;
    switch (which) {
    case 0: return copyPlacements(evolutionPanel, out);
    case 1: return copyPlacements(partPanel, out);
    case 2: return copyPlacements(chamberPanel, out);
    default: return copyPlacements(chamberWindows, out);
    }
}
#endif
