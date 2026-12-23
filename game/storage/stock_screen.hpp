// The stored Spectrobes and the custom parts in the app (Seq_SpeNameSel, overlay 7, 0209CB8C and 0209EEF8). The rules are in
// game/storage/spectrobe_list.hpp, the pictures in game/storage/spectrobe_list_pictures.hpp.
#pragma once

#include "spectrobe_list.hpp"
#include "spectrobe_list_pictures.hpp"
#include "../items/list_view.hpp"

namespace app {

class StockScreen : public ListView {
public:
    using Purpose = SpectrobeList::Purpose;
    StockScreen(Console& c, Storage& s, Purpose what, bool returns = false)
        : ListView(c, s, 100, 0x11F10), purpose(int(what)), owned(s.collection()), table(Console::need(c.localized, 0x7D2)), rules(what, owned, table) {
        // 0209ED28
        above.control = parts() ? 0x11D18 : 0x11918, above.layers = {0x1C02, 0x1D00, 0x5E01, 0x5F03};
        c.placeLayers(above, below);
        world.camera.lens.scale = 4096;
        if (parts()) for (const auto& f : Pictures::partFiles) put(unsigned(f.number), unsigned(f.slot));
        else c.put(Console::need(c.localized, Pictures::marksFile), c.slot(5) + 32 * Pictures::marksTile), openPage(false);
        for (const auto& f : Pictures::sharedFiles) put(unsigned(f.number), unsigned(f.slot));
        write(Pictures::title, c.message(parts() ? 0x440 : 0x43F));
        draw(), clear(Pictures::question);
        look();
        host.callback = [this](uint32_t callback, Sprite& sprite) {
            const auto read = [this](uint32_t at) { return word(at); };
            if (callback == 0x0209DA38) Pictures::placeTab(sprite, view, read);
            else Pictures::update(callback, sprite, view, read, *this);
        };
        if (!parts()) for (uint32_t tab : {0x020E3C4Cu, 0x020E3D24u, 0x020E3B38u, 0x020E3BECu}) c.memory.writeWord(tab, 0x0209DA38);
        addAll(Pictures::sprites(purpose));
        if (returns) c.sounds().stop(0);  // 0209CD1C: from looking at one
        c.sound(0, 2);
        c.blank();
    }
    // The place in the storage of the Spectrobe to look at. Without one the way goes back to the laboratory.
    std::optional<unsigned> opens() const { return rules.opensViewer() ? std::optional<unsigned>(rules.entries()[unsigned(rules.selected())]) : std::nullopt; }

    // What the sprites tell
    void sound(int number) { console.sound(1, unsigned(number)); }
    void scrolled() { rules.scrollTo(view.scroll), scrollLayers(view.scroll), draw(); }
    void turned() { rules.turnTo(SpectrobeList::Order(view.order), owned), draw(); }

private:
    using Pictures = SpectrobeListPictures;
    using Step = SpectrobeList::Step;
    struct Entry { int species = 0, element = 0, color = 0, part = 0, number = 0; };
    enum Place { body, pieces };
    static constexpr uint32_t bubbleCells = 0x020D8474, pageCells = 0x020D8538, team = 0x1124, question = 0x600;

    int purpose;
    Collection owned;
    Bytes table;
    SpectrobeList rules;
    Pictures::View view;

    bool parts() const { return purpose == Pictures::parts; }
    Bytes row(unsigned species) const { return table.slice(80 * speciesTableRow(species), 80); }
    Bytes partRow(unsigned number) const { return Console::need(console.localized, 0x7D0, 54 * number, 54); }
    Entry entry(int i) const {
        Entry e;
        if (i < 0 || i >= int(rules.entries().size())) return e;
        const unsigned place = rules.entries()[unsigned(i)];
        if (parts()) {
            const auto r = partRow(place);
            e.species = r.half(2), e.part = r.half(52) >> 1 & 3, e.number = owned.partCounts[place];
        } else {
            const auto& r = owned.stored[place];
            e.species = r.species, e.color = r.color, e.part = r.part(), e.number = r.level;
        }
        e.element = row(unsigned(e.species)).half(78) & 7;
        return e;
    }

