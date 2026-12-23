// The pictures of the scene after a won battle (Seq_BtlRslt in overlay 8). The counting itself
// is in result.hpp.
#pragma once

#include <array>
#include <cstdint>

#include "../console/screen_host.hpp"
#include "result.hpp"

namespace spectrobes::battle {

// Its data at work+0x11BA4.
struct ResultScreen {
    using Growth = BattleResult::Growth;
    using Partner = BattleResult::Partner;

    // A place of either side: save+0x990, 888 bytes a side (its number at save+0x10CC and
    // +0x10CE) and 112 a place.
    struct Member {
        enum Kind : uint16_t { none, player, spectrobe, krawl };
        uint16_t kind = none, number = 0;    // +44, +46
        uint16_t health = 0, limit = 0;      // +48, +50
        uint16_t category = 0;               // +36
    };

    int16_t flags = 0;                       // +0: a trait's points run (1, 2, 4), 16 skips, 32 asks
    // +8, 42 bytes each: the health, then 14 bytes for each trait. The limit of the health is in
    // the species' row, and the levels are at +132.
    std::array<Partner, 2> partners{};
    std::array<uint16_t, 2> category{};      // Of the species, bits 0 to 2 of its halfword +78.
    std::array<uint32_t, 2> species{};       // +92, the rows, 0 without a partner
    std::array<uint32_t, 2> records{};       // +100
    std::array<uint32_t, 3> opponents{};     // +108, the rows
    int16_t choice = 0;                      // +120
    int32_t money = 0, moneyReached = 0;     // +124, +128
    std::array<uint16_t, 3> gained{};        // +136, the points for each trait
    int32_t reward = 0, item = 0;            // +144, +148
    uint32_t placing = 0;                    // +152
    std::array<Member, 3> team{}, foes{};
    uint16_t encounter = 0, encounterGroup = 0;  // save+0x10AA and +0x10B2
    uint8_t layers = 0;                      // save+0x1B71
};

struct ResultHost {
    screens::ScreenHost screen;
    // The tiles of a Spectrobe's icon (02022718) or a Krawl's (02022048, with its colors,
    // 02021FFC, in `palette`), and 16 empty tiles (02042140).
    std::function<void(uint16_t species, unsigned layer, uint16_t tile)> icon;
    std::function<void(uint16_t krawl, uint16_t tile, uint16_t palette)> krawlIcon;
    std::function<void(uint16_t tile)> clearIcon;
    std::function<void(uint32_t buffer, uint16_t palette)> palette;  // 020A3340, for four parts
};

namespace result {
using screens::ScreenHost;
using screens::Sprite;
using screens::Window;

using screens::Placement;
using screens::lower;
using screens::upper;

// 020A1DB8. 020A18CC adds the window of the question later: layer 8, row 864, 020B25FC.
inline constexpr Placement placements[] = {
    {Placement::tiles, 19, 9, 10, 0x020B25D8}, {Placement::tiles, 19, 9, 13, 0x020B262C},
    {Placement::tiles, 19, 9, 16, 0x020B25CC}, {Placement::tiles, 19, 9, 4, 0x020B25C0},
    {Placement::tiles, 19, 20, 10, 0x020B25D8, 1}, {Placement::tiles, 19, 20, 13, 0x020B262C, 1},
    {Placement::tiles, 19, 20, 16, 0x020B25CC, 1}, {Placement::tiles, 19, 22, 4, 0x020B25C0, 1},
    {Placement::tiles, 19, 13, 8, 0x020B2584, 1}, {Placement::sprite, lower, 56, 174, 0x020B250C, 1},
    {Placement::sprite, lower, 34, 70, 0x020B2554, 1}, {Placement::sprite, lower, 34, 94, 0x020B2554, 1},
    {Placement::sprite, lower, 34, 120, 0x020B2554, 1}, {Placement::sprite, lower, 194, 70, 0x020B2554, 1},
    {Placement::sprite, lower, 194, 94, 0x020B2554, 1}, {Placement::sprite, lower, 194, 120, 0x020B2554, 1},
    {Placement::sprite, lower, 12, 88, 0x020B2590, 1}, {Placement::sprite, lower, 12, 112, 0x020B2590, 1},
    {Placement::sprite, lower, 12, 136, 0x020B2590, 1}, {Placement::sprite, lower, 156, 88, 0x020B2590, 1},
    {Placement::sprite, lower, 156, 112, 0x020B2590, 1}, {Placement::sprite, lower, 156, 136, 0x020B2590, 1},
    {Placement::sprite, lower, 100, 88, 0x020B259C, 1}, {Placement::sprite, lower, 100, 112, 0x020B259C, 1},
    {Placement::sprite, lower, 100, 136, 0x020B259C, 1}, {Placement::sprite, lower, 244, 88, 0x020B259C, 1},
    {Placement::sprite, lower, 244, 112, 0x020B259C, 1}, {Placement::sprite, lower, 244, 136, 0x020B259C, 1},
    {Placement::sprite, lower, 12, 12, 0x020B25B4}, {Placement::sprite, lower, 98, 28, 0x020B25E4},
    {Placement::sprite, lower, 212, 12, 0x020B25B4, 1}, {Placement::sprite, lower, 140, 28, 0x020B25E4, 1},
    {Placement::window, 8, 0, 619, 0x020B2620}, {Placement::window, 8, 0, 625, 0x020B2560},
    {Placement::window, 8, 0, 633, 0x020B2620, 1}, {Placement::window, 8, 0, 639, 0x020B2560, 1},
    {Placement::sprite, upper, 112, 104, 0x020B25A8}, {Placement::sprite, upper, 24, 120, 0x020B25A8, 1},
    {Placement::sprite, upper, 200, 120, 0x020B25A8, 2}, {Placement::sprite, upper, 112, 16, 0x020B25A8, 3},
    {Placement::sprite, upper, 176, 16, 0x020B25A8, 4}, {Placement::sprite, upper, 48, 16, 0x020B25A8, 5},
    {Placement::tiles, 15, 15, 18, 0x020B2530}, {Placement::tiles, 15, 14, 19, 0x020B2524},
    {Placement::tiles, 15, 14, 13, 0x020B2608}, {Placement::tiles, 15, 4, 20, 0x020B2530, 1},
    {Placement::tiles, 15, 3, 21, 0x020B2524, 1}, {Placement::tiles, 15, 3, 15, 0x020B2608, 1},
    {Placement::tiles, 15, 26, 20, 0x020B2530, 2}, {Placement::tiles, 15, 25, 21, 0x020B2524, 2},
    {Placement::tiles, 15, 25, 15, 0x020B2608, 2}, {Placement::tiles, 14, 14, 2, 0x020B2638},
    {Placement::tiles, 14, 22, 2, 0x020B2638, 1}, {Placement::tiles, 14, 6, 2, 0x020B2638, 2},
    {Placement::window, 4, 0, 800, 0x020B2548, 2}, {Placement::window, 4, 0, 806, 0x020B2548, 2},
    {Placement::window, 4, 0, 812, 0x020B2548, 2}, {Placement::window, 4, 0, 768, 0x020B2548, 2},
    {Placement::window, 4, 0, 774, 0x020B2548, 2}, {Placement::window, 4, 0, 780, 0x020B2548, 2},
    {Placement::window, 4, 0, 818, 0x020B2518, 2}, {Placement::window, 4, 0, 786, 0x020B2518, 2},
};

constexpr uint16_t blank = 10;
constexpr uint32_t idle = 0x0201C32C;  // The library's empty callback for windows.

inline void number(Window& w, uint16_t first, uint16_t value, const ScreenHost& host) {
    auto tiles = screens::digits<3>(value);
    for (auto& tile : tiles) tile = tile == blank ? 0 : uint16_t(first + tile);
    screens::showTiles(w, tiles, host);
}

// 020A4D48: all seven digits.
inline void moneyTiles(Window& w, int32_t money, const ScreenHost& host) {
    money = money > 9999999 ? 9999999 : money < 0 ? 0 : money;
    std::array<uint16_t, 7> tiles{};
    for (unsigned i = 7; i-- > 0; money /= 10) tiles[i] = uint16_t(0x4261 + money % 10);
    screens::showTiles(w, tiles, host);
}

// 020A4AC0: no more points are needed.
inline bool complete(const ResultScreen& r, unsigned partner, unsigned trait) {
    const auto& p = r.partners[partner];
    const auto& g = p.growth[trait];
    return p.present && (p.level >= BattleResult::maximumLevel || g.shown >= g.limit);
}

// 020A4B78: the filled part of a bar of 88 pixels. A tip, blocks of one, two or four tiles from
// the right, and the left end. A complete bar has them in palette 4.
inline void filledBar(Sprite& s, unsigned points, bool full, const ScreenHost& host) {
    if (points > 100) points = 100;
    if (!points) {
        s.cell = 0;
        return;
    }
    const unsigned width = points * 87 / 100, tiles = width / 8;
    screens::Parts<6> parts;
    if (!tiles) {
        parts.add({0, 0, uint16_t(0x1048 + width)});
    } else {
        parts.add({0, uint16_t(8 * tiles), uint16_t(0x1018 + width % 8)});
        const unsigned middle = tiles - 1, wide = middle / 4 * 4;
        const bool turned = middle % 4 == 3 && width % 8 == 7;  // Two pictures order them differently.
        const auto one = [&](uint16_t tile) { parts.add({0, uint16_t(8 * middle), tile}); };
        if (middle & 1 && !turned) one(middle == 1 ? 0x1017 : 0x1038);
        if (middle & 2) parts.add({0x4000, uint16_t(8 * wide + 8), 0x1038});
        if (turned) one(0x103A);
        for (unsigned at = wide; at; at -= 4) parts.add({0x4000, uint16_t(0x4000 | (8 * at - 24)), 0x1038});
        parts.add({0, 0, 0x100F});
    }
    if (full)
        for (unsigned i = 0; i < parts.data[0]; ++i) {
            uint16_t& tile = parts.data[3 * i + 3];
            tile = uint16_t((tile & 0xFFF) | 0x4000);
        }
    parts.show(s, host);
}

inline void progress(Sprite& s, const ResultScreen& r, const ScreenHost& host) {
    const auto& g = r.partners[s.bytes48[0]].growth[s.bytes48[1]];
    const bool full = complete(r, s.bytes48[0], s.bytes48[1]);
    filledBar(s, full ? g.need : g.points, full, host);
}

// Which partner and trait a sprite belongs to follows from where it was placed.
inline void locate(Sprite& s, int left, int top) {
    const int y = uint16_t(s.y >> 16);
    s.bytes48[0] = uint16_t(s.x >> 16) == left ? 0 : 1;
    s.bytes48[1] = y == top ? 0 : y == top + 24 ? 1 : 2;
}

// 020A437C and 020A43CC: a plus sign and up to two digits that float up.
inline void showGained(Sprite& s, uint16_t points, const ScreenHost& host) {
    points &= 0xFF;
    if (points > 99) points = 99;
    screens::Parts<3> parts;
    parts.add({0x8000, 0, 0x30CA});
    if (points >= 10) parts.add({0x8000, 8, uint16_t(0x30C0 + points / 10)});
    parts.add({0x8000, uint16_t(points >= 10 ? 16 : 8), uint16_t(0x30C0 + points % 10)});
    if (points < 10) parts.add({0, 16, 0});
    parts.show(s, host);
    s.words[0] = uint16_t(s.y >> 16);
    s.wait = 1, s.script = 0x020B10F8;
}

inline void paint(Sprite& s, uint16_t number, uint16_t health, uint16_t category, uint16_t first,
                  const ResultHost& host) {
    // The last of the five palettes is gray, for a Spectrobe that was defeated.
    host.palette(s.buffer, uint16_t(first + (number && health ? category : 4)));
}

inline ResultScreen::Member member(const ResultScreen& r, unsigned place) {
    return place < 3 ? r.team[place] : r.foes[place - 3];
}
} // namespace result

inline bool runResultSprite(uint32_t callback, sprites::Sprite& s, ResultScreen& r, const ResultHost& host) {
    using Member = ResultScreen::Member;
    const auto& screen = host.screen;
    switch (callback) {
    case 0x020A3A8C: case 0x020A45F8: case 0x020A4674: case 0x020A4798: case 0x020A4510: return true;
    // The six icons on the upper screen, each 16 tiles.
    case 0x020A3A90: {
        constexpr uint32_t pictures[] = {0x020B07F8, 0x020B0830, 0x020B084C, 0x020B0868, 0x020B0884, 0x020B08A0};
        constexpr uint16_t tiles[] = {32, 64, 80, 48, 96, 112};
        const unsigned place = s.bytes48[0] = uint8_t(r.placing);
        s.buffer = screen.buffer(26, 0x020B2AB0);
        screen.copy(s.buffer, pictures[place], 26);
        s.bytes48[1] = uint8_t(place % 3);
        const auto shown = result::member(r, place);
        if (shown.kind == Member::spectrobe) {
            host.icon(shown.number, 12, tiles[place]);
            result::paint(s, shown.number, shown.health, shown.category, 8, host);
        } else if (shown.kind == Member::krawl) {
            host.krawlIcon(shown.number, tiles[place], uint16_t(10 + place));
            host.palette(s.buffer, uint16_t(10 + place));
        } else if (shown.kind != Member::player) {
            host.clearIcon(tiles[place]);
        }
        s.cell = s.buffer;
        return true;
    }
    // The icon and the category of each partner.
    case 0x020A4678: {
        const unsigned at = s.bytes48[0] = uint8_t(r.placing);
        s.buffer = screen.buffer(26, 0x020B2AF4);
        screen.copy(s.buffer, at ? 0x020B0C90 : 0x020B0C58, 26);
        s.cell = 0;
        if (!r.partners[at].present) return true;
        const uint16_t number = screen.half(r.records[at]);
        host.icon(number, 13, uint16_t(96 + 16 * at));
        result::paint(s, number, r.partners[at].hp, r.category[at], 11, host);
        s.cell = s.buffer;
        return true;
    }
    case 0x020A45FC: {
        constexpr uint32_t cells[] = {0x020AFF00, 0x020AFF08, 0x020AFEB8, 0x020AFEC8};
        const unsigned at = s.bytes48[0] = uint8_t(r.placing);
        s.cell = cells[r.partners[at].present ? r.category[at] : 0];
        return true;
    }
    // The cursor of the question.
    case 0x020A41C8: return true;
    case 0x020A4194: s.x = r.flags & 32 ? (r.choice + 1) * 72 * 65536 : screens::offScreen; return true;
    // The points gained, once a trait's points start to run.
    case 0x020A428C:
        s.buffer = screen.buffer(20, 0x020B2AE4);
        result::locate(s, 34, 70);
        s.cell = 0;
        return true;
    case 0x020A41EC: {
        const unsigned trait = s.bytes48[1];
        if (!(r.flags & 1 << trait)) return true;
        const auto& g = r.partners[s.bytes48[0]].growth[trait];
        if (g.target > g.points) {
            screen.sound(2, 141);
            result::showGained(s, r.gained[trait], screen);
        }
        if (s.bytes48[0] == 1) r.flags = int16_t(r.flags & ~(1 << trait));
        return true;
    }
    // The bars of the traits: what is missing, and what has been filled over it.
    case 0x020A479C: {
        result::locate(s, 100, 88);
        const unsigned need = r.partners[s.bytes48[0]].growth[s.bytes48[1]].need;
        const unsigned missing = uint16_t(100 - need) > 100 ? 100 : uint16_t(100 - need);
        s.cell = missing ? screen.entry(0x020B292C, missing * 87 / 100) : 0;
        return true;
    }
    case 0x020A495C:
        s.buffer = screen.buffer(26, 0x020B2B04);
        result::locate(s, 12, 88);
        result::progress(s, r, screen);
        return true;
    case 0x020A48BC: result::progress(s, r, screen); return true;
    // A level is gained, for a trait of the partner whose side the sprite is on.
    case 0x020A4514: {
        const unsigned at = s.bytes48[0] = uint16_t(s.x >> 16) == 256;
        s.bytes48[1] = uint8_t(r.placing);
        s.wait = 1;
        s.words[0] = uint16_t(s.x >> 16), s.words[1] = uint16_t(s.y >> 16);
        s.bytes27[0] = 0;
        s.script = at ? 0x020B13A4 : 0x020B1148;
        screen.sound(0, 47);
        auto& p = r.partners[at];
        ++p.level;
        auto& g = p.growth[s.bytes48[1]];
        g.reached = uint16_t(g.reached + g.growth);
        return true;
    }
    default: return false;
    }
}

inline bool runResultWindow(uint32_t callback, sprites::Window& w, ResultScreen& r, const ResultHost& host) {
    using Member = ResultScreen::Member;
    using Text = screens::ScreenHost::Text;
    const auto& screen = host.screen;
    auto& slot = w.bytes40[0];
    // Health, attack and defense count up to what a gained level adds.
    const auto counter = [&](unsigned trait, uint32_t tag, uint32_t frame) {
        w.field2C = screen.buffer(6, tag);
        slot = uint8_t(r.placing);
        const auto& p = r.partners[slot];
        if (trait == BattleResult::health) w.field3C = p.present ? p.growth[trait].limit : 0;
        w.update = p.present ? frame : result::idle;
        if (p.present) result::number(w, 0x4261, p.growth[trait].shown, screen);
        else screens::showTiles(w, std::array<uint16_t, 3>{}, screen);
    };
    const auto count = [&](unsigned trait) {
        auto& g = r.partners[slot].growth[trait];
        if (g.shown == g.reached || g.shown >= (trait == BattleResult::health ? w.field3C : g.limit)) return;
        result::number(w, 0x4261, ++g.shown, screen);
    };
    const auto strip = [&](unsigned bytes, uint32_t tag) {
        w.size = 0;
        w.field2C = screen.buffer(bytes, tag);
        screen.font(2);
    };
    const auto send = [&](unsigned bytes) {
        screen.wait();
        screen.upload(w.field2C, w.target, bytes);
    };
    // What the player's side has left at the end.
    const auto left = [&](unsigned place) -> uint16_t {
        return place == 0 ? r.team[0].health : place < 3 ? r.partners[place - 1].hp : 0;
    };
    switch (callback) {
    case 0x020A3688: case 0x020A3760: case 0x020A3810: case 0x020A3900: case 0x020A3CB4: case 0x020A3F14:
    case 0x020A5354: case 0x020A5538: case 0x020A5644: case 0x020A58AC: case 0x020A5980: case 0x020A5A68:
        return true;
    // An empty place of the other side covers its frame.
    case 0x020A368C:
        slot = uint8_t(r.placing);
        w.field2C = screen.buffer(32, 0x020B2A8C);
        if (r.foes[slot].kind == Member::none) screens::showTiles(w, std::array<uint16_t, 16>{}, screen);
        return true;
    // The player's side: a defeated one is struck out, the bar and the number of its health.
    case 0x020A3764:
        slot = uint8_t(r.placing);
        if (r.team[slot].kind != Member::none && !left(slot)) w.wait = 1, w.script = 0x020B1088;
        return true;
    case 0x020A3814: {
        slot = uint8_t(r.placing);
        const unsigned health = left(slot) > 999 ? 999 : left(slot);
        // The limits of the partners are at +10 of their 42 bytes, the health shown.
        const unsigned limit = slot ? r.partners[slot - 1].growth[BattleResult::health].shown : r.team[0].limit;
        w.cell = screen.entry(0x020B274C, health ? health * 31 / limit : 0);
        return true;
    }
    case 0x020A3904:
        w.field2C = screen.buffer(6, 0x020B2AA0);
        slot = uint8_t(r.placing);
        if (r.team[slot].kind != Member::none) result::number(w, 0x32E0, left(slot), screen);
        else screens::showTiles(w, std::array<uint16_t, 3>{}, screen);
        return true;
    // The titles of the two sides.
    case 0x020A3CB8: {
        slot = w.row == 818 ? 0 : 1;
        strip(320, 0x020B2AC0);
        const Text line{2, 10};
        if (!slot) {
            if (r.encounter != 2) screen.text(w.field2C, 0, line);
        } else if (r.encounter == 0 && r.encounterGroup >= 33) {
            screen.text(w.field2C, r.opponents[0] + 2, line);
        } else if (r.encounter < 2) {
            screen.message(w.field2C, 0x445, line);
        } else if (r.encounter != 2) {
            screen.text(w.field2C, 0, line);
        }
        send(320);
        return true;
    }
    // The names of all six.
    case 0x020A3F18: {
        constexpr uint16_t rows[] = {800, 806, 812, 774, 780, 768};
        for (uint8_t i = 0; i < 6; ++i)
            if (w.row == rows[i]) slot = i;
        strip(192, 0x020B2AD4);
        w.bytes40[1] = uint8_t(slot % 3);
        const auto kind = result::member(r, slot).kind;
        const Text line{2, 6};
        if (kind == Member::player) screen.message(w.field2C, 0x44B, line);
        else if (kind == Member::spectrobe) screen.text(w.field2C, r.records[slot == 1 ? 0 : 1] + 32, line);
        else if (kind == Member::krawl) screen.text(w.field2C, r.opponents[slot - 3] + 24, line);
        send(192);
        return true;
    }
    // The numbers of the partners.
    case 0x020A4F28: {
        w.field2C = screen.buffer(6, 0x020B2B28);
        slot = uint8_t(r.placing);
        const auto& p = r.partners[slot];
        w.update = p.present ? 0x020A4F04 : result::idle;
        if (p.present) result::number(w, 0x3261, p.level, screen);
        else screens::showTiles(w, std::array<uint16_t, 3>{}, screen);
        return true;
    }
    case 0x020A4F04: result::number(w, 0x3261, r.partners[slot].level, screen); return true;
    case 0x020A504C: counter(BattleResult::defense, 0x020B2B3C, 0x020A4FDC); return true;
    case 0x020A4FDC: count(BattleResult::defense); return true;
    case 0x020A5174: counter(BattleResult::attack, 0x020B2B50, 0x020A5104); return true;
    case 0x020A5104: count(BattleResult::attack); return true;
    case 0x020A528C: counter(BattleResult::health, 0x020B2B64, 0x020A522C); return true;
    case 0x020A522C: count(BattleResult::health); return true;
    // The money counts up by one until a tap.
    case 0x020A4CE4:
        w.field2C = screen.buffer(14, 0x020B2B14);
        result::moneyTiles(w, r.money, screen);
        return true;
    case 0x020A4C68:
        if (r.money == r.moneyReached || r.money >= int32_t(BattleResult::maximumMoney)) return true;
        if (r.flags & 16) {
            r.flags = int16_t(r.flags & ~16);
            r.money = r.moneyReached;
        } else {
            screen.sound(2, 10);
            ++r.money;
        }
        result::moneyTiles(w, r.money, screen);
        return true;
    // The messages: the layers of a course, the item, the money and the question.
    case 0x020A5358: {
        w.size = 0;
        w.field2C = screen.buffer(6144, 0x020B2B78);
        screen.font(2), screen.ink(0, 2);
        const uint16_t number[] = {uint16_t(r.layers >= 10 ? r.layers / 10 + 16 : 0), uint16_t(r.layers % 10 + 16), 0xFFFF};
        screen.insertNumber(number, 3);
        screen.message(w.field2C, 0x401, {0, 32, 6, 24, 4});
        screen.message(w.field2C, 0x402, {0, 32, 6, 52, 32});
        screen.message(w.field2C, 0x403, {0, 32, 6, 124, 32});
        screen.queue(w.field2C, w.target, 6144);
        return true;
    }
    case 0x020A553C:
        w.size = 0;
        w.field2C = screen.buffer(4096, 0x020B2B90);
        screen.font(2), screen.ink(0, 2);
        if (r.item) {
            screen.insertItem(uint16_t(r.item), 24);
            screen.message(w.field2C, 0x400, {0, 32, 6});
        }
        screen.queue(w.field2C, w.target, 4096);
        screen.sound(0, 48);
        return true;
    case 0x020A5648: {
        w.size = 0;
        w.field2C = screen.buffer(4096, 0x020B2BA4);
        screen.font(2), screen.ink(0, 2);
        std::array<uint16_t, 5> text{};
        unsigned length = 0;
        const auto number = screens::digits<4>(uint32_t(r.reward));
        for (auto digit : number)
            if (digit != result::blank) text[length++] = uint16_t(digit + 16);
        text[length++] = 0xFFFF;
        screen.insertNumber(text.data(), length);
        screen.message(w.field2C, 0x3FF, {0, 32, 6});
        screen.queue(w.field2C, w.target, 4096);
        return true;
    }
    case 0x020A58B0:
        w.size = 0;
        w.field2C = screen.buffer(4096, 0x020B2BB8);
        screen.font(2), screen.ink(0, 2);
        screen.message(w.field2C, 0x3FE, {0, 32, 6});
        screen.queue(w.field2C, w.target, 4096);
        return true;
    // The species and the name of each partner.
    case 0x020A5984: case 0x020A5A6C: {
        const bool species = callback == 0x020A5984;
        slot = uint8_t(r.placing);
        strip(species ? 256 : 192, species ? 0x020B2BCC : 0x020B2BDC);
        if (r.partners[slot].present)
            screen.text(w.field2C, species ? r.species[slot] + 2 : r.records[slot] + 32, {2, species ? 8u : 6u});
        send(species ? 256 : 192);
        return true;
    }
    default: return false;
    }
}

} // namespace spectrobes::battle
