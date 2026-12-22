// The lower screen of a chamber in the incubator (overlay 2).
#pragma once

#include <cassert>

#include "../game/incubator/partner_panel.hpp"

namespace partner_panel_test {
using spectrobes::incubator::PartnerPanel;

inline void testPartnerPanel() {
    using P = PartnerPanel;
    assert(P::bar(0, false, false).empty() && P::bar(100, false, false).size() == 3 && P::bar(1, false, true).empty());
    assert(P::number(407, false)[0].number == 0x414 && P::number(407, false)[2].number == 0x417);
    assert(P::hidden(true, false) == 1 && P::attack(99, 2) == 1 && P::attack(101, 1) == 2);
    P::Icons icons;
    assert(icons.update(0, 5) == 5 && !icons.update(0, 5) && !icons.update(0, 6) && icons.update(0, 6) == 6);
    assert(P::friendOf(true, true, true, false) == P::Friend::away);
}
} // namespace partner_panel_test

#ifdef REFERENCE_TEST
extern "C" {
// kind 0: bar, 1: background, 2: frame, 3: number (value may be 0 to 999)
int panelPicture(int kind, int value, int flags, uint16_t* out) {
    using P = spectrobes::incubator::PartnerPanel;
    const bool right = flags & 1, second = flags & 2;
    const auto all = kind == 0 ? P::bar(uint8_t(value), right, second) : kind == 1 ? P::background(uint8_t(value), right)
        : kind == 2 ? P::frame(uint8_t(value), right) : P::number(value, second);
    *out++ = uint16_t(all.size());
    for (const auto& t : all) *out++ = t.y, *out++ = t.x, *out++ = t.number;
    return int(all.size());
}
int panelSprites(int side, int level, int* out) {
    using P = spectrobes::incubator::PartnerPanel;
    const auto all = side < 2 ? P::sprites(side, uint8_t(level)) : P::lights();
    for (const auto& s : all) *out++ = int(s.look), *out++ = s.x, *out++ = s.y, *out++ = s.value;
    return int(all.size());
}
int panelFiles(int* out) {
    using P = spectrobes::incubator::PartnerPanel;
    for (const auto& f : P::files) *out++ = f.number, *out++ = int(f.to);
    for (const auto& side : P::lines) for (int line : side) *out++ = line;
    return int(P::files.size());
}
int panelFull(int value, int limit, int level) { return spectrobes::incubator::PartnerPanel::full(uint16_t(value), uint16_t(limit), uint8_t(level)); }
int panelFriend(int present, int known, int other, int isOther) {
    return int(spectrobes::incubator::PartnerPanel::friendOf(present, known, other, isOther));
}
int panelHidden(int left, int right) { return spectrobes::incubator::PartnerPanel::hidden(left, right); }
int panelBefriends(int screen) { return spectrobes::incubator::PartnerPanel::befriends(screen); }
int panelAttack(int species, int element) { return spectrobes::incubator::PartnerPanel::attack(uint16_t(species), unsigned(element)); }
int panelIcons(uint8_t* shown, const uint16_t* now, int* out) {
    spectrobes::incubator::PartnerPanel::Icons icons{{shown[0], shown[1]}};
    int count = 0;
    for (unsigned side = 0; side < 2; ++side)
        if (const auto species = icons.update(side, now[side])) out[count++] = int(side), out[count++] = *species, out[count++] = icons.places[side];
    shown[0] = icons.species[0], shown[1] = icons.species[1];
    return count / 3;
}
}
#endif
