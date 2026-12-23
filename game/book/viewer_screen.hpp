// The viewer of the picture book in the app (Seq_Pict_view_spe, overlay 3, 020A8ED8 and 020A7FDC): one family with its
// forms, colors and custom parts, or an Ultimate form. The rules are in game/book/picture_viewer.hpp, the sprites and texts in
// game/book/viewer_pictures.hpp.
#pragma once

#include "../shop/shop_rooms.hpp"
#include "viewer_pictures.hpp"
#include "../items/list_view.hpp"

namespace app {

class ViewerScreen : public ListView {
public:
    // The book leaves the entry at 0x1BFC of the state, the page after it, and whether it is the laboratory's at 0x1BFF.
    ViewerScreen(Console& c, Storage& s)
        : ListView(c, s, 64, 0x11E00, 3), entry(s.state[0x1BFC]), specials(s.state[0x1BFD]), table(Console::need(c.localized, 0x7D2)) {
        closes = false, swap = 3;
        // 020AB0A0
        above.control = 0x11F08, above.layers = {0x1002, 0x1200, 0x1403, 0x1603};
        below.layers = {0x1000, 0x1101, 0x1202, 0x1503}, below.offsets = {};
        c.placeLayers(above, below);
        c.text.spacing = {0, 2, 0, 0};
        above.blend = 0xC43, above.blendAlpha = 0x40D;
        auto& d = world.display;  // 020A7ED4
        d.control = 0x1D, d.clearColor = 63u << 24, d.clearDepth = 0x7FFF;
        world.camera = SceneCamera::defaults(world.angles);
        world.camera.type = SceneCamera::Type::perspective;
        world.camera.eye = {0, 0, 0xA000}, world.camera.target = {};
        world.camera.orbit = {0, 0, 0, 0x8000};
        world.aim();
        specials ? openSpecial() : openFamily();
        host.callback = [this](uint32_t callback, Sprite& s) {
            if (!Pictures::run(callback, s, view, [this](uint32_t at) { return word(at); }, [this](auto b, unsigned i) { press(b, i); }))
                throw std::runtime_error("The viewer has a sprite that is not known.");
        };
        look();
        for (const auto& r : specials ? Pictures::special(entry) : Pictures::family(entry, view.form, nature(view.form))) {
            view.placing = r.placing;
            sprites::addSprite(sprites, r.lower ? 0x07000400 : 0x07000000, r.x, r.y, r.look, 0, host);
        }
        c.sound(0, 2);
        c.blank();
    }
    bool frame(const Input& in) override { return keys = in.keys, ListView::frame(in); }

private:
    using Pictures = ViewerPictures;
    using State = ViewerState;
    using Button = Pictures::Button;
    using Rooms = shops::Rooms;

    unsigned entry;
    bool specials;
    Bytes table;
    std::optional<FamilyViewer> family;
    std::optional<SpecialViewer> special;
    Pictures::View view;
    unsigned shownPart = 0;  // the piece that is on the model

    // --- The rules
    ViewerInput asked() const {
        ViewerInput in;
        in.pressed = pen.pressed, in.x = pen.x, in.y = pen.y, in.back = pen.back;
        in.turnLeft = keys & 0x200, in.turnRight = keys & 0x100;
        return in;
    }
    uint16_t keys = 0;
    std::function<void(int)> aloud = [this](int number) { console.sound(1, unsigned(number)); };
    void look() {
        if (specials) return view.form = 0, view.forms[0].known = true, view.state = special->current(), void();
        view.form = family->form(), view.color = family->shownColor(), view.part = family->shownPart();
        view.flags = family->rawFlags(), view.state = family->current();
    }
    void press(Button b, unsigned i) {
        const auto in = asked();
        if (specials) {
            if (b == Button::back) special->pressBack(in, aloud);
            return look();
        }
        switch (b) {
            case Button::color: family->pressColor(i, in, aloud); break;
            case Button::partButton: family->pressPartButton(i, in, aloud); break;
            case Button::partArrow: family->pressPartArrow(i, in, aloud); break;
            case Button::arrow: if (entry < FamilyViewer::wholeFamilies) family->pressArrow(i, in, aloud); break;
            case Button::turn: family->turnPart(); break;
            case Button::back: family->pressBack(in, aloud); break;
        }
        look();
    }
    bool act() override {
        if (specials) {
            special->advance(asked());
            for (auto& f : figures) f.size = special->scale(unsigned(f.place)), yaw = uint16_t(facing + special->angle(unsigned(f.place)));
            look();
            return !special->closed();
        }
        const auto step = family->current();
        std::array<int32_t, 4> body{}, piece{};
        if (step == State::colorChosen) body = times(bodyPlace), piece = times(shownPart);
        if (step == State::partChosen) piece = times(shownPart);
        family->advance(asked());
        look();
        if (step == State::changing) {
            above.control = view.known() ? 0x11B08 : 0x11F08;
            below.layers[2] = uint16_t((view.form + 18) << 8 | 2);
            unload(), shownPart = view.part;
            if (view.known()) load();
            describe(true);
        } else if (step == State::colorChosen) {
            unload(), shownPart = view.part, load();
            setTimes(bodyPlace, body), setTimes(shownPart, piece);
        } else if (step == State::partChosen) {
            if (auto* old = figure(shownPart)) old->hidden = true;
            shownPart = view.part;
            if (auto* now = figure(shownPart)) now->hidden = false;
            setTimes(shownPart, piece);
            describePart(true);
        }
        yaw = family->angle();
        for (auto& f : figures) f.size = family->scale();
        return !family->closed();
    }
    bool closing() override { return false; }

