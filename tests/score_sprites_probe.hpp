// The sprites, tiles and windows of the course score and of the two model viewers (overlay 8).
#pragma once

#include <cassert>

#include "../game/battle/score_sprites.hpp"
#include "../game/book/viewer_tiles.hpp"
#include "screen_probe.hpp"

namespace score_sprites_test {
using namespace spectrobes;

inline void testScoreSprites() {
    battle::ScoreHost host;
    std::array<uint16_t, 32> memory{};
    host.screen.write = [&](uint32_t at, const uint16_t* values, unsigned count) {
        std::copy(values, values + count, memory.begin() + at);
    };
    battle::ScoreScreen r;
    r.flags = battle::ScoreScreen::time;
    r.minutes = 7, r.seconds = 40, r.timePoints = 1230;
    sprites::Window line;
    battle::runScoreWindow(0x020A6668, line, r, host);
    assert(memory[0] == 0 && memory[1] == 0xA308 && memory[2] == 0xA321 && memory[16] == 0xA341);
    assert(memory[8] == 0 && memory[9] == 0xA302 && memory[12] == 0xA301 && memory[13] == 0xA320);
    // The path stops at ten tiles.
    sprites::Sprite path;
    r.column = 12;
    battle::runScoreSprite(0x020A6F8C, path, r, host);
    assert(memory[0] == 10 && memory[3] == 0x10E0 && memory[30] == 0x10E1 && path.x == 240 << 16);

    sprites::Window number;
    viewer::settingTiles(number, {1, 46, 3, 0, 12}, host.screen);
    assert(memory[0] == 0x11 && memory[2] == 0x11 && memory[5] == 0x13 && memory[9] == 0 && memory[11] == 0x12);
    assert(viewer::cursorTile(7) == 140);
}
} // namespace score_sprites_test

#ifdef REFERENCE_TEST
extern "C" int scoreSpriteRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                              uint8_t* buffers, uint32_t* out) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    battle::ScoreScreen r;
    const auto map = [&](bool save) {
        const screen_test::Codec c{bytes, save};
        c(0, r.flags), c(2, r.column), c(10, r.course), c(11, r.reached), c(12, r.size), c(14, r.bestLayers);
        c(16, r.bestScore), c(20, r.x), c(22, r.y), c(24, r.climbed), c(30, r.layersWon), c(32, r.minutes);
        c(34, r.seconds), c(36, r.damageDealt), c(44, r.damageTaken), c(52, r.fallenCount), c(56, r.layerPoints);
        c(60, r.timePoints), c(64, r.dealtPoints), c(72, r.takenPoints), c(80, r.fallenPoints), c(84, r.defeatPoints);
        c(88, r.completionPoints), c(92, r.sum), c(100, r.placing);
    };
    map(false);
    battle::ScoreHost host;
    host.screen = engine.host();
    const uint32_t save = engine.read<uint32_t>(0x02089AF4);
    host.rewarded = [&](uint16_t item) { return engine.read<uint8_t>(save + 0x1554 + item) != 0; };
    host.reward = [&](uint16_t item) { engine.log(30, item); };
    host.consolation = [&] { engine.log(31, engine.read<uint8_t>(save + 0x1504 + 14) < 99); };
    host.titles = [&] { engine.log(32); return 0x02280000u; };
    const bool known =
        kind ? screen_test::with<sprites::Window>(item, [&](auto& w) { return runScoreWindow(callback, w, r, host); })
             : screen_test::with<sprites::Sprite>(item, [&](auto& s) { return runScoreSprite(callback, s, r, host); });
    map(true);
    return known ? engine.count : -1;
}

// Kind 0 is the viewer of one model, 1 the one of six.
extern "C" int viewerTileRun(int kind, uint32_t callback, uint8_t* item, uint8_t* bytes, const uint8_t* ram,
                             uint8_t* buffers, uint32_t* out) {
    using namespace spectrobes;
    screen_test::Engine engine{ram, buffers, out};
    const screen_test::Codec c{bytes, false};
    const auto host = engine.host();
    return screen_test::with<sprites::Window>(item, [&](auto& w) {
        if (!kind) {
            uint16_t row = 0;
            viewer::Settings settings;
            c(0, row), c(2, settings);
            return viewer::runTiles(callback, w, row, settings, host);
        }
        viewer::Lineup r;
        c(4, r.memory), c(16048, r.placing);
        for (unsigned i = 0; i < 6; ++i) c(16 + 2672 * i, r.slots[i]);
        return viewer::runLineupTiles(callback, w, r, host);
    }) ? engine.count : -1;
}

extern "C" int scorePlacementRun(int which, int* out) {
    using namespace spectrobes;
    if (which == 0) return screen_test::copyPlacements(battle::score::placements, out);
    if (which == 1) return screen_test::copyPlacements(viewer::placements, out);
    return screen_test::copyPlacements(viewer::lineupPlacements, out);
}
// Three tiles of the cursor in the map, or none.
extern "C" int viewerCursorRun(int cell, int shown, uint16_t* map) {
    using namespace spectrobes;
    for (unsigned i = 0; i < 3; ++i) map[viewer::cursorTile(unsigned(cell)) + i] = shown ? viewer::cursorTiles[i] : 0;
    return 0;
}
#endif
