// What the credits (`Seq_Staff`, ASUE, overlay 6) show around the flights: the sprites of the names and of the last pictures
// (020C2A80, 020C3598, 020C376C, 020C38D4), and the pictures behind them (the task at 020C39B4 with its table 020DB080).
// The names themselves are in staff_roll.hpp, the flights in credits_flight.hpp.
#pragma once

#include <array>
#include <cstdint>

#include "../graphics/sprite_list.hpp"

namespace spectrobes::credits {

// The sprite list leaves out a sprite with this flag for a frame and clears it.
constexpr uint8_t skipped = 1, removed = 2;
inline void mark(sprites::Sprite* s, uint8_t flag) { s->flags |= flag; }

// The view's +0x14C: which sprites and pictures are not on the screens
struct ViewFlags {
    static constexpr uint32_t pageA = 1, names = 4, noLogo = 8, noStory = 16;
};

// A line of the names: a label and the two halves of its text (36 bytes).
struct NameRow {
    static constexpr uint32_t moved = 1, settled = 2, left = 4;
    sprites::Sprite* label = nullptr;
    std::array<sprites::Sprite*, 2> halves{};
    int32_t x = 0, y = 0;    // +0xC, +0x10, in pixels
    uint32_t flags = 0;      // +0x14
    uint32_t present = 0;    // +0x1C, bit 0

    void markAll(uint8_t flag) {
        mark(label, flag);
        for (auto* half : halves) mark(half, flag);
    }
    // 020C3598, for one line. A line that moved takes its sprites along.
    void place() {
        if (!(present & 1)) return;
        if (flags & moved) {
            for (auto* half : halves) {
                half->x = label->x = int32_t(uint32_t(x) << 16), half->y = label->y = int32_t(uint32_t(y) << 16);
                mark(half, skipped);
            }
            flags ^= moved;
        }
        if (flags & settled)
            for (auto* half : halves) mark(half, skipped);
        if (flags & left) mark(label, skipped);
    }
};

struct NameSprites {
    static constexpr int idle = 9;
    std::array<NameRow, 10> rows;    // +0x2C
    NameRow title, second;           // +0x194, +0x1B8. `second` is on the other page and never moves here.
    std::array<sprites::Sprite*, 5> marks{};   // +0xC
    bool hasMarks = false;                     // +0x20
    sprites::Sprite* sign = nullptr;           // +0x24
    bool hasSign = false;                      // +0x28
    // +0x1DC: the logo and what stands around it, loaded for the end
    struct Ending {
        sprites::Sprite *logo = nullptr, *story = nullptr, *frame = nullptr;   // +0, +4, +8
        std::array<sprites::Sprite*, 5> marks{};                              // +0xC
        sprites::Sprite *left = nullptr, *front = nullptr;                    // +0x20, +0x24
    } ending;
    uint8_t mode = idle;             // +0x208

    // 020C3598
    void place() {
        for (auto& row : rows) {
            if (!(row.present & 1)) break;   // The original does not move on from a missing line, so the ones after it stay.
            row.place();
        }
        title.place();
    }
    // 020C2CEC. All lines go. Returns whether the tiles of their texts (+4) are to be freed.
    void clear() {
        place();
        title.markAll(removed), title.present &= ~1u;
        for (auto& row : rows) row.markAll(removed), row.present &= ~1u;
        mode = idle;
    }
    // 020C2A80, before the mode's own step: leaves out what does not belong to the page in view.
    void select(uint32_t view) {
        if (view & ViewFlags::names) selectNames(view);
        else selectEnding(view);
    }

private:
    // 020C376C
    void selectNames(uint32_t view) {
        if (view & ViewFlags::pageA) {
            for (auto& row : rows)
                if (row.present & 1) row.markAll(skipped);
            if (second.present & 1) second.markAll(skipped);
            return;
        }
        if (title.present & 1) title.markAll(skipped);
        if (hasMarks)
            for (auto* s : marks) mark(s, skipped);
        if (hasSign) mark(sign, skipped);
    }
    // 020C38D4
    void selectEnding(uint32_t view) {
        if (!ending.logo) return;
        if (!(view & ViewFlags::noLogo)) {
            for (auto* s : {ending.logo, ending.frame, ending.left, ending.front}) mark(s, skipped);
            for (auto* s : ending.marks) mark(s, skipped);
        }
        if (view & ViewFlags::noStory) {
            mark(ending.left, skipped), mark(ending.story, skipped);
            for (auto* s : ending.marks) mark(s, skipped);
        }
    }
};

// The pictures: two pages of six files. Every frame sends one page to the video memory during the blank.
struct CreditsBackdrop {
    enum Mode : uint8_t { load, fade, loadPages, show, loadStory, wait, next, loadLast, unload, idle };
    enum Step : uint32_t { darken, reveal, change, hide, dark, begin };
    // Palette 0, tiles 5 and 7, maps 15, 16 and 17
    enum Slot { tiles5, map15, map16, palette, tiles7, map17, slots };
    static constexpr std::array<uint8_t, slots> layers{5, 15, 16, 0, 7, 17};
    struct Load {
        Slot slot;
        uint16_t file;
        bool byLanguage;   // from the archive of the language, else from the common one
        bool page;              // on the second page
    };
    static constexpr std::array<Load, 6> firstFiles{{{palette, 0x66E, false, false}, {tiles5, 0x6A1, true, false}, {map15, 0x6A4, true, false}, {map16, 0x6A5, true, false},
                                                      {tiles7, 0x6A0, true, false}, {map17, 0x6A3, true, false}}};                                       // 020C4138
    static constexpr std::array<Load, 6> pageFiles{{{palette, 0x5A8, false, false}, {tiles5, 0x5A6, false, false}, {map15, 0x5AB, false, false},
                                                     {palette, 0x5A9, false, true}, {tiles5, 0x5A7, false, true}, {map15, 0x5AC, false, true}}};  // 020C3C7C
    // 020C3B60. The two pictures of the story go to layers 0, 5 and 15 at once. The second needs a palette of 256 colors.
    struct Story {
        uint16_t palette, tiles, map;
        bool manyColors;
    };
    static constexpr std::array<Story, 2> stories{{{0x55F, 0x55A, 0x564, false}, {0x55C, 0x557, 0x561, true}}};
    static constexpr uint32_t storyTask = 0x020C1DB8, nextTask = 0x020C1C70;
    static constexpr int frame = 167;   // tenths of a millisecond