    // --- Families
    static constexpr int bodyPlace = 3;  // the three parts come before it
    static constexpr uint16_t facing = 24 * 182;
    Bytes row(unsigned form) const { return table.slice(80 * speciesTableRow(view.forms[form].species), 80); }
    unsigned nature(unsigned form) const { return specials ? 0 : row(form).half(78) & 7; }

    void openFamily() {  // 020AAC60 and 020A9F24
        view.forms = viewerForms(save.collection(), entry, save.state[0x1BFF]);
        for (auto& f : view.forms)
            if (f.species) f.size = int(word(0x0206F1DC + 4 * speciesTableRow(f.species))) >> 2, f.facing = *console.memory.at(0x020B1008 + speciesTableRow(f.species), 1);
        family.emplace(view.forms, entry);
        const bool single = entry >= FamilyViewer::wholeFamilies;
        for (const auto& f : Rooms::files(Rooms::viewer)) {
            if (f.to < 28) put(f.number, f.to);
            else console.put(Console::need(console.localized, single ? 0x5EE : f.number), f.to);
        }
        look();
        shownPart = view.part, yaw = family->angle();
        if (view.known()) {
            load(!single);
            above.control = 0x11B08;
        }
        describe(false);
    }
    void load(bool bare = false) {  // 020AD700 and 020AD540
        const uint32_t record = word(0x020837F4 + 4 * speciesTableRow(view.forms[view.form].species));
        const auto add = [&](int place, uint32_t m) {
            const auto clip = [&](uint32_t i) { return std::pair<unsigned, int>{half(m + 16 + 2 * i), int16_t(half(m + 48 + 2 * i))}; };
            show(place, half(m), half(m + 2 + 2 * view.color), {clip(0), clip(1), clip(2), clip(3)}, Rooms::place.y);
            auto& f = figures.front();
            f.z = Rooms::place.z, f.size = family->scale(), f.hidden = place != bodyPlace && unsigned(place) != shownPart;
        };
        add(bodyPlace, record);
        if (bare) return;
        for (int part = 0; part < 3; ++part)
            if (const uint32_t m = word(record + 152 + 16 * uint32_t(part))) add(part, m);
    }
    void unload() {  // 020AD8C4
        for (int place : {bodyPlace, 0, 1, 2}) release(place);
    }
    Figure* figure(unsigned place) {
        for (auto& f : figures)
            if (f.place == int(place)) return &f;
        return nullptr;
    }
    std::array<int32_t, 4> times(unsigned place) {
        std::array<int32_t, 4> all{};
        if (auto* f = figure(place))
            for (size_t i = 0; i < f->clips.size(); ++i) all[i] = f->clips[i].track.frame;
        return all;
    }
    void setTimes(unsigned place, const std::array<int32_t, 4>& all) {
        if (auto* f = figure(place))
            for (size_t i = 0; i < f->clips.size(); ++i) f->clips[i].track.frame = all[i];
    }

