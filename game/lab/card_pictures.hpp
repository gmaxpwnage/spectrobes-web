// The pictures of the card scene (ASUE, overlay 6, `Seq_Card`): the texts on both screens and the names and numbers
// of a prize (020A8C50 to 020A97B4), the backdrop that turns into the prize's picture (020A97B8 to 020A9A68) and
// the models of the prize (020A7AEC to 020A84FC, 020A9B50).
#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "card.hpp"
#include "../core/quaternion.hpp"

namespace spectrobes {

struct CardPanel {
    enum class Step : uint8_t { load, rest, texts, prize, off, release };  // 020D939C
    static constexpr uint8_t blankText = 28, noText = 29;                  // 28 only clears the lines

    // Up to four texts of a screen, by their numbers in CardScene::Text
    struct Texts {
        std::array<uint8_t, 4> ids{noText, noText, noText, noText};
        std::array<std::array<uint16_t, 2>, 4> places{};
        void set(unsigned i, uint8_t id, int x, int y = 0) { ids[i] = id, places[i] = {uint16_t(x), uint16_t(y)}; }
        void clear(unsigned i) { set(i, noText, 0); }
    };
    using Name = std::array<uint16_t, 32>;

    // What the panel reads about the prize
    struct Prize {
        CardPrize card;
        Name species{}, speciesPart{};      // of the Spectrobe and the part that it wears
        Name partSpecies{}, part{};         // of a custom part
        Name ultimate{}, ultimateFor{};
        Name ultimateText{};
        Name mineral{};
        uint8_t partNumber = 0;             // bits 1 and 2 of the part's flags
        uint16_t mineralItem = 0;
    };
    struct Host {
        // `area` is an offset in the tiles of the upper screen, or of the lower one for the last group.
        std::function<void(bool lower, unsigned area, unsigned bytes)> clear, show;
        std::function<void(bool lower, unsigned id, int x, int y)> text;
        std::function<void(unsigned area, const uint16_t* name, unsigned columns)> name;
        std::function<uint16_t(unsigned cell)> cell;                    // of the prize's map
        std::function<void(unsigned cell, uint16_t value)> setCell;
        std::function<void(CardPrize::Kind)> showMap;
        std::function<bool()> waiting;                                  // 020A9F24 runs
    };
    static constexpr unsigned upperTexts = 0x6800, lowerTexts = 0x6C00, textBytes = 4160;

    std::array<Texts, 2> texts;  // upper, lower
    Name first{}, second{};      // +40, +104
    Step step = Step::load;
    bool visible = false;        // bit 0 of the scene's flags

    // 020A8EDC, without the files. `width` is the first text's in pixels. Returns the scene's new +333: 1 when the save
    // was read, 2 when that failed (then the lower text is not shown).
    uint8_t open(int width, unsigned loaded) {
        step = Step::texts;
        for (auto& t : texts)
            for (unsigned i = 0; i < 4; ++i) t.clear(i);
        texts[0].set(0, 0, 16);
        visible = true;
        texts[1].set(0, 1, 104 - uint16_t(width) / 2);
        if (loaded == 1) return 1;
        if (loaded != 2 && loaded != 3) return 0;
        texts[1].ids[0] = blankText;
        return 2;
    }

    // 020A8C50
    void frame(const Prize& p, const Host& h) {
        if (step == Step::texts) draw(h);
        else if (step == Step::prize) showPrize(p, h);
    }

    // 020A8DA0. The texts go once they are drawn.
    void draw(const Host& h) {
        if (h.waiting()) return;
        h.clear(false, upperTexts, textBytes), h.clear(true, lowerTexts, textBytes);
        bool drawn[2]{};
        for (unsigned i = 0; i < 4; ++i) {
            for (unsigned s = 0; s < 2; ++s) {
                auto& t = texts[s];
                if (t.ids[i] == noText) continue;
                if (t.ids[i] != blankText) h.text(s, t.ids[i], t.places[i][0], t.places[i][1]);
                t.clear(i);
                drawn[s] = true;
            }
        }
        if (drawn[0]) h.show(false, upperTexts, textBytes);
        if (drawn[1]) h.show(true, lowerTexts, textBytes);
        step = Step::rest;
    }