    // --- Rules
    bool act() override {
        const int before = rules.selected();
        const auto step = rules.step();
        const bool lets = step == Step::ask;
        SpectrobeList::Input in;
        static_cast<list_screen::Input&>(in) = pen;
        in.held = down || shoulder;
        SpectrobeList::Team members;
        std::memcpy(members.data(), &save.state[team], sizeof members);
        const auto count = rules.entries().size();
        rules.act(in, owned, members, save.flag(162), [this](auto sound) { console.sound(1, unsigned(sound)); });
        if (lets && rules.entries().size() != count) save.keep(owned), std::memcpy(&save.state[team], members.data(), sizeof members);
        const int now = rules.selected();
        if (before < 0 && now >= 0) take(now);
        if (step == Step::choose && rules.step() == Step::ask) ask(true);
        if (step == Step::choose && rules.step() == Step::tell) ask(false);
        if (before >= 0 && now < 0) putBack(step != Step::choose);
        if (!parts()) yaw = uint16_t(yaw + Pictures::turning);
        look();
        return rules.step() != Step::leave;
    }
    bool closing() override {
        SpectrobeList::Team members;
        rules.act({}, owned, members, false, [this](auto sound) { console.sound(1, unsigned(sound)); });
        return rules.step() != Step::closed;
    }
    void look() {
        view.purpose = purpose, view.pen = int(rules.pen()), view.selected = rules.selected();
        view.step = rules.step() == Step::leave ? 0 : int(rules.step());
        view.order = int(rules.order()), view.count = int(rules.entries().size());
        view.yes = rules.yes(), view.bubbleX = rules.bubbleX(), view.bubbleY = rules.bubbleY();
        view.scroll = rules.scroll(), view.limit = rules.limit(), view.tabDelay = rules.tabDelay();
        view.pressed = pen.pressed, view.held = down, view.shoulder = shoulder, view.x = pen.x, view.y = pen.y;
        if (parts()) for (int i = 0; i < std::min(view.count, int(view.partKinds.size())); ++i) view.partKinds[unsigned(i)] = uint8_t(entry(i).part);
        if (view.selected < 0) return;
        const auto e = entry(view.selected);
        const auto r = row(unsigned(e.species));
        view.species = e.species, view.number = e.number, view.partKind = e.part, view.traits = r.half(78);
        for (unsigned i = 0; i < 4; ++i) view.ratings[i] = int8_t(r.data[70 + i]);
    }