    // --- Texts. They are in the video memory at once.
    void write(const Pictures::Line& l, const Text* text) {
        std::vector<uint8_t> tiles(32 * l.columns * l.rows + 0x800);
        if (text) {
            int x = l.x;
            if (l.centered) x += (8 * l.columns - int(console.text.measure(text->data(), 0))) / 2;
            console.text.draw({tiles.data(), l.columns, l.rows, 255, 64}, text->data(), 0, uint16_t(x), uint16_t(l.y));
        }
        for (uint32_t i = 0; i < l.rows; ++i) console.put({&tiles[32u * l.columns * i], 32u * l.columns}, console.slot(l.layer) + 32 * (l.tile + 32 * i));
    }
    void write(const Pictures::Line& l, const Text& text, bool known) { write(l, known ? &text : nullptr); }
    template <size_t N>
    void spell(Pictures::Line l, const std::array<uint16_t, N>& letters, bool known) {
        if (!known) return write(l, nullptr);
        l.columns = 1;
        for (uint16_t letter : letters) write(l, {letter, 0xFFFF}, true), ++l.tile;
    }
    Text bookText(Bytes r) const {  // 02023714
        const unsigned size = r.half(62);
        return size ? Console::textOf(Console::need(console.localized, 0x7D3, r.half(60), size)) : Text{0xFFFF};
    }
    void describe(bool again) {  // 020A92D0, and the end of 020A8994
        const bool known = view.known();
        const auto r = row(view.form);
        const auto species = view.forms[view.form].species;
        const auto icon = [&] { console.put(Console::need(console.common, 0x79E, 512 * speciesTableRow(species), 512), console.slot(13) + 32 * 800); };
        if (known || !again) icon();
        if (!again) {
            const auto picture = int8_t(*console.memory.at(0x020B270C + entry + 1, 1));
            console.put(Console::need(console.localized, 0x5CE, 3072u * unsigned(picture), 3072), console.slot(13) + 32 * 704);
        }
        const auto called = Console::textOf(r, 2);
        write(Pictures::title, called, known);
        describePartTitle(known);
        spell(Pictures::height, Pictures::heightLetters(r.half(56)), known);
        spell(Pictures::weight, Pictures::weightLetters(r.half(58)), known);
        auto about = Pictures::about;
        auto name = Pictures::name;
        if (!again) about.rows = 8, name.columns = 12;
        write(about, bookText(r), known);
        write(name, called, known);
        describePartName(known, again ? 32 : 12);
        if (again) return;
        // 020AC6A0: what the nature is called
        const auto message = console.message(half(0x020B0FCC + 2 * (nature(view.form) - 1)));
        std::vector<uint8_t> tiles(2048);
        console.text.draw({tiles.data(), 32, 2, 256, 16}, message.data(), 0, 4, 2);
        for (uint32_t layer : {8u, 13u}) console.put({tiles.data(), tiles.size()}, console.slot(layer) + 32 * (layer == 8 ? 800 : 832));
    }
    std::optional<Text> partText(uint32_t at) const {
        if (!view.form || entry >= FamilyViewer::lastFamily) return {};
        const unsigned species = view.forms[view.form].species;
        const unsigned first = species >= 223 ? 132 + 3 * (species - 223) : 6 * (species % 100 - 1) + 3 * (species / 100 - 1);
        auto text = Console::textOf(Console::need(console.localized, 0x7D0, 54 * (first + view.part), 54), at);
        if (text[0] == 16 && (at == 4 || text[1] == 0xFFFF)) return {};
        return text;
    }
    void describePartTitle(bool known) {
        const auto text = partText(4);
        write(Pictures::partTitle, known && text ? &*text : nullptr);
    }
    void describePartName(bool known, uint8_t columns) {
        auto line = Pictures::partName;
        line.columns = columns;
        const auto text = partText(26);
        write(line, known && text ? &*text : nullptr);
    }
    void describePart(bool known) { describePartTitle(known), describePartName(known, 32); }

    // --- Ultimate forms
    void openSpecial() {  // 020AAA60, 020A9FEC, 020AD364 and 020A9118
        for (const auto& f : Rooms::files(Rooms::viewerOfSpecials)) put(f.number, f.to);
        const uint32_t stage = word(0x020B2734 + 4 * entry);
        std::array<bool, 3> present{};
        for (uint32_t i = 0; i < 3; ++i) {
            const uint32_t model = word(stage + 4 * i);
            present[i] = model != 0;
            if (!model) continue;
            const auto clip = [&](uint32_t k) { return std::pair<unsigned, int>{word(stage + 12 + 16 * i + 4 * k), 0}; };
            show(int(i), model, model, {clip(0), clip(1), clip(2), clip(3)}, int32_t(word(stage + 64)));
            figures.front().z = int32_t(word(stage + 68)), figures.front().size = 0;
            for (auto& c : figures.front().clips) c.track.speed = Rooms::stageSpeed;
        }
        special.emplace(present, int(word(stage + 60)));
        yaw = facing;
        const auto r = table.slice(80 * speciesTableRow(301 + entry), 80);
        const auto called = Console::textOf(r, 2), item = Console::textOf(itemRow(55 + entry), 2);
        write(Pictures::title, &called);
        write(Pictures::height, nullptr);
        std::array<uint16_t, 4> unknown;
        unknown.fill(half(0x020B1000));
        spell({12, 128, 4, 2, 0, 0, false}, unknown, true), spell(Pictures::weight, unknown, true);
        const auto about = bookText(r);
        write(Pictures::about, &about), write(Pictures::name, &called), write(Pictures::partName, &item);
    }
};

} // namespace app