    std::array<std::array<bool, slots>, 2> loaded{};   // +0, +0x30
    uint16_t color = 0;        // +0x60, the backdrop of a page without a palette
    bool lastTiles = false;    // +0x64
    uint8_t mode = idle;       // +0x6C
    uint8_t story = 0, stories_ = 0;   // +0x6D, +0x6E
    uint32_t step = begin;     // +0x70
    uint8_t shade = 0, shades = 24;    // +0x74, +0x75
    // Shared with the scene and with the screen
    int32_t timer = 0;         // the view's +0x160
    uint8_t scene = 0;         // the view's +0x157
    uint16_t blend = 0, alpha = 0, brightness = 0;   // 02089C60, C62 and C64, written to the registers with the next frame

    // The picture gets darker and the color behind it fades from light grey to black in 24 steps.
    static constexpr uint16_t backdrop(int shade, int shades) {
        const double done = double(shade) / shades, open = (double(shades) - shade) / shades;
        const auto level = uint32_t(28.0 * open + 0.0 * done);
        return uint16_t(level | level << 5 | level << 10);
    }

    // Host: load(Load), free(page, slot), send(page, slot), blank(slot), copyColor(color), firstColor(), lastColor(), pageColor(color), showNames(mode), direct(file, slot), lastTiles(file, layer),
    //       freeLast(), black(), start(task), manyColors()
    template <class Host> void update(uint32_t view, Host& host) {
        switch (mode) {
        case load:
            clear(host);
            for (const auto& f : firstFiles) take(f, host);
            host.firstColor();
            for (bool& there : loaded[1]) there = false;
            step = begin, shade = 0, shades = 24, timer = 0, mode = show;
            break;
        case fade: fadeStep(host), send(view, host); break;
        case loadPages:
            clear(host);
            for (const auto& f : pageFiles) take(f, host);
            story = 0, stories_ = 2, mode = fade;
            break;
        case show: send(view, host); break;
        case loadStory: {
            const Story& s = stories[story];
            if (s.manyColors) host.manyColors();
            host.direct(s.palette, 0), host.direct(s.tiles, 5), host.direct(s.map, 15);
            timer = 0x7BB6, ++story, mode = wait;
            host.start(storyTask);
            break;
        }
        case wait:
            if ((timer -= frame) < 0) mode = next;
            break;
        case next:
            mode = idle;
            if (story >= stories_) scene = 12, host.black();
            host.start(nextTask);
            break;
        case loadLast:
            host.direct(0x612, 2);
            host.lastTiles(0x611, 9), lastTiles = true;
            host.direct(0x627, 19);
            host.lastColor();
            mode = idle;
            break;
        case unload: clear(host), mode = idle; break;
        default: break;
        }
    }

private:
    template <class Host> void take(const Load& f, Host& host) { host.load(f), loaded[f.page][f.slot] = true; }
    template <class Host> void drop(int page, Slot slot, Host& host) {
        if (loaded[page][slot]) host.free(page, slot), loaded[page][slot] = false;
    }
    // 020C42F4
    template <class Host> void clear(Host& host) {
        for (int page = 0; page < 2; ++page)
            for (Slot slot : {palette, tiles5, map15, map16, tiles7, map17}) drop(page, slot, host);
        if (lastTiles) host.freeLast(), lastTiles = false;
    }
    // 020C447C. Maps that a page does not have are blank; its tiles stay as they were.
    template <class Host> void send(uint32_t view, Host& host) {
        const int page = view & ViewFlags::pageA ? 0 : 1;
        for (Slot slot : {palette, tiles5, map15, map16, tiles7, map17}) {
            if (loaded[page][slot]) host.send(page, slot);
            else if (slot == palette) host.copyColor(color);
            else if (layers[slot] >= 15) host.blank(slot);
        }
    }
    // 020C3DAC
    template <class Host> void fadeStep(Host& host) {
        ++timer;
        switch (step) {
        case darken:
            if (timer > 2) {
                ++shade, timer = 0, --alpha, alpha = uint16_t(alpha + 0x100);
                if (alpha > 0xF00) {
                    alpha = 0x1000;
                    drop(0, tiles7, host), drop(0, map17, host);
                }
            }
            color = backdrop(shade, shades);
            host.pageColor(color);
            if (!color) step = dark, timer = 0, blend = 0xD6, brightness = 0;
            break;
        case reveal:
            ++timer;
            if (timer > 2) {
                if (++brightness >= 16) brightness = 16, step = change;
                timer = 0;
            }
            break;
        case change: mode = loadPages, host.showNames(2), step = hide; break;
        case hide:
            ++timer;
            if (timer > 2) {
                if (!--brightness) blend = 0x16, mode = show, scene = 4;
                timer = 0;
            }
            break;
        case dark:
            if ((timer += frame) >= 30000) timer = 0, step = reveal, mode = show, scene = 2;
            break;
        case begin:
            if ((timer += frame) >= 20000) timer = 0, step = darken, blend = 0x2648, alpha = 16;
            break;
        default: break;
        }
    }
};

} // namespace spectrobes::credits
