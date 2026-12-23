#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "../graphics/sprite_list.hpp"
#include "../graphics/tile_list.hpp"

// The status display of a battle (Seq_Battle, overlay 4, 020987D8 to 0209A768): for each of the six fighters an icon, its
// name, a bar and the number of its health, for each side the leader's name, the elements of the equipment and the
// reserve, and between them the clock.
namespace spectrobes::battle {

struct StatusDisplay {
    using Tiles = sprites::TileRect;
    using Name = sprites::Window;

    // Places 0 to 2 are the player's side, 3 to 5 the other.
    struct Fighter {
        enum Kind : uint16_t { none, player, spectrobe, enemy };
        uint16_t kind = none, number = 0;  // +0x58 and +0x5A
        uint16_t most = 0;                 // +0x5E
        int16_t health = 0;                // +0x64
    };
    struct Reserve { uint16_t kind = 0, health = 0; };  // +44 and +48 of the records 3 to 6 of a side, 112 bytes each
    struct Side {
        std::array<int8_t, 4> elements{};               // +0x314 of the side's 888 bytes
        std::array<Reserve, 4> reserve{};
    };
    enum Mode : uint16_t { field, course, linked };
    uint16_t mode = field;                 // save+0x10AA
    uint16_t encounter = 0;                // save+0x10B2
    std::array<uint8_t, 3> clock{};        // save+0x10D1: hundredths, seconds and minutes
    std::array<Side, 2> sides{};           // The player's first
    int8_t layer = 0;                      // save+0x1B71, on a course
    // A linked battle
    uint16_t station = 0;                  // save+0x164A
    std::array<int8_t, 2> wins{};          // save+0x167B
    bool unlimited = false;                // The time chosen at save+0x1679 is 99 (02012064).
    int8_t round = 0;                      // save+0x167D

    enum What : uint32_t {
        icon = 0x020E732C, name = 0x020E7398, leader = 0x020E73BC, count = 0x020E72D8, blanks = 0x020E72E4, number = 0x020E72F0,
        mark = 0x020E72FC, bar = 0x020E7314, equipment = 0x020E7320, title = 0x020E7338, victories = 0x020E735C, corner = 0x020E7368,
        time = 0x020E7374, frame = 0x020E738C, reserves = 0x020E73A4
    };
    struct Placement {
        What what;
        uint8_t layer, x;
        uint16_t y;  // Names and icons have the row of their tiles here.
        int8_t place;
    };
    static constexpr int8_t clockData = -1, noData = -2;
    // 020987D8, in this order. It first selects font 2 and loads the palette (02022638(0, 0, 4, 2, 9)).
    static constexpr std::array<Placement, 46> layout{{{count, 18, 24, 17, 0}, {title, 19, 22, 17, 0}, {reserves, 18, 1, 5, 3}, {reserves, 18, 27, 17, 0},
        {victories, 18, 3, 7, 3}, {victories, 18, 25, 15, 0}, {blanks, 19, 0, 7, 3}, {blanks, 19, 22, 15, 0}, {equipment, 19, 1, 1, 3}, {equipment, 19, 23, 19, 0},
        {icon, 8, 0, 688, 3}, {icon, 8, 0, 752, 4}, {icon, 8, 0, 736, 5}, {icon, 8, 0, 672, 0}, {icon, 8, 0, 704, 1}, {icon, 8, 0, 720, 2},
        {name, 8, 0, 608, 3}, {name, 8, 0, 620, 4}, {name, 8, 0, 614, 5}, {name, 8, 0, 640, 0}, {name, 8, 0, 646, 1}, {name, 8, 0, 652, 2},
        {leader, 8, 0, 626, 3}, {leader, 8, 0, 658, 0},
        {number, 18, 20, 7, 3}, {bar, 18, 19, 8, 3}, {number, 18, 27, 7, 4}, {bar, 18, 26, 8, 4}, {number, 18, 13, 7, 5}, {bar, 18, 12, 8, 5},
        {number, 18, 10, 16, 0}, {bar, 18, 9, 15, 0}, {number, 18, 3, 16, 1}, {bar, 18, 2, 15, 1}, {number, 18, 17, 16, 2}, {bar, 18, 16, 15, 2},
        {time, 18, 12, 11, clockData}, {frame, 19, 11, 11, clockData},
        {mark, 18, 19, 2, 3}, {mark, 18, 26, 2, 4}, {mark, 18, 12, 2, 5}, {mark, 18, 9, 18, 0}, {mark, 18, 2, 18, 1}, {mark, 18, 16, 18, 2},
        {corner, 18, 16, 3, noData}, {corner, 18, 23, 3, noData}}};
    // The last two of the layout
    static constexpr std::array<Placement, 2> lastCorners{{{corner, 18, 6, 19, noData}, {corner, 18, 13, 19, noData}}};