    // 020A8D28
    void showPrize(const Prize& p, const Host& h) {
        uint8_t id = texts[0].ids[0];
        switch (p.card.kind) {
        case CardPrize::spectrobe: id = spectrobe(p, h); break;
        case CardPrize::ultimate: id = ultimate(p, h); break;
        case CardPrize::customPart: case CardPrize::mineral:  // 020A9200
            copy(first, p.card.kind == CardPrize::mineral ? p.mineral : p.part, 11);
            names({{0x63C0, &first}}, h);
            id = p.card.kind == CardPrize::customPart ? 16 : p.mineralItem >= 41 && p.mineralItem <= 60 ? 18 : 17;
            break;
        }
        step = Step::texts;
        texts[0].set(0, id, 16);
        visible = true;
        h.showMap(CardPrize::Kind(p.card.kind));
    }

private:
    struct Shown {
        unsigned area;
        const Name* name;
    };
    static void copy(Name& to, const Name& from, unsigned count) { std::copy_n(from.begin(), count, to.begin()); }
    static void names(const std::vector<Shown>& list, const Host& h) {
        for (const auto& s : list) h.clear(false, s.area, 256);
        for (auto s = list.rbegin(); s != list.rend(); ++s) h.name(s->area, s->name->data(), 8);
        for (const auto& s : list) h.show(false, s.area, 256);
    }
    // 020A934C. The text below then takes the first name's place.
    uint8_t ultimate(const Prize& p, const Host& h) {
        copy(first, p.ultimateFor, 18), copy(second, p.species, 12);
        names({{0x61C0, &second}, {0x62C0, &first}}, h);
        copy(first, p.ultimate, 11);
        return 15;
    }
    // 020A94C0. The name that the Spectrobe already has, its species, its part and four numbers
    uint8_t spectrobe(const Prize& p, const Host& h) {
        copy(first, p.species, 12), copy(second, p.speciesPart, 11);
        h.clear(false, 0x5D40, 192), h.clear(false, 0x5FC0, 256), h.clear(false, 0x60C0, 256);
        h.name(0x5D40, p.card.name.data(), 6);
        h.name(0x5FC0, first.data(), 8);
        if (p.partNumber) h.name(0x60C0, second.data(), 8);
        number(0xA5, p.card.level, h), number(0x104, p.card.hp, h);
        number(0x164, p.card.attack, h), number(0x1C4, p.card.defense, h);
        h.show(false, 0x5D40, 192), h.show(false, 0x5FC0, 256), h.show(false, 0x60C0, 256);
        return p.partNumber ? 14 : 13;
    }
    // 020A972C. Three digits in the palette of the first cell, blanks for leading zeros
    static void number(unsigned cell, unsigned value, const Host& h) {
        const uint16_t palette = h.cell(cell) & 0xF000;
        value = std::min(value, 999u);
        std::array<uint16_t, 3> tiles{0x2A9, 0x2A9, 0x2E0};
        for (int i = 2; i >= 0 && (value || i == 2); --i, value /= 10) tiles[i] = uint16_t(0x2E0 + value % 10);
        for (unsigned i = 0; i < 3; ++i) h.setCell(cell + i, palette | tiles[i]);
    }
};

// 020A97B8. The first picture fades out over the second one, which then lights up and dims.
struct CardBackdrop {
    enum class Step : uint8_t { load, wait, start, fade, light, show, off, release };  // 020D93D0
    // The fields of the upper screen's block at 02089C10
    struct Display {
        uint32_t control = 0;                        // +0, bits 8 to 12: the layers
        std::array<uint16_t, 4> layers{};            // +8
        uint16_t blend = 0, weights = 0, light = 0;  // +80, +82, +84
        void show(unsigned mask) { control = (control & ~0x1F00u) | mask << 8; }
    };
    int8_t frames = 0, hold = 0;  // +32, +33
    uint32_t rising = 0;          // +36
    Step step = Step::load;       // +40

