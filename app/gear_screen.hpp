// The equipment in the app (ASUE, overlay 7, 020A26A0 and 020A419C): what the player wears, the attacks they hold and the
// Ultimate form. The rules are in game/equipment_screen.hpp, the pictures in game/equipment_pictures.hpp.
#pragma once

#include "../game/equipment_pictures.hpp"
#include "../game/equipment_screen.hpp"
#include "../game/item_pictures.hpp"
#include "list_view.hpp"

namespace app {

class GearScreen : public ListView {
public:
    GearScreen(Console& c, Storage& s) : ListView(c, s, 60, 0x11E10), state(field_save::read(s)), rules(state, Console::need(c.localized, 0x7CB)) {
        turnPage(false);
        for (const auto& f : Pictures::sharedFiles) {
            put(unsigned(f.number), unsigned(f.slot));
            if (f.slot == 19 && rules.tabs() < 6) copy(Pictures::withoutUltimate[1]);
        }
        title(), draw(), tabs(), showWorn();
        look();
        host.callback = [this](uint32_t callback, Sprite& sprite) {
            const auto read = [this](uint32_t at) { return word(at); };
            if (callback == 0x020A3318) Pictures::placeTab(sprite, view, read);
            else Pictures::update(callback, sprite, view, read, *this);
        };
        for (uint32_t tab : {0x020E45D0u, 0x020E4654u, 0x020E466Cu, 0x020E4690u, 0x020E46B4u, 0x020E46D8u}) c.memory.writeWord(tab, 0x020A3318);
        addAll(Pictures::sprites(false, rules.tabs() == 6));
        dressUp();
        c.sound(0, 2);
        c.blank();
    }

    // What the sprites tell
    void sound(int number) { console.sound(1, unsigned(number)); }
    void scrolled() { rules.scrollTo(view.scroll), scrollLayers(view.scroll), draw(); }
    void turned() {
        rules.turnTo(Slot(view.slot), state);
        look();
        dressUp(), title(), scrollLayers(0), tabs(), draw();
    }

private:
    using Pictures = EquipmentPictures;
    using Slot = EquipmentScreen::Slot;
    using Step = EquipmentScreen::Step;
    enum Place { body, held };
    static constexpr uint32_t tabTable = 0x020E46E4, titles = 0x020D902C, bubbleCells = 0x020D9140;

    map::Save state;
    EquipmentScreen rules;
    Pictures::View view;

    int slot() const { return int(rules.slot()); }
    Goods goods() const { return slot() < Pictures::item ? Goods::gear : Goods::battleItem; }
    unsigned id(int entry) const { return entry >= 0 && entry < int(rules.entries().size()) ? unsigned(rules.entries()[unsigned(entry)].id) : 0; }

    // --- Rules
    bool act() override {
        const int before = rules.selected();
        const bool lets = rules.pen() == EquipmentScreen::Pen::entry && pen.released;
        rules.act(pen, state, [&](auto sound) {
            console.sound(1, unsigned(sound));
            if (lets && sound == EquipmentScreen::Sound::accept) view.changed = 60;
        });
        const bool leaves = rules.step() == Step::leave;
        if (lets) field_save::write(save, state);
        const int now = rules.selected();
        look();
        if (before < 0 && now >= 0) take(now);
        if (before >= 0 && now < 0) turnPage(false), draw(), dressUp(), showWorn();
        yaw = uint16_t(yaw + Pictures::turning);
        return !leaves;
    }
    bool closing() override {
        rules.act(pen, state, [this](auto sound) { console.sound(1, unsigned(sound)); });
        return rules.step() != Step::closed;
    }
    // What the sprites see
    void look() {
        view.slot = view.tab = slot(), view.pen = int(rules.pen()), view.worn = rules.worn(), view.selected = rules.selected();
        view.count = view.selected >= 0 ? rules.entries()[unsigned(view.selected)].count : 0;
        view.ultimates = rules.tabs() == 6;
        view.bubbleX = rules.bubbleX(), view.bubbleY = rules.bubbleY();
        view.scroll = rules.scroll(), view.limit = Pictures::limit(slot()), view.tabDelay = rules.tabDelay();
        view.pressed = pen.pressed, view.x = pen.x, view.y = pen.y;
    }