    static constexpr uint32_t still = 0x0201C32C;  // The update of a rectangle that does not change any more
    static constexpr uint32_t bars = 0x020E74D8;   // 32 pointers to tiles, from empty to full
    static constexpr std::array<uint16_t, 11> smallDigits{0x31AA, 0x31AB, 0x31AC, 0x31AD, 0x31AE, 0x31AF, 0x31B0, 0x31B1, 0x31B2, 0x31B3, 0};
    static constexpr uint16_t countDigits = 0x31C6;
    static constexpr std::array<uint16_t, 10> clockTop{0x31D0, 0x31D1, 0x31D2, 0x31D3, 0x3210, 0x3211, 0x3212, 0x3213, 0x3214, 0x3215};
    static constexpr uint16_t below = 0x20;        // The lower half of a digit of the clock
    static constexpr uint16_t colon = 0x3216, win = 0x727C;
    static constexpr std::array<std::array<uint16_t, 2>, 3> reserveTiles{{{0x1000, 0x1000}, {0x327E, 0x329E}, {0x327F, 0x329F}}};
    // The upper and the lower four tiles for the values -2 to 2
    static constexpr std::array<std::array<uint16_t, 8>, 5> elementTiles{{
        {0x41A5, 0x45A5, 0x41A8, 0x45A8, 0x49A9, 0x4DA9, 0x49A7, 0x4DA7}, {0x41A5, 0x45A5, 0x41A8, 0x45A8, 0x49A9, 0x4DA9, 0x49A6, 0x4DA6},
        {0x41A5, 0x45A5, 0x41A8, 0x45A8, 0x49A8, 0x4DA8, 0x49A5, 0x4DA5}, {0x41A6, 0x45A6, 0x41A9, 0x45A9, 0x49A8, 0x4DA8, 0x49A5, 0x4DA5},
        {0x41A7, 0x45A7, 0x41A9, 0x45A9, 0x49A8, 0x4DA8, 0x49A5, 0x4DA5}}};
    // Where the icons are in the map (020E7308), by the row of their tiles
    static constexpr std::array<std::array<uint8_t, 2>, 6> iconPlaces{{{9, 18}, {19, 2}, {2, 18}, {16, 18}, {12, 2}, {26, 2}}};
    static constexpr int someone = 0x445, playerName = 0x44B;
    static constexpr uint16_t firstBoss = 33;      // From this encounter on, the leader of the enemies has a name.
    static constexpr uint32_t aliveScript = 0x020C0EC8, fallenScript = 0x020C0F5C, noClockScript = 0x020C0E88, noNumberScript = 0x020C0E78, noBarScript = 0x020C0DE8;

    // 0209A690 on the map of the lower screen's layer 2: other palettes for a rectangle
    static void recolor(uint16_t* map, unsigned x, unsigned y, unsigned width, unsigned height, unsigned palette) {
        for (unsigned column = 0; column < width; ++column)
            for (unsigned row = 0; row < height; ++row) {
                uint16_t& tile = map[x + column + 32 * (y + row)];
                tile = uint16_t((tile & 0xFFF) | palette << 12);
            }
    }
    // 0209A410
    static unsigned enemyPalette(unsigned place) { return place == 1 ? 13 : place == 4 ? 15 : 14; }

