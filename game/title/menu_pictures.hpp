// The sprites over the title's menu (ASUE, overlay 6, 020A10A8 to 020A1CD4 and 020A2388 to 020A2424): two arrows,
// a label for each model, three icons that come one after the other and the five letters of the intro.
#pragma once

#include <array>
#include <cstdint>
#include <functional>

#include "../graphics/sprite_list.hpp"

namespace spectrobes::title {

struct MenuPictures {
    using Sprite = sprites::Sprite;
    enum class Stage : uint8_t { load, arrive, wait, intro, clear, turn, reset, dim, release };  // 020D8D8C
    enum IconStep : uint8_t { appear, rest, leave, off };                                        // 020D8B98

    static constexpr int32_t away = 256 << 16, row = 182 << 16;
    static constexpr int labelSpacing = 228;

    struct Place {
        int16_t x, y;
    };
    static constexpr uint32_t
        labelScripts[3][3] = {{0x020CC178, 0x020CC378, 0x020CC198}, {0x020CC1A8, 0x020CC1C8, 0x020CC358},
                              {0x020CC1C8, 0x020CC1C8, 0x020CC1C8}},
        appearing[3][3] = {{0x020CDA74, 0x020CCA20, 0x020CDD48}, {0x020CDA74, 0x020CD4DC, 0x020CDD48},
                           {0x020CDDB4, 0x020CCA20, 0x020CD4DC}},
        resting[3][3] = {{0x020CDAC0, 0x020CC158, 0x020CCE04}, {0x020CDAC0, 0x020CC168, 0x020CCE04},
                         {0x020CD9E4, 0x020CC158, 0x020CC168}},
        leaving[3][3] = {{0x020CD4B0, 0x020CD458, 0x020CD42C}, {0x020CD4B0, 0x020CD508, 0x020CD42C},
                         {0x020CD484, 0x020CD458, 0x020CD508}};
    static constexpr Place iconPlaces[3][3] = {{{30, 138}, {220, 130}, {192, 120}}, {{212, 145}, {40, 115}, {40, 155}},
                                               {{40, 138}, {220, 130}, {68, 148}}};
    static constexpr uint8_t swayFrames[8] = {6, 3, 2, 1, 1, 2, 3, 3};

    // What the pictures read of the menu
    struct Menu {
        uint8_t page = 0;     // +0x1E14
        int count = 0;        // +0x1E1C
        uint8_t turning = 0;  // +0x1C86
        int16_t speed = 0, direction = 0;     // +0x1C60, +0x1C68
        std::array<int16_t, 3> indices{};     // the models' places in the ring
        bool cursor = false;  // 020E0AD0 is 2: the continued game
    };

    std::array<Sprite*, 2> arrows{};   // +0
    int8_t direction = 0, sway = 0;    // +8, +9
    uint16_t frames = 0;               // +10
    int32_t offset = 0;                // +12
    std::array<int32_t, 2> homes{};    // +16, +24
    std::array<Sprite*, 3> labels{};   // +0x20
    std::array<Sprite*, 3> icons{};    // +0x64
    std::array<uint8_t, 3> phases{};   // +0x70
    uint8_t moving = 0;                // +0x73
    std::array<uint8_t, 3> steps{};    // +0x74
    uint8_t current = 0;               // +0x77
    uint32_t visible = 0;              // +0x78
    uint8_t page = 0, shown = 0, clock = 0;  // +0x7C to +0x7E: whose icons come, whose leave
    Stage stage = Stage::load;         // +0xA0
    Sprite* cursor = nullptr;          // +0xA4
    std::array<Sprite*, 2> map{};      // +0x80
    std::array<Sprite*, 5> letters{};  // -0x28

    // 020A10A8. `other` runs the stages that load, play the intro and free. Returns true when the page is ready.
    bool frame(const Menu& menu, const std::function<void(Stage)>& other) {
        if (icons[0] && !visible)
            for (auto* s : icons) hide(*s);
        if (map[0] && menu.page == 2)
            for (auto* s : map) hide(*s);
        ++clock;
        bool still = true;
        for (current = 0; current < 3; ++current) {
            const unsigned i = current;
            if (steps[i] == appear) iconAppears(i);
            else if (steps[i] == leave) iconLeaves(i);
            still &= steps[i] == rest;
        }
        current = 2;
        if (menu.page == 2) hideLetters();
        moving = still;
        bool settled = false;
        switch (stage) {
        case Stage::arrive: arrive(menu), settled = true; break;
        case Stage::wait: break;
        case Stage::clear: clear(); break;
        case Stage::turn: turn(menu); break;
        case Stage::reset: resetLabels(menu); break;
        case Stage::dim: dim(menu); break;
        default: other(stage);
        }
        swayArrows(menu);
        return settled;
    }

