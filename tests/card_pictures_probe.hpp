// The pictures of the card scene (overlay 6).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/lab/card_pictures.hpp"

namespace card_pictures_test {
using namespace spectrobes;

inline void testCardPictures() {
    CardPanel panel;
    assert(panel.open(80, 1) == 1 && panel.texts[1].places[0][0] == 64);
    int drawn = 0, shown = 0;
    CardPanel::Host h;
    h.waiting = [] { return false; };
    h.clear = [](bool, unsigned, unsigned) {}, h.show = [&](bool, unsigned, unsigned) { ++shown; };
    h.text = [&](bool, unsigned, int, int) { ++drawn; };
    panel.frame({}, h);
    assert(drawn == 2 && shown == 2 && panel.step == CardPanel::Step::rest);

    CardBackdrop backdrop;
    CardBackdrop::Display display;
    backdrop.step = CardBackdrop::Step::start;
    int frames = 0;
    for (; backdrop.step != CardBackdrop::Step::off; ++frames) backdrop.frame(display, [] {});
    assert(frames == 1 + 30 + 16 + 31 + 16 && display.blend == 0x1D42);

    CardPrize prize;
    prize.kind = CardPrize::ultimate;
    const auto models = CardModels::of(prize, 0, 58, {}, {}, 0);
    assert(models.second.file == 0x6A1 && CardModels::forms[models.form].bodies[2] == 0x783);
}
} // namespace card_pictures_test

#ifdef REFERENCE_TEST
namespace card_pictures_test {
struct Bytes {
    const uint8_t* at;
    template <class T>
    T get(unsigned offset) const {
        T v;
        std::memcpy(&v, at + offset, sizeof v);
        return v;
    }
};
} // namespace card_pictures_test

// `panel` and `card` are the 400 bytes from scene+0x1770 and the 724 from scene+0x149C on. `what`: 0 a frame, 1 the start.
extern "C" int cardPanelRun(int what, uint8_t* panel, uint8_t* card, uint16_t* map, int width, int waiting, int* out) {
    using namespace spectrobes;
    const card_pictures_test::Bytes c{card};
    int count = 0;
    const auto log = [&](auto... v) { ((out[count++] = int(v)), ...); };
    CardPanel p;
    CardPanel::Prize prize;
    const auto name = [&](CardPanel::Name& to, unsigned at) { std::memcpy(to.data(), card + at, std::min(sizeof to, size_t(724 - at))); };
    prize.card = c.get<CardPrize>(376);
    name(prize.species, 0x1AA), name(prize.speciesPart, 0x212), name(prize.part, 508), name(prize.mineral, 0x232);
    name(prize.ultimate, 0x282), name(prize.ultimateFor, 664);
    prize.partNumber = c.get<uint16_t>(556) >> 1 & 3, prize.mineralItem = c.get<uint16_t>(560);
    const auto fields = [&](bool save) {
        const auto field = [&](unsigned at, auto& v) { save ? std::memcpy(panel + at, &v, sizeof v) : std::memcpy(&v, panel + at, sizeof v); };
        for (unsigned s = 0; s < 2; ++s) field(168 * s + 16, p.texts[s].ids), field(168 * s + 24, p.texts[s].places);
        field(40, p.first), field(104, p.second), field(364, p.step);
    };
    fields(false);
    CardPanel::Host h;
    h.clear = [&](bool low, unsigned at, unsigned n) { log(1, low, at, n); };
    h.show = [&](bool low, unsigned at, unsigned n) { log(2, low, at, n); };
    h.text = [&](bool low, unsigned id, int x, int y) { log(3, low, id, x, y); };
    h.name = [&](unsigned at, const uint16_t* text, unsigned columns) { log(4, at, columns, text[0], text[1]); };
    h.cell = [&](unsigned at) { return map[at]; };
    h.setCell = [&](unsigned at, uint16_t v) { map[at] = v; };
    h.showMap = [&](CardPrize::Kind kind) { log(5, kind == CardPrize::mineral ? 2 : kind); };
    h.waiting = [&] { return waiting != 0; };
    if (what) {
        if (const auto flag = p.open(width, c.get<uint32_t>(372))) card[333] = flag;
    } else p.frame(prize, h);
    if (p.visible) card[352] |= 1;
    fields(true);
    return count;
}

