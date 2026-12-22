// The sprites, tiles and windows of the scene after a won battle (overlay 8).
#pragma once

#include <cassert>

#include "../game/battle/result_sprites.hpp"
#include "screen_probe.hpp"

namespace result_sprites_test {
using namespace spectrobes;

inline void testResultSprites() {
    // A bar of 88 pixels: a tip, blocks from the right and the end.
    battle::ResultHost host;
    std::array<uint16_t, 32> memory{};
    host.screen.write = [&](uint32_t at, const uint16_t* values, unsigned count) {
        std::copy(values, values + count, memory.begin() + at);
    };
    sprites::Sprite bar;
    battle::result::filledBar(bar, 100, true, host.screen);
    assert(memory[0] == 5 && memory[2] == 80 && memory[3] == 0x401F && memory[5] == 0x48 && memory[8] == 0x4028);
    battle::result::filledBar(bar, 1, false, host.screen);
    assert(memory[0] == 1 && memory[3] == 0x1048);

    // Health counts up to what the gained levels add, but not past the limit of the species.
    battle::ResultScreen r;
    auto& partner = r.partners[1];
    partner.present = true;
    partner.growth[0] = {97, 99, 103, 0, 100, 0, 6};
    r.placing = 1;
    sprites::Window number;
    host.screen.buffer = [](unsigned, uint32_t) { return 0u; };
    battle::runResultWindow(0x020A528C, number, r, host);
    for (int i = 0; i < 5; ++i) battle::runResultWindow(number.update, number, r, host);
    assert(partner.growth[0].shown == 99 && memory[0] == 0 && memory[1] == 0x426A && memory[2] == 0x426A);
}
} // namespace result_sprites_test

#ifdef REFERENCE_TEST
// Kind 0 is a sprite, 1 a window. `save` starts at save+0x990.
extern "C" int resultSpriteRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                               uint8_t* buffers, uint32_t* out) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    battle::ResultScreen r;
    const auto map = [&](bool save) {
        const screen_test::Codec c{bytes, save};
        c(0, r.flags), c(120, r.choice), c(124, r.money), c(128, r.moneyReached), c(136, r.gained), c(144, r.reward);
        c(148, r.item), c(152, r.placing), c(92, r.species), c(100, r.records), c(108, r.opponents);
        for (unsigned i = 0; i < 2; ++i) {
            auto& p = r.partners[i];
            c(8 + 42 * i, p.hp), c(132 + 2 * i, p.level), c(10 + 42 * i, p.growth[0].shown);
            for (unsigned t = 0; t < 3; ++t) {
                auto& g = p.growth[t];
                const unsigned at = 8 + 42 * i + 14 * t;
                if (t) c(at, g.shown), c(at + 2, g.limit);
                c(at + 4, g.reached), c(at + 6, g.points), c(at + 8, g.need), c(at + 10, g.target), c(at + 12, g.growth);
            }
        }
    };
    map(false);
    for (unsigned i = 0; i < 2; ++i) {
        r.partners[i].present = r.species[i] != 0;
        if (!r.species[i]) continue;
        r.partners[i].growth[0].limit = engine.read<uint16_t>(r.species[i] + 28);
        r.category[i] = engine.read<uint16_t>(r.species[i] + 78) & 7;
    }
    const uint32_t save = engine.read<uint32_t>(0x02089AF4);
    r.encounter = engine.read<uint16_t>(save + 0x10AA), r.encounterGroup = engine.read<uint16_t>(save + 0x10B2);
    r.layers = engine.read<uint8_t>(save + 0x1B71);
    for (unsigned side = 0; side < 2; ++side)
        for (unsigned i = 0; i < 3; ++i) {
            const uint32_t at = save + 0x990 + 888 * engine.read<uint16_t>(save + 0x10CC + 2 * side) + 112 * i;
            auto& m = side ? r.foes[i] : r.team[i];
            m = {engine.read<uint16_t>(at + 44), engine.read<uint16_t>(at + 46), engine.read<uint16_t>(at + 48),
                 engine.read<uint16_t>(at + 50), engine.read<uint16_t>(at + 36)};
        }
    battle::ResultHost host;
    host.screen = engine.host();
    host.icon = [&](uint16_t species, unsigned layer, uint16_t tile) { engine.log(20, species, layer, tile); };
    host.krawlIcon = [&](uint16_t krawl, uint16_t tile, uint16_t palette) { engine.log(21, krawl, tile, palette); };
    host.clearIcon = [&](uint16_t tile) { engine.log(22, tile); };
    host.palette = [&](uint32_t buffer, uint16_t palette) { engine.log(23, buffer, palette); };
    const bool known =
        kind ? screen_test::with<sprites::Window>(item, [&](auto& w) { return runResultWindow(callback, w, r, host); })
             : screen_test::with<sprites::Sprite>(item, [&](auto& s) { return runResultSprite(callback, s, r, host); });
    map(true);
    return known ? engine.count : -1;
}

extern "C" int resultPlacementRun(int, int* out) {
    return screen_test::copyPlacements(spectrobes::battle::result::placements, out);
}
#endif