    // The callbacks of the rectangles, by address. `who` is the fighter that the rectangle belongs to. The host has
    //   buffer(bytes, tag), zeroed, and put(buffer, index, tile), and barTiles(index), a pointer of the table `bars`.
    template<class Host> bool run(uint32_t callback, Tiles& t, const Fighter* who, Host& host) const {
        const auto make = [&](unsigned bytes, uint32_t tag) { t.field2C = host.buffer(bytes, tag); };
        const auto shown = [&] { return uint16_t(t.work[10] | t.work[11] << 8); };                   // +0x3E
        const auto show = [&](uint16_t v) { t.work[10] = uint8_t(v), t.work[11] = uint8_t(v >> 8); };
        const auto start = [&](uint16_t v) { t.work[8] = uint8_t(v), t.work[9] = uint8_t(v >> 8), show(v); };
        const auto stop = [&](uint32_t script) { t.update = still, t.script = script; };
        switch (callback) {
        case 0x0209A4F0:  // Which layer or round it is
            make(4, 0x020E764C);
            if (mode == course) twoDigits(t, int8_t(layer + 1), host);
            else if (mode == linked) twoDigits(t, int8_t(round + 1), host);
            else fill(t, 2, host);
            return true;
        case 0x02098FA8:  // Tiles over the title, except on a course and in a linked battle
            if (uint16_t(mode - 1) <= 1) t.field2C = 0;
            else make(8, 0x020E75B0), fill(t, 4, host);
            return true;
        case 0x02099074:  // Tiles over the places for victories
            if (mode == linked) t.field2C = 0;
            else make(12, 0x020E75C0), fill(t, 6, host);
            return true;
        case 0x0209912C: {
            make(24, 0x020E75D0);
            const bool own = t.y == 15;
            const int won = mode == linked ? std::min<int>(wins[(station == 1) == own ? 0 : 1], 6) : 0;
            for (int i = 0; i < won; ++i) host.put(t.field2C, i, win), host.put(t.field2C, i + 6, win + below);
            t.source = t.field2C;
            return true;
        }
        case 0x02099250:  // Tiles over the clock's frame
            make(40, 0x020E75E0);
            if (!hasClock()) fill(t, 20, host);
            return true;
        case 0x0209933C:
            make(32, 0x020E75F0);
            if (hasClock()) {
                drawClock(t, host);
                t.update = 0x02099328;
            } else {
                fill(t, 16, host);
                stop(noClockScript), t.wait = 1;
            }
            return true;
        case 0x02099328: drawClock(t, host); return true;
        case 0x02099578: {
            make(64, 0x020E75FC);
            const Side* side = t.x == 23 ? &sides[0] : mode == linked ? &sides[1] : nullptr;
            for (unsigned i = 0; i < 4; ++i) {
                const int value = side ? side->elements[i] : 0;
                const auto& tiles = elementTiles[value >= -2 && value <= 2 ? value + 2 : 2];
                for (unsigned j = 0; j < 8; ++j) host.put(t.field2C, 2 * i + 8 * (j / 2) + j % 2, tiles[j]);
            }
            t.source = t.field2C;
            return true;
        }
        case 0x02099884: {
            make(16, 0x020E760C);
            const Side* side = t.x == 27 ? &sides[0] : mode == linked ? &sides[1] : nullptr;
            for (unsigned i = 0; i < 4; ++i) {
                const Reserve r = side ? side->reserve[i] : Reserve{};
                const auto& tiles = reserveTiles[r.kind != Fighter::spectrobe ? 0 : r.health ? 1 : 2];
                host.put(t.field2C, i, tiles[0]), host.put(t.field2C, i + 4, tiles[1]);
            }
            t.source = t.field2C;
            return true;
        }
        case 0x02099A44:  // The corners: which of two pictures
            t.work[13] = t.x != (t.y == 3 ? 16 : 6);
            t.work[12] = 0;
            return true;
        case 0x02099ACC:
            make(6, 0x020E761C);
            start(0);
            if (who->kind) {
                start(uint16_t(who->health));
                threeDigits(t, who->health, host);
            } else {
                fill(t, 3, host);
                stop(noNumberScript);
            }
            return true;
        case 0x02099A90:
            show(toward(shown(), who->health));
            threeDigits(t, int16_t(shown()), host);
            return true;
        case 0x02099CD0:
            start(who ? uint16_t(who->health) : 0);
            if (who) {
                drawBar(t, uint16_t(who->health), who->most, host);
            } else {
                drawBar(t, 0, 0, host);
                stop(noBarScript);
            }
            return true;
        case 0x02099C88:
            show(toward(shown(), who->health));
            drawBar(t, shown(), who->most, host);
            return true;
        case 0x0209A490:  // The mark over an icon
            t.work[12] = 0;
            t.update = who->kind ? 0x0209A42C : still;
            t.script = aliveScript, t.wait = 1;
            return true;
        case 0x0209A42C: {
            const bool fallen = who->health <= 0;
            if (t.work[12] == (fallen ? 0 : 1)) t.script = fallen ? fallenScript : aliveScript, t.wait = 1, t.work[12] = fallen;
            return true;
        }
        case 0x0209A4EC: case 0x02098FA4: case 0x02099070: case 0x02099128: case 0x0209924C: case 0x02099574: case 0x02099880: case 0x02099A40:
            return true;
        default: return false;
        }
    }