    // `showPicture` puts the picture for the kind of the prize in the memory of the screen.
    void frame(Display& d, const std::function<void()>& showPicture) {
        switch (step) {
        case Step::start:  // 020A9A14
            d.show(0x1F);
            d.blend = 0x248, d.weights = 0xF00;
            frames = 0, hold = 32, rising = 1;
            step = Step::fade;
            break;
        case Step::fade: {  // 020A9998
            const int alpha = ++frames >> 1;
            d.weights = uint16_t(((16 - alpha) << 8 & 0xFF00) | (alpha & 0xFFFF));
            if (d.weights != 0x10F) break;
            d.show(0x1D);
            d.blend = 0x88, d.light = 0;
            step = Step::light;
            break;
        }
        case Step::light:  // 020A98C4
            if (rising) {
                if (++d.light < 16) break;
                d.light = 16;
                if (--hold == 0) rising = 0;
            } else if (--d.light == 0) {
                d.layers[0] = 2;
                d.layers[1] = uint16_t((d.layers[1] & ~3) | 1), d.layers[3] = d.layers[3] | 3;
                d.blend = 0x1D42, d.weights = 0x60A;
                step = Step::off;
            }
            break;
        case Step::show:  // 020A9844
            d.show(0x1F);
            showPicture();
            step = Step::off;
            break;
        default: break;  // the two that load and free are the host's
        }
    }
};

// The files of a prize's models and how they stand
struct CardModels {
    struct Clip {
        uint16_t file = 0;
        int16_t bone = 0;
    };
    struct Model {
        uint16_t file = 0, texture = 0;  // 0: none
        std::array<Clip, 4> clips{};
        int32_t scale = 2048, y = -12288, z = -16384;
    };
    // An Ultimate form: up to three bodies with four clips each, then a picture of its own in front
    struct Form {
        std::array<uint16_t, 3> bodies;
        std::array<std::array<uint16_t, 4>, 3> clips;
        int32_t scale, y, z;
    };
    // 020D9444 to 020D963B in the order of the items from 55 on
    static constexpr std::array<Form, 7> forms{{
        {{0x76C, 0, 0x770}, {{{0x5D9}, {}, {0x5DA, 0, 0x5ED}}}, 0x47A, -16384, 0},
        {{0x772, 0, 0x776}, {{{0x5DB, 0x5E8}, {}, {0x5DC}}}, 0x599, -29900, 0},
        {{0x778, 0x779}, {{{0x5DD, 0, 0x5EE}, {0x5DE, 0, 0x5EF}}}, 0x385, -20480, -10240},
        {{0x77E, 0, 0x783}, {{{0x5DF}, {}, {0x5E0}}}, 0x23D, -12288, 0},
        {{0x785, 0x786, 0x78A}, {{{0x5E1, 0x5E9}, {0x5E2, 0x5EA}, {0x5E3, 0x5EB}}}, 0x1EB, -10240, 0},
        {{0x78C, 0x78D}, {{{0x5E4}, {0x5E5}}}, 0x547, -28672, 0},
        {{0x794, 0, 0x798}, {{{0x5E6}, {}, {0x5E7, 0x5EC, 0x5F0}}}, 0x385, -14336, 0},
    }};
    static constexpr uint16_t firstForm = 55, firstFormModel = 0x69E, firstFormTexture = 0x680;
    static constexpr int spectrobeMusic = 53, otherMusic = 49;

    Model main, second;
    int form = -1;      // the second model stands at (225, 25) of the screen, 0x18000 deep
    int music = otherMusic;

