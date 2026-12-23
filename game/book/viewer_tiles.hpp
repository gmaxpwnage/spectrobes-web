// The numbers on the upper screen of the two model viewers for the developers (Seq_SpeViewer and
// Seq_SpeViewer2 in overlay 8). Their menus are in model_viewer.hpp and model_lineup.hpp.
#pragma once

#include "model_viewer.hpp"
#include "../console/screen_host.hpp"

namespace spectrobes::viewer {
using screens::Placement;
using screens::ScreenHost;
using screens::Window;

// 020AB160 and 020AD320
inline constexpr Placement placements[] = {
    {Placement::tiles, 18, 8, 2, 0x020B3220}, {Placement::tiles, 18, 12, 4, 0x020B3214},
    {Placement::tiles, 18, 8, 3, 0x020B3208}, {Placement::tiles, 18, 0, 2, 0x020B322C},
};
inline constexpr Placement lineupPlacements[] = {
    {Placement::tiles, 18, 0, 2, 0x020B35B0}, {Placement::tiles, 19, 8, 3, 0x020B35D4},
    {Placement::tiles, 19, 8, 4, 0x020B35C8}, {Placement::tiles, 19, 12, 3, 0x020B35D4, 1},
    {Placement::tiles, 19, 12, 4, 0x020B35C8, 1}, {Placement::tiles, 19, 16, 3, 0x020B35D4, 2},
    {Placement::tiles, 19, 16, 4, 0x020B35C8, 2}, {Placement::tiles, 19, 20, 3, 0x020B35D4, 3},
    {Placement::tiles, 19, 20, 4, 0x020B35C8, 3}, {Placement::tiles, 19, 24, 3, 0x020B35D4, 4},
    {Placement::tiles, 19, 24, 4, 0x020B35C8, 4}, {Placement::tiles, 19, 28, 3, 0x020B35D4, 5},
    {Placement::tiles, 19, 28, 4, 0x020B35C8, 5}, {Placement::tiles, 19, 26, 12, 0x020B35BC},
    {Placement::tiles, 19, 26, 13, 0x020B35BC, 1}, {Placement::tiles, 19, 26, 14, 0x020B35BC, 2},
    {Placement::tiles, 19, 26, 16, 0x020B35BC, 3},
};

using Settings = std::array<uint16_t, 5>;  // Sheet, entry, motion, color and part.

// 020ABCAC and 020AE224: the species, the motion, the color and the part below each other.
inline void settingTiles(Window& w, const Settings& settings, const ScreenHost& host) {
    std::array<uint16_t, 12> tiles{};
    const uint16_t values[] = {ModelViewer::species(settings[0], settings[1]), settings[2], settings[3], settings[4]};
    unsigned at = 0;
    for (auto value : values)
        for (auto digit : screens::digits<3>(value)) tiles[at++] = digit == 10 ? 0 : uint16_t(0x10 + digit);
    screens::showTiles(w, tiles, host);
}

// 020AD874: five hexadecimal digits.
inline void addressTiles(Window& w, uint32_t value, const ScreenHost& host) {
    if (value >= 0xFFFFF) value = 0xFFFFF;
    std::array<uint16_t, 5> tiles{};
    for (unsigned i = 0; i < 5; ++i) {
        const unsigned digit = value >> (16 - 4 * i) & 15;
        tiles[i] = uint16_t(digit < 10 ? 0x10 + digit : 0x56 + digit);
    }
    screens::showTiles(w, tiles, host);
}

// The tiles of the viewer of one model, except for its menu's frame (020AB874).
inline bool runTiles(uint32_t callback, Window& w, uint16_t row, const Settings& settings, const ScreenHost& host) {
    const auto cursor = [&] {
        std::array<uint16_t, 10> tiles{};
        tiles[2 * row] = 0x35, tiles[2 * row + 1] = 0x36;
        screens::showTiles(w, tiles, host);
    };
    switch (callback) {
    case 0x020AB7CC: w.field2C = host.buffer(20, 0x020B3564); [[fallthrough]];
    case 0x020AB7B4: screens::showTiles(w, 0x020B3268 + 20 * settings[0], 10, host); return true;
    case 0x020AB70C: w.field2C = host.buffer(14, 0x020B354C); [[fallthrough]];
    case 0x020AB6F4: screens::showTiles(w, 0x020B32A4 + 14 * settings[2], 7, host); return true;
    case 0x020ABC14: w.field2C = host.buffer(24, 0x020B3590); [[fallthrough]];
    case 0x020ABBC8: settingTiles(w, settings, host); return true;
    case 0x020ABB10: w.field2C = host.buffer(20, 0x020B357C); cursor(); return true;
    default: return false;
    }
}

// The viewer of six: a mark and the settings of each, and the memory its files and textures use.
struct Lineup {
    uint16_t cell = 0;                   // +0, row * 6 + slot
    std::array<uint32_t, 3> memory{};    // +4
    std::array<Settings, 6> slots{};     // +16, 2672 bytes each
    uint32_t placing = 0;                // +16048
};

inline bool runLineupTiles(uint32_t callback, Window& w, const Lineup& r, const ScreenHost& host) {
    auto& slot = w.bytes40[0];
    const auto create = [&](unsigned bytes, uint32_t tag) {
        w.field2C = host.buffer(bytes, tag);
        slot = uint8_t(r.placing);
    };
    switch (callback) {
    case 0x020ADADC: create(6, 0x020B368C); [[fallthrough]];
    case 0x020ADAB8: screens::showTiles(w, 0x020B3610 + 6 * r.slots[slot][0], 3, host); return true;
    case 0x020AE174: create(24, 0x020B36A4); [[fallthrough]];
    case 0x020AE11C: settingTiles(w, r.slots[slot], host); return true;
    // The last one adds the first and the third.
    case 0x020AD9B0: create(10, 0x020B3674); [[fallthrough]];
    case 0x020AD99C: addressTiles(w, slot == 3 ? r.memory[0] + r.memory[2] : r.memory[slot], host); return true;
    default: return false;
    }
}

// 020AE014 draws the cursor into the layer's map, 020AE098 takes it out.
inline uint16_t cursorTile(unsigned cell) { return uint16_t(32 * (cell / 6) + 104 + 4 * (cell % 6)); }
inline constexpr std::array<uint16_t, 3> cursorTiles{0x101D, 0x101E, 0x101F};

} // namespace spectrobes::viewer