// `block`: the screen's 100 bytes from 02089C10 on
extern "C" int cardBackdropRun(uint8_t* state, uint8_t* block) {
    using namespace spectrobes;
    CardBackdrop b;
    CardBackdrop::Display d;
    bool shown = false;
    const auto fields = [&](bool save) {
        const auto field = [&](uint8_t* at, auto& v) { save ? std::memcpy(at, &v, sizeof v) : std::memcpy(&v, at, sizeof v); };
        field(state + 32, b.frames), field(state + 33, b.hold), field(state + 36, b.rising), field(state + 40, b.step);
        field(block, d.control), field(block + 8, d.layers), field(block + 80, d.blend), field(block + 82, d.weights), field(block + 84, d.light);
    };
    fields(false);
    b.frame(d, [&] { shown = true; });
    fields(true);
    return shown;
}

extern "C" int cardRibbonsRun(int speed, const int* values, const int16_t* table, int16_t* out) {
    using namespace spectrobes;
    CardRibbons ribbons;
    ribbons.speed = uint16_t(speed);
    std::array<CardRibbons::Line, 2> lines;
    for (auto& line : lines) {
        for (auto* v : {&line.from.x, &line.from.y, &line.from.z, &line.direction.x, &line.direction.y, &line.direction.z}) *v = *values++;
        line.length = *values++;
    }
    ribbons.frame(lines, std::vector<int16_t>(table, table + 8192), [&](const Vector3& a, const Vector3& b) {
        for (int v : {a.x, a.y, a.z, b.x, b.y, b.z}) *out++ = int16_t(v);
    });
    return ribbons.speed;
}

extern "C" int cardModelsRun(const uint8_t* card, int mineral, int ultimate, const uint8_t* row, const uint8_t* partRow, int size, int* out) {
    using namespace spectrobes;
    const card_pictures_test::Bytes c{card}, a{row}, b{partRow};
    const auto prize = c.get<CardPrize>(0);
    const auto m = CardModels::of(prize, uint16_t(mineral), uint16_t(ultimate), [&](unsigned at) { return a.get<uint16_t>(at); },
        partRow ? CardModels::Row([&](unsigned at) { return b.get<uint16_t>(at); }) : CardModels::Row{}, size);
    int count = 0;
    const auto log = [&](auto... v) { ((out[count++] = int(v)), ...); };
    if (m.form >= 0) {
        const auto& f = CardModels::forms[m.form];
        for (unsigned i = 0; i < 3; ++i) {
            if (!f.bodies[i]) continue;
            log(1, f.bodies[i]);
            for (auto file : f.clips[i])
                if (file) log(1, file);
            log(4, i, f.scale, f.y, f.z);
        }
    }
    for (const auto* model : {&m.main, &m.second}) {
        if (!model->file) continue;
        log(1, model->file);
        if (model->texture) log(1, model->texture);
        for (const auto& clip : model->clips)
            if (clip.file) log(1, clip.file);
    }
    for (const auto* model : {&m.main, &m.second})
        for (unsigned i = 0; i < 4; ++i)
            if (prize.kind == CardPrize::spectrobe ? model->file && model->clips[i].file : prize.kind == CardPrize::customPart && model == &m.main && !i)
                log(2, model == &m.second, i, model->clips[i].bone);
    if (m.form >= 0) log(5, 225, 25, 0x18000);
    log(3, m.music);
    for (const auto* model : {&m.main, &m.second})
        if (model->file) log(6, model->scale, model->y, model->z);
    return count;
}
#endif