    // `half` reads the row of the species' model (02022EAC), `partHalf` the row that its word at +152 + 16 * part names.
    using Row = std::function<uint16_t(unsigned offset)>;
    static CardModels of(const CardPrize& prize, uint16_t mineral, uint16_t ultimate, const Row& half, const Row& partHalf, int32_t size) {
        CardModels m;
        const auto fill = [&](Model& to, const Row& row, unsigned color, unsigned clips) {
            to.file = row(0), to.texture = row(2 + 2 * color);
            for (unsigned i = 0; i < clips; ++i) {
                auto& clip = to.clips[i];
                clip.file = row(16 + 2 * i);
                clip.bone = int16_t(row(48 + 2 * i)) == -1 ? 0 : int16_t(row(48));
            }
        };
        switch (prize.kind) {
        case CardPrize::spectrobe:
            fill(m.main, half, prize.color, 4);
            m.main.scale = size >> 2;
            if (prize.partItem && partHalf) {
                fill(m.second, partHalf, prize.color, 4);
                if (m.second.file) m.second.scale = size >> 2;
            }
            m.main.z = m.second.z = 8192;
            m.music = spectrobeMusic;
            break;
        case CardPrize::ultimate:
            m.form = ultimate - firstForm;
            m.second.file = uint16_t(firstFormModel + m.form), m.second.texture = uint16_t(firstFormTexture + m.form);
            break;
        case CardPrize::customPart:
            fill(m.main, partHalf, 0, 1);
            m.main.clips[0].bone = int16_t(partHalf(80));
            m.main.scale = size >> 2, m.main.y = 0, m.main.z = 8192;
            break;
        case CardPrize::mineral: {
            // Three minerals have a model of their own, five share one, the others have none.
            const bool shared = mineral == 49 || (mineral >= 57 && mineral <= 59);
            if (mineral >= 36 && mineral <= 38) {
                const auto i = uint16_t(mineral - 36);
                m.main.file = uint16_t(0x54D + i), m.main.texture = uint16_t(0x520 + i), m.main.clips[0].file = uint16_t(0x4F3 + i);
            } else if (shared) {
                m.main.file = 0x552, m.main.texture = 0x525, m.main.clips[0].file = 0x4F8;
            }
            m.main.y = 4096, m.main.z = -6144;
            break;
        }
        }
        return m;
    }
};

// 020A8764. Two lines wind around the way between the tapped holes, faster with each frame.
struct CardRibbons {
    static constexpr int parts = 84, radius = 1024, turn = 0x1249, faster = 25, fastest = 0x7FE7, again = 0x58F0;
    struct Line {
        Vector3 from, direction;  // +0xF0C, +0xF68, the direction in 1/4096
        int32_t length = 0;       // +0xFBC
    };
    uint16_t speed = 0;  // +0xF62

    // `sinCos` is the table at 0206F47C. `draw(from, to)` gets the pieces, their coordinates cut to 16 bits.
    template <class Draw>
    void frame(const std::array<Line, 2>& lines, const std::vector<int16_t>& sinCos, Draw&& draw) {
        speed = speed > fastest ? again : uint16_t(speed + faster);
        const auto shift = [](int64_t v) { return int32_t(v >> 12); };
        uint16_t angle = 0;  // goes on from the first line to the second
        for (const auto& line : lines) {
            const int dx = line.direction.x, dy = line.direction.y;
            int across = 0, along = 4096;  // turns the ring to stand upright on the line
            if (dx >> 12 || dy >> 12) {
                const int squared = int(uint32_t(dx) * uint32_t(dx) + uint32_t(dy) * uint32_t(dy));
                const double length = Quaternion::fixedRoot(squared) >> 6;
                across = int(4096.0 * (dy / length)), along = int(4096.0 * (dx / length));
            }
            Vector3 last = line.from;
            int32_t way = 0;
            for (int i = 0; i < parts; ++i) {
                angle = uint16_t(angle + speed + turn);
                way += line.length / parts;
                const int y = shift(int64_t(-sinCos[2 * (angle >> 4)]) * radius), z = shift(int64_t(sinCos[2 * (angle >> 4) + 1]) * radius);
                const Vector3 at{shift(int64_t(way) * dx) + shift(int64_t(-across) * y) + line.from.x,
                                 shift(int64_t(way) * dy) + shift(int64_t(along) * y) + line.from.y,
                                 shift(int64_t(way) * line.direction.z) + z + line.from.z};
                draw(last, at);
                last = at;
            }
        }
    }
};

} // namespace spectrobes
