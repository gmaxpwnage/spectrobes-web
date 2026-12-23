// The pictures of the picture book's viewer (Seq_Pict_view_spe, overlay 3): the sprites of both screens with their
// callbacks (020AB24C to 020AC6A0) and the texts (020A92D0, 020A9118 and what 020A8994 draws again). What the buttons do
// is in picture_viewer.hpp.
#pragma once

#include <vector>

#include "picture_viewer.hpp"
#include "../graphics/sprite_list.hpp"

namespace spectrobes {

struct ViewerPictures {
    using Sprite = sprites::Sprite;
    static constexpr uint32_t idle = 0x0206EDF4;
    struct Record {
        bool lower;
        int16_t x, y;
        uint32_t look;
        uint16_t placing = 0;  // what the setup finds at the start of the scene's data
    };
    // 020A9840. `nature` is that of the first form, from 1.
    static std::vector<Record> family(unsigned family, unsigned form, unsigned nature) {
        const bool whole = family < FamilyViewer::lastFamily;  // the last one has no parts and no names for its colors
        const auto at = uint16_t(form);
        std::vector<Record> all{{false, 16, 8, frame, 0}, {false, 8, 154, frame, 1}, {false, 202, 138, frame, 2}, {false, 184, 160, frame, 3},
                                {false, 208, 4, 0x020B24EC, 3}, {true, 12, 72, 0x020B25DC, uint16_t(nature)}};
        for (uint16_t i = 0; i < 3; ++i) {
            all.push_back({true, int16_t(24 + 72 * i), 96, 0x020B2594, i});
            all.push_back({true, int16_t(32 + 72 * i), 100, whole ? 0x020B25C4u : 0x020B25B8u, i});
        }
        if (whole)
            for (const Record& r : {Record{true, 176, 36, 0x020B261C, 1}, Record{true, 240, 36, 0x020B261C, 2}, Record{true, 208, 72, 0x020B267C, 0},
                                    Record{true, 234, 64, 0x020B25F8, 0}, Record{true, 166, 64, 0x020B25F8, 1}, Record{true, 176, 36, 0x020B2634, 1},
                                    Record{true, 240, 36, 0x020B2634, 2}, Record{true, 208, 72, 0x020B2670, 2}, Record{true, 176, 36, 0x020B2688, 2}})
                all.push_back(r);
        for (uint16_t i = 0; i < 2; ++i) {
            const auto which = uint16_t(at + i);
            all.push_back({true, int16_t(26 + 108 * i), 0, arrow, which});
            all.push_back({true, int16_t(21 + 102 * i), 2, 0x020B2510, which});
            all.push_back({true, int16_t(21 + 102 * i), 2, 0x020B2528, which});
        }
        all.push_back({true, 192, 30, 0x020B2604, uint16_t(nature - 1)});
        all.push_back({true, 208, 52, plate, uint16_t(nature - 1)});
        all.push_back({true, 168, 0, back, 2});
        return all;
    }
    // 020A9604
    static std::vector<Record> special(unsigned which) {
        return {{false, 16, 8, frame, 0}, {false, 202, 138, frame, 2}, {false, 184, 160, frame, 3}, {false, 208, 4, 0x020B24EC, 3}, {true, 26, 0, arrow, 2},
                {true, 134, 0, arrow, 3}, {true, 208, 72, 0x020B2694, uint16_t(which)}, {true, 208, 72, 0x020B26A0, uint16_t(which)},
                {true, 192, 30, 0x020B2658, 1}, {true, 208, 52, plate, 1}, {true, 168, 0, back, 2}};
    }

    // What the callbacks read
    struct View {
        std::array<ViewerForm, 3> forms{};
        unsigned form = 0, color = 0, part = 0, flags = 0;
        ViewerState state = ViewerState::growing;
        uint16_t placing = 0;