    // --- Pages
    void turnPage(bool entry) {  // 020A4AD0 and 020A4CEC
        // Both keep their tiles in layer 5, each in its own part of the memory.
        above.layers[1] = entry ? 0x1D08 : 0x1D00;
        console.memory.writeWord(Console::layers + 28 * 5, entry ? 0x06008000 : 0x06000000);
        const auto f = Pictures::pageFiles(entry);
        put(unsigned(f[0]), 0), stream(unsigned(f[1]), 5);
        if (entry) stream(unsigned(Pictures::moreTiles), 6);
        put(unsigned(f[2]), 15), put(unsigned(f[3]), 16), put(unsigned(f[4]), 17);
        if (entry && slot() >= Pictures::item)
            for (const auto& b : Pictures::cleared)
                for (int i = 0; i < b.lines; ++i)
                    std::memset(console.memory.at(console.slot(unsigned(b.layer)) + 2 * uint32_t(32 * (b.line + i) + b.column), 2u * unsigned(b.columns)), 0, 2u * unsigned(b.columns));
        if (!entry && rules.tabs() < 6) copy(Pictures::withoutUltimate[0]);
        put(unsigned(f[5]), 1), stream(unsigned(f[6]), 12);
        if (entry) return;
        uint32_t to = console.slot(1) + 480;
        int tile = half(0x020D8B06) & 0x3FF, number = state.party.selectedItem;
        for (uint16_t place = 0xFFFE; place; ++place) {
            const uint32_t icon = panel({12, place, 4, 4, 0, 0, 0, 0});
            putColors(Goods::battleItem, unsigned(itemKind(unsigned(number))), 1, to);
            putIcon(Goods::battleItem, unsigned(number), icon);
            console.queue.push_back({icon, console.slot(12) + 32 * uint32_t(tile), 512});
            to -= 32, tile = half(0x020D8B3E) & 0x3FF, number = state.ultimate;
        }
    }
    void copy(const Pictures::Copy& c) {
        const uint32_t map = console.slot(unsigned(c.layer));
        for (int i = 0; i < c.lines; ++i)
            for (int k = 0; k < c.columns; ++k)
                console.memory.writeHalf(map + 2 * uint32_t(32 * (c.toLine + i) + c.toColumn + k), half(map + 2 * uint32_t(32 * (c.line + i) + c.column + k)));
    }
    void title() { write(Pictures::title, console.message(unsigned(word(titles + 4 * uint32_t(slot()))))); }
    void tabs() { drawTabs(tabTable, view.tab, int(rules.tabs())); }
    void draw() {
        drawList(Pictures::patterns, rules.scroll(), rules.selected(), goods(), [this](int entry) { return id(entry); },
                 [this](int entry) { return Pictures::palette(itemKind(id(entry))); });
    }

    // The page of an entry, 020A48BC
    void take(int entry) {
        const unsigned number = id(entry);
        const auto row = itemRow(number);
        scrollLayers(rules.scroll());
        turnPage(true);
        if (slot() < Pictures::item) {
            const int at[]{64, 60, 62};
            for (uint32_t i = 0; i < 3; ++i) {
                const auto tiles = Pictures::small(int16_t(row.half(size_t(at[i]))));
                for (uint32_t k = 0; k < tiles.size(); ++k) console.memory.writeHalf(console.slot(15) + 2 * (32 * (6 + 3 * i) + 6 - k), tiles[k]);
            }
        }
        dressUp();
        write(Pictures::description, about(0x7CC, row));
        showBubble(goods(), number, unsigned(itemKind(number)), bubbleCells);
        write(Pictures::bubbleName, Console::textOf(row, 2));
        write(Pictures::name, Console::textOf(row, 24));
        draw();
    }

    // The first page: what the player wears and what it adds, 020A5F2C
    void showWorn() {
        const auto number = [this](const Pictures::Number& n) {
            Pictures::draw(n, [this](int column, int line, uint16_t tile) { console.memory.writeHalf(console.slot(15) + 2 * uint32_t(32 * line + column), tile); });
        };
        constexpr size_t adds[]{62, 60, 68, 64};
        for (int i = 0; i < 6; ++i) {
            if (const unsigned worn = EquipmentScreen::worn(state, Slot(i))) {
                const auto row = itemRow(worn);
                write(Pictures::wornName(i), Console::textOf(row, 2));
                if (i < 4) number(Pictures::bonus(i, i == 2 ? int16_t(row.half(adds[i])) : row.half(adds[i])));
            } else
                for (const auto& dashes : Pictures::empty(i, rules.tabs() == 6))
                    Pictures::draw(dashes, [this](int column, int line, uint16_t tile) { console.memory.writeHalf(console.slot(15) + 2 * uint32_t(32 * line + column), tile); });
        }
        const auto stats = rules.stats(state);
        for (const auto& n : Pictures::totals(int(save.word(0x12E4)), stats.health, stats.attack, stats.defense, console.rank(save.half(0x10EE)))) number(n);
    }

    void dressUp() {  // 020A6F60 and 020A66DC
        release(held), release(body);
        const std::array<uint8_t, 4> gear{state.gear[0], state.gear[1], state.gear[2], state.party.equipment};
        const auto shown = Pictures::shown(slot(), gear, int(id(rules.selected())));
        if (shown.battleItem) {
            const auto m = ItemPictures::model(ItemPictures::items, shown.held);
            return show(held, unsigned(m.model), unsigned(m.texture), {}, Pictures::modelY(shown));
        }
        ListView::showWorn(body, itemRow(unsigned(shown.body)), Pictures::modelY(shown));
        ListView::showWorn(held, itemRow(unsigned(shown.held)), Pictures::modelY(shown));
    }
};

} // namespace app