    // 020A12FC. One icon starts five frames after the one before it.
    void iconAppears(unsigned i) {
        auto& s = *icons[i];
        const unsigned kind = page;
        if (!phases[i]) {
            play(s, appearing[kind][i]);
            s.x = iconPlaces[kind][i].x * 65536, s.y = iconPlaces[kind][i].y * 65536;
            phases[i] = 1;
            shown = page;
        }
        if (phases[i] == 1 && clock > 5) {
            if (i + 1 < 3) steps[i + 1] = appear;
            phases[i] = 2;
            clock = 0;
        }
        if (s.wait < 19) return;
        play(s, resting[kind][i]);
        steps[i] = rest;
        phases[i] = 0;
    }
    // 020A1260
    void iconLeaves(unsigned i) {
        auto& s = *icons[i];
        if (!phases[i]) play(s, leaving[shown][i]), phases[i] = 1;
        if (s.wait < 19) return;
        s.y = away;
        steps[i] = rest;
        phases[i] = 0;
    }

    // 020A1420. The labels stand where the models' places in the ring say.
    void placeLabels(const Menu& menu) {
        for (int i = 0; i < 3 && i < menu.count; ++i) labels[i]->x = ((menu.indices[i] + 1) * labelSpacing - 100) * 65536;
        const bool on = menu.page == 1 && menu.cursor;
        cursor->x = on ? 155 << 16 : away, cursor->y = on ? 138 << 16 : away;
    }
    // 020A14E0
    void resetLabels(const Menu& menu) {
        for (int i = 0; i < 3 && i < menu.count; ++i) {
            play(*labels[i], labelScripts[menu.page][i]);
            labels[i]->x = (128 + labelSpacing * i) << 16, labels[i]->y = away;
        }
        if (menu.page == 2) moveOn = true;
        stage = Stage::arrive;
    }
    bool moveOn = false;  // +0x1E10 of the menu becomes 1

    // 020A158C. The labels go by with the ring and come back in on the other side.
    void turn(const Menu& menu) {
        for (auto* s : arrows) hide(*s);
        if (menu.turning == 1) {
            const int half = menu.count >> 1, width = labelSpacing * menu.count;
            const int left = -(half - 1) * 128 - half * 100, right = half * 128 + 128 + half * 100;
            for (int i = 0; i < menu.count; ++i) {
                auto& x = labels[i]->x;
                x += labelSpacing / uint16_t(65536 / menu.count / 1820) * menu.direction * menu.speed * 65536;
                if (x <= left * 65536) x += width * 65536;
                else if (x >= right * 65536) x -= width * 65536;
            }
        }
        cursor->x = cursor->y = away;
    }
    // 020A16EC
    void clear() {
        for (auto* s : labels)
            if (s) s->y = away;
    }
    // 020A17EC. The menu then goes to its second step.
    void arrive(const Menu& menu) {
        for (int i = 0; i < menu.count; ++i)
            if (labels[i]) labels[i]->y = row;
        if (menu.count > 1 || menu.page != 2)
            for (auto* s : arrows) s->y = menu.count > 1 ? row : away;
        if (menu.page != 2) visible = 1;
        steps.fill(off), phases.fill(0);
        steps[0] = appear;
        current = 0;
        stage = Stage::dim;
    }
    // 020A1214
    void dim(const Menu& menu) {
        if (menu.page != 2) return;
        for (auto* s : labels)
            if (s) hide(*s);
    }
    // 020A1BF4. The arrows sway by two pixels a step, slower at the ends.
    void swayArrows(const Menu& menu) {
        if (++frames > swayFrames[sway]) {
            if (sway == 0) direction = 1;
            if (sway == 7) direction = -1;
            offset += direction * (2 << 16);
            sway = int8_t(sway + direction);
            frames = 0;
        }
        if (!arrows[0]) return;
        const int32_t apart = menu.page == 2 ? 16 << 16 : 0;
        arrows[0]->x = homes[0] + offset + apart;
        arrows[1]->x = homes[1] - offset - apart;
    }

    // The microphone's page has the arrows the other way around (the end of 0209B78C and 0209C504).
    void turnArrows(bool swapped) {
        for (int i = 0; i < 2; ++i) play(*arrows[i], (i == 1) == swapped ? 0x020CDE90 : 0x020CDF08);
    }

    // 020A2388, 020A23B4 and 020A23E4
    void hideLetters() {
        for (auto* s : letters)
            if (s) hide(*s);
    }
    void removeLetters() {
        for (auto*& s : letters) s->flags |= 2, s = nullptr;
    }
    void landLetters() {
        for (int i = 0; i < 5; ++i) letters[i]->x = (95 + 16 * i) << 16, letters[i]->y = 72 << 16;
    }

private:
    static void hide(Sprite& s) { s.flags |= 1; }
    static void play(Sprite& s, uint32_t script) { s.script = script, s.wait = 1; }
};

} // namespace spectrobes::title