    // --- Pages
    void openPage(bool grown) {  // 0209FBC0 and 0209FCE4
        const auto f = Pictures::pageFiles(grown);
        put(unsigned(f[0]), 0), stream(unsigned(f[1]), 5), stream(unsigned(f[2]), 5, 576);
        for (unsigned i = 0; i < 3; ++i) put(unsigned(f[3 + i]), 15 + i);
    }
    void draw() {
        drawList(Pictures::patterns, rules.scroll(), rules.selected(), Goods::spectrobe, [this](int i) { return unsigned(entry(i).species); },
                 [this](int i) { return Pictures::palette(i < int(rules.entries().size()), entry(i).element); });
    }
    void take(int number) {
        scrollLayers(rules.scroll());
        above.control |= question;
        yaw = 0;
        const auto e = entry(number);
        const auto about = row(unsigned(e.species));
        if (parts()) {  // 0209FA64 and 020A16CC
            const auto name = Console::textOf(partRow(rules.entries()[unsigned(number)]), 4);
            write(Pictures::bubbleText, name), write(Pictures::partName, name), write(Pictures::partOwner, Console::textOf(about, 2));
        } else {
            show(owned.stored[rules.entries()[unsigned(number)]], about);
        }
        const auto model = [this](uint32_t at) { return half(at); };
        const uint32_t record = word(0x020837F4 + 4 * speciesTableRow(unsigned(e.species)));
        const auto size = int32_t(word(0x0206F1DC + 4 * speciesTableRow(unsigned(e.species))));
        int place = 0;
        for (const auto& m : Pictures::models(purpose, record, e.part, [this](uint32_t at) { return word(at); })) {
            const auto clip = [&](uint32_t i) { return std::pair<unsigned, int>{model(m.row + 16 + 2 * i), int16_t(model(m.bones + 2 * i))}; };
            ListView::show(place++, model(m.row), model(m.row + 2 + 2 * uint32_t(e.color)), {clip(0), clip(1), clip(2), clip(3)}, m.y);
            figures.front().size = size;
        }
        showBubble(Goods::spectrobe, unsigned(e.species), unsigned(e.element - 1), bubbleCells);
        showBubble(Goods::spectrobe, unsigned(e.species), unsigned(e.element - 1), pageCells, 12, 1);
        draw();
    }
    void show(const SpectrobeRecord& r, Bytes about) {  // 0209FAC8
        openPage(r.species >= 101);
        if (r.species >= 101) describe(about);
        const auto name = Console::textOf({reinterpret_cast<const uint8_t*>(r.name.data()), 32});
        write(Pictures::bubbleName, name), write(Pictures::name, name);
        write(Pictures::species, Console::textOf(about, 2));
        const unsigned base = r.species < 100 ? 0 : r.species >= 223 ? 132 + 3 * (r.species - 223u) : 6 * (r.species % 100 - 1u) + 3 * (r.species / 100 - 1u);
        write(Pictures::part, Console::textOf(partRow((base & 255) + r.part()), 26));
        clear(Pictures::friendName);
        for (const auto& other : owned.stored)
            if (r.friendNumber && other.number == r.friendNumber) {
                write(Pictures::friendName, Console::textOf({reinterpret_cast<const uint8_t*>(other.name.data()), 32}));
                break;
            }
        struct Shown { int species, level, health, maximum, attack, defense; } shown{r.species, r.level, r.hp, r.maxHp, r.attack, r.defense};
        for (const auto& n : Pictures::numbers(shown, about.data[68], about.data[69]))
            Pictures::draw(n, [&](int column, int line, uint16_t v) { console.memory.writeHalf(console.slot(15) + 2 * uint32_t(32 * line + column), v); });
    }
    void describe(Bytes about) {  // 020A11C8: a text of 24 by 8 tiles on three sprites
        constexpr uint32_t columns = Pictures::descriptionColumns, lines = Pictures::descriptionLines;
        const uint32_t to = panel({12, 0xFFFE, lines, columns, 0, 0, 0, 0});
        std::memset(console.memory.at(to, 32 * columns * lines), 0, 32 * columns * lines);
        console.text.spacing[0] = 0;
        if (const unsigned size = about.half(66)) console.write(to, Console::textOf(Console::need(console.localized, 0x7D3, about.half(64), size)), {0, columns, lines, 0, 0});
        console.text.spacing[0] = 2;
        for (uint32_t block = 0; block < 3; ++block)
            for (uint32_t line = 0; line < lines; ++line)
                console.queue.push_back({to + 32 * (columns * line + 8 * block), console.slot(12) + 32 * uint32_t(Pictures::descriptionTile(int(line), int(block))), 256});
    }
    void putBack(bool asked) {
        if (asked) clear(Pictures::question);
        above.control &= parts() ? ~0x200u : ~question;
        while (!figures.empty()) release(figures.front().place);
        draw();
    }
    void ask(bool choice) {  // 020A0F50 and 020A0DE4
        const auto& p = Pictures::question;
        if (!choice) return write(p, console.message(0x4D0));
        const auto yes = console.message(0x4CC), no = console.message(0x4CD);
        const auto at = [this](const Text& text, int middle) { return list_screen::centered(middle, console.text.measure(text.data(), 0)); };
        write(p, {{console.message(0x4CB), p.x, p.y}, {yes, at(yes, Pictures::answers[0]), Pictures::answerLine}, {no, at(no, Pictures::answers[1]), Pictures::answerLine}});
    }
};

} // namespace app