        bool known() const { return forms[form].known; }
        bool color_(unsigned i) const { return forms[form].colors[i]; }
        bool part_(unsigned i) const { return forms[form].parts[i % 3]; }
        int parts() const { return forms[form].parts[0] + forms[form].parts[1] + forms[form].parts[2]; }
        bool turning() const { return flags & (FamilyViewer::turnOn | FamilyViewer::turnBack); }
    };
    // `word` reads the overlay's tables. `press` runs the rules of a button and changes the view: press(Button, index).
    enum class Button { color, partButton, partArrow, arrow, turn, back };

    template <class Word, class Press>
    static bool run(uint32_t callback, Sprite& s, View& v, Word&& word, Press&& press) {
        const auto entry = [&](uint32_t table, unsigned i) { return word(table + 4 * i); };
        const auto play = [&](uint32_t script) { s.wait = 1, s.script = script; };
        const auto vanish = [&] { s.wait = 0, s.script = idle, s.cell = 0; };
        const auto place = [&] { s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t(s.y >> 16); };
        auto& w = s.words;
        auto& b = s.bytes48;
        const auto state = uint16_t(v.state);
        const auto form = uint8_t(v.form);
        switch (callback) {
        case 0x0201D2F4: case 0x0201D2F8: case 0x020AC590: return true;
        case 0x020AB24C: s.cell = entry(0x020B24D8, v.placing); return true;
        case 0x020AB954: s.cell = entry(0x020B25E8, v.placing); return true;
        case 0x020ABB3C: s.cell = entry(0x020B26AC, v.placing); return true;
        case 0x020ABAE0: s.cell = 0x020B06D8; return true;

        // The light on the upper screen that goes around
        case 0x020AB320:
            b[0] = b[2] = 0;
            if (v.known()) s.cell = word(0x020B24F8);
            else s.cell = 0, s.script = idle;
            return true;
        case 0x020AB268: {
            if (!v.known()) return b[0] = b[2] = 0, s.cell = 0, true;
            constexpr uint8_t frames[]{16, 4, 4, 16, 4, 4};  // 020AFAF8
            if (++b[2] < frames[b[0]]) return true;
            b[0] = uint8_t((b[0] + 1) % 6), b[2] = 0;
            s.cell = entry(0x020B24F8, b[0]);
            return true;
        }

        // The arrows to the other forms: the arrow, its flash and its shine
        case 0x020AB608:
            place(), s.field3C += 4;
            w = {v.placing, 0, 0, 0}, b[0] = form;
            play(entry(0x020B2564, 3u * w[0] + form));
            return true;
        case 0x020AB4DC:
            if (b[0] != form) play(entry(0x020B2564, 3u * w[0] + form)), b[0] = form;
            if (w[0] < 2) press(Button::arrow, w[0]);
            return true;
        case 0x020AB400: w[0] = v.placing % 2, w[1] = w[2] = 0, b[0] = form; return true;
        case 0x020AB364: {
            const unsigned asked = v.flags & (FamilyViewer::previous | FamilyViewer::next);
            if (!asked) return w[1] = w[2] = 0, true;
            w[1] = 1;
            if (w[2]) return true;
            s.cell = 0, s.wait = 1;
            if (asked & FamilyViewer::previous) {
                if (w[0] == 0) s.script = 0x020AFDBC;
            } else if (w[0] == 1) s.script = 0x020AFE0C;
            w[1] = 2, w[2] = 1;
            return true;
        }
        case 0x020AB480:
            w = {v.placing, 0, 0, 0}, b[0] = form;
            play(entry(0x020B2534, 3u * w[0] + form));
            return true;
        case 0x020AB430:
            if (b[0] == form) return true;
            s.cell = 0, play(entry(0x020B2534, 3u * w[0] + form)), b[0] = form;
            return true;

        // The colors
        case 0x020AB7D0:
            place(), s.field38 += 8;
            w[0] = v.placing, w[3] = state, b[0] = uint8_t(v.color), b[1] = form;
            if (!v.color_(w[0])) vanish();
            else play(w[0] == v.color ? entry(0x020B25D0, w[0]) : 0x020B00B0);
            return true;
        case 0x020AB680:
            if (!v.color_(w[0])) vanish();
            else if (b[0] != v.color || b[1] != form) play(w[0] == v.color ? entry(0x020B25D0, w[0]) : 0x020B00B0);
            b[0] = uint8_t(v.color), b[1] = form;
            press(Button::color, w[0]);
            return true;
        case 0x020AB8EC: w[0] = v.placing, w[1] = 1; return true;
        case 0x020AB890:
            if (!w[1]) return true;
            w[1] = 0;
            if (v.color_(w[0])) play(entry(0x020B25A0, w[0]));
            return true;
        case 0x020AB944: w[0] = v.placing; return true;
        case 0x020AB904: s.cell = v.color_(w[0]) ? entry(0x020B25AC, w[0]) : 0; return true;

        // The next and the last part above, and the shown one
        case 0x020ABEEC: w[0] = v.placing, w[1] = uint16_t(v.part), w[2] = form, b[0] = 0, otherPart(s, v, word); return true;
        case 0x020ABDE0:
            if (v.turning()) return vanish(), b[0] = 1, true;
            if (b[0]) otherPart(s, v, word), b[0] = 0;
            if (!form || !v.parts()) return vanish(), s.update = 0x020ABD80, true;
            if (w[1] != v.part || w[2] != form) otherPart(s, v, word), w[1] = uint16_t(v.part), w[2] = form;
            return true;
        case 0x020ABD80:
            if (form && v.parts()) otherPart(s, v, word), s.update = 0x020ABDE0;
            return true;
        case 0x020ABD10:
            w[0] = v.placing, w[1] = uint16_t(v.part), w[2] = form, b[0] = 0;
            play(entry(0x020B2664, (w[0] + v.part) % 3));
            return true;
        case 0x020ABBE0:
            if (v.turning()) return vanish(), b[0] = 1, true;
            if (b[0]) play(entry(0x020B2664, v.part % 3)), b[0] = 0;
            if (!form || !v.known()) return vanish(), s.update = 0x020ABB58, true;
            if (w[1] != v.part || w[2] != form) play(entry(0x020B2664, (w[0] + v.part) % 3)), w[1] = uint16_t(v.part), w[2] = form;
            return true;
        case 0x020ABB58:
            if (form && v.known()) play(entry(0x020B2664, (w[0] + v.part) % 3)), s.update = 0x020ABBE0;
            return true;

        // The round buttons, the arrows over the parts, and the light on the shown one
        case 0x020AC14C:
            place(), w = {v.placing, 0, uint16_t(v.placing ? 0xFFFF : 1), state};
            play(v.placing ? 0x020B0A44 : 0x020B09F4);
            return true;
        case 0x020AC03C:
            if (!form || v.parts() <= 1) vanish(), s.update = 0x020ABFD8;
            press(Button::partButton, w[0]);
            return true;
        case 0x020ABFD8:
            if (form && v.parts() > 1) play(w[0] ? 0x020B0A44 : 0x020B09F4), s.update = 0x020AC03C;
            press(Button::partButton, w[0]);
            return true;
        case 0x020AC548: place(), w = {1, form, 0, state}, b[0] = uint8_t(v.placing); return true;
        case 0x020AC378:
            if (v.turning()) vanish(), w[0] = 1;
            else {
                if (w[0] || w[1] != form) w[2] = v.part_(v.part + b[0]), play(w[2] ? 0x020B097C : 0x020B0728), w[0] = 0;
                if (!form || !v.known()) vanish(), s.update = 0x020AC2D0;
            }
            w[1] = form;
            press(Button::partArrow, b[0] - 1u);
            return true;
        case 0x020AC2D0:
            if (form && v.known()) play(v.part_(v.part + b[0]) ? 0x020B097C : 0x020B0728), s.update = 0x020AC378;
            press(Button::partArrow, b[0] - 1u);
            return true;
        case 0x020AC2C4: w[0] = 0; return true;
        case 0x020AC224:
            if (v.turning()) return vanish(), w[0] = 1, true;
            if (!form || !v.known()) return vanish(), s.update = 0x020AC1E0, true;
            if (w[0]) play(0x020B0E34), w[0] = 0;
            return true;
        case 0x020AC1E0:
            if (form && v.known()) play(0x020B0E34), s.update = 0x020AC224;
            return true;
        case 0x020ABAC4: w = {}, s.cell = 0; return true;
        case 0x020AB970:  // the parts go by
            if (!v.turning()) return press(Button::turn, 0u), w[0] = 1, s.cell = 0, true;
            if (w[0]) {
                w = {0, 0, 0, uint16_t(v.flags & FamilyViewer::turnOn ? 0 : 2)}, s.cell = entry(0x020B2610, w[3]);
                press(Button::turn, 0u);
                return true;
            }
            press(Button::turn, 0u);
            if (++w[2] <= 3) return true;
            if (++w[1] < 3) s.cell = entry(0x020B2610, unsigned(w[1] > w[3] ? w[1] - w[3] : w[3] - w[1])), w[2] = 0;
            else if (v.turning()) s.cell = entry(0x020B2610, w[3]), w[1] = w[2] = 0;
            return true;

        case 0x020ABB24: w[0] = v.placing, w[1] = form; return true;
        case 0x020ABAF0: s.cell = v.known() ? entry(0x020B2628, w[0]) : 0; return true;
        case 0x020AC65C:
            s.field38 = v.placing, w = {uint16_t((s.x >> 16) + 40), uint16_t(s.y >> 16), 0, 0}, s.cell = 0x020B0F8C;
            return true;
        case 0x020AC594:
            press(Button::back, 0u);
            if (v.state == ViewerState::leaving && !w[3]) play(0x020B0F34), w[3] = 1;
            return true;
        default: return false;
        }
    }