    // The names and icons, which go to the tiles. The host also has ink(color), text(buffer, columns), nothing,
    // message(buffer, number, columns), nameOf(buffer, columns, fighter's kind), station(buffer, columns, 0 or 1),
    // copy(buffer, target, bytes), species(number, layer, row), enemy(number, layer, row), element(number), the
    // species' lowest three bits at +78, enemyColors(number, palette), clear(layer, row) and map(), of 0203B904.
    template<class Host> bool run(uint32_t callback, Name& w, const Fighter* who, Host& host) const {
        switch (callback) {
        case 0x02099D98: {
            const bool own = w.row == 658;
            w.bytes40[0] = !own;
            host.ink(own ? 4 : 3);
            w.size = 0;
            w.field2C = host.buffer(320, 0x020E762C);
            if (mode == linked) host.station(w.field2C, 10, (station == 1) == own ? 0 : 1);
            else if (own || mode > linked) host.nothing(w.field2C, 10);
            else if (mode == field && encounter >= firstBoss) host.nameOf(w.field2C, 10, Fighter::none);
            else host.message(w.field2C, someone, 10);
            host.copy(w.field2C, w.target, 320);
            return true;
        }
        case 0x0209A134:
            w.field2C = host.buffer(192, 0x020E763C);
            w.size = 0;
            host.ink(2);
            if (who->kind == Fighter::player) host.message(w.field2C, playerName, 6);
            else if (who->kind == Fighter::spectrobe || who->kind == Fighter::enemy) host.nameOf(w.field2C, 6, who->kind);
            host.copy(w.field2C, w.target, 192);
            return true;
        case 0x0209A294: {
            const unsigned place = (w.row - 672) / 16;
            if (who->kind == Fighter::spectrobe || who->kind == Fighter::enemy) {
                const bool enemy = who->kind == Fighter::enemy;
                const unsigned palette = enemy ? enemyPalette(place) : host.element(who->number) + 8;
                if (enemy) host.enemy(who->number, w.layer, w.row), host.enemyColors(who->number, palette);
                else host.species(who->number, w.layer, w.row);
                recolor(host.map(), iconPlaces[place][0], iconPlaces[place][1], 4, 4, palette);
            } else if (who->kind != Fighter::player) {
                host.clear(w.layer, w.row);
            }
            w.size = 0;
            return true;
        }
        case 0x0209A130: case 0x02099D94: case 0x0209A290: return true;
        default: return false;
        }
    }

    // The clock runs on a course and in a linked battle with a time limit.
    bool hasClock() const { return mode == course || (mode == linked && !unlimited); }
    // Half of what is left in each frame, rounded down; then the last step.
    static uint16_t toward(uint16_t shown, int16_t health) {
        const int16_t step = int16_t((health - int(shown)) >> 1);
        return uint16_t(step ? shown + step : health);
    }

private:
    template<class Host> static void fill(Tiles& t, unsigned count, Host& host) {
        for (unsigned i = 0; i < count; ++i) host.put(t.field2C, i, 0);
        t.source = t.field2C;
    }
    template<class Host> static void threeDigits(Tiles& t, int value, Host& host) {  // 02099B9C
        value = std::clamp(value, 0, 999);
        int hundreds = value / 100, tens = value / 10 % 10;
        if (!hundreds) {
            hundreds = 10;
            if (!tens) tens = 10;
        }
        host.put(t.field2C, 0, smallDigits[hundreds]), host.put(t.field2C, 1, smallDigits[tens]), host.put(t.field2C, 2, smallDigits[value % 10]);
        t.source = t.field2C;
    }
    template<class Host> static void twoDigits(Tiles& t, int value, Host& host) {  // 0209A610
        value = std::min(value, 99);
        host.put(t.field2C, 0, uint16_t(countDigits + value / 10)), host.put(t.field2C, 1, uint16_t(countDigits + value % 10));
        t.source = t.field2C;
    }
    template<class Host> static void drawBar(Tiles& t, unsigned value, unsigned most, Host& host) {  // 02099D3C
        value = std::min(value, 999u);
        t.source = host.barTiles(!value || !most ? 0 : value * 31 / most);
    }
    template<class Host> void drawClock(Tiles& t, Host& host) const {  // 02099478
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned value = std::min<unsigned>(clock[2 - i], 99);
            const unsigned digits[]{value / 10, value % 10};
            for (unsigned j = 0; j < 2; ++j) {
                host.put(t.field2C, 3 * i + j, clockTop[digits[j]]);
                host.put(t.field2C, 3 * i + j + 8, uint16_t(clockTop[digits[j]] + below));
            }
        }
        for (unsigned column : {2, 5}) host.put(t.field2C, column, colon), host.put(t.field2C, column + 8, colon + below);
        t.source = t.field2C;
    }
};

} // namespace spectrobes::battle