    // The texts. `text` is what a line shows, by the row of the species in 0x7D2.
    struct Line {
        uint8_t layer;
        uint16_t tile;
        uint8_t columns, rows;
        int16_t x, y;
        bool centered;
    };
    static constexpr Line title{12, 0, 12, 2, 0, 2, true}, partTitle{12, 64, 12, 2, 0, 2, true}, about{8, 416, 32, 12, 0, 2, false},
        name{8, 672, 32, 2, 4, 2, false}, partName{8, 736, 32, 2, 4, 2, false}, height{12, 128, 6, 2, 0, 0, false}, weight{12, 134, 4, 2, 0, 0, false};
    // 020ACF78, in English: 12 feet 3 tenths. A letter is a tile wide, and 0xFFFF ends it.
    static constexpr std::array<uint16_t, 6> heightLetters(int value) {
        const int hundreds = value / 100;
        return {uint16_t(hundreds ? hundreds | 16 : 0), uint16_t(value / 10 % 10 | 16), 64, uint16_t(value % 10 | 16), 2, 0};
    }
    // 020ACE60
    static constexpr std::array<uint16_t, 4> weightLetters(int value) {
        std::array<uint16_t, 4> all{};
        bool started = false;
        for (int i = 0, unit = 1000; i < 4; ++i, unit /= 10) {
            const int digit = value / 10 % (10 * unit) / unit;
            started = started || digit || i == 3;
            all[unsigned(i)] = uint16_t(started ? digit | 16 : 0);
        }
        return all;
    }

private:
    static constexpr uint32_t frame = 0x020B24CC, arrow = 0x020B251C, plate = 0x020B2640, back = 0x020B26C8;

    template <class Word>
    static void otherPart(Sprite& s, const View& v, Word&& word) {  // 020ABF2C
        const unsigned which = (s.words[0] + v.part) % 3;
        if (v.part_(which)) s.wait = 1, s.script = word(0x020B264C + 4 * which);
        else s.wait = 0, s.script = idle, s.cell = 0;
    }
};

} // namespace spectrobes
