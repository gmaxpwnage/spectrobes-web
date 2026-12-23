// The player's things in the app (Seq_ItemMain, overlay 7, 02095AC4 and 020989A8): the battle items and the equipment, or the
// fossils and the minerals. The rules are in game/item_screen.hpp, the pictures in game/item_pictures.hpp.
#pragma once

#include "../game/item_pictures.hpp"
#include "../game/item_screen.hpp"
#include "list_view.hpp"

namespace app {

class ItemsScreen : public ListView {
public:
    ItemsScreen(Console& c, Storage& s, bool findings) : ListView(c, s, 100, 0x11F10), state(field_save::read(s)), rules(state, findings) {
        loadPage();
        putLower();
        for (const auto& f : Pictures::sharedFiles) put(unsigned(f.number), unsigned(f.slot));
        clear(Pictures::name);
        rest();
        c.put(Console::need(c.localized, unsigned(Pictures::lowerFiles(list())[1])), c.slot(12));
        title(), draw(), drawTabs(tabTable, view.tab, 2);
        look();
        host.callback = [this](uint32_t callback, Sprite& sprite) {
            const auto read = [this](uint32_t at) { return word(at); };
            if (callback == 0x02096F74) Pictures::placeTab(sprite, view, read);
            else Pictures::update(callback, sprite, view, read, *this);
        };
        for (uint32_t tab : {0x020E2D18u, 0x020E2D00u, 0x020E2B08u, 0x020E2C04u}) c.memory.writeWord(tab, 0x02096F74);
        addAll(Pictures::sprites(list(), 0));
        moving = false;
        c.sound(0, 2);
        c.blank();
    }
    bool toField() const { return rules.leavesField(); }  // else back to the Mobile

    // What the sprites tell
    void sound(int number) { console.sound(1, unsigned(number)); }
    void scrolled() { rules.scrollTo(view.scroll), scrollLayers(view.scroll), draw(); }
    void turned() {
        rules.turnTo(ItemScreen::List(view.list), state);
        if (list() == Pictures::equipment) showPlayer();
        else if (list() == Pictures::items) release(suit), release(gear);
        loadPage();
        if (list() < Pictures::fossils) putLower();
        rest();
        title(), scrollLayers(0), drawTabs(tabTable, view.tab, 2), draw(), count();
    }

private:
    using Pictures = ItemPictures;
    using Step = ItemScreen::Step;
    enum Place { suit, gear, thing };
    static constexpr uint32_t tabTable = 0x020E2B74, bubbleCells = 0x020D6C58, team = 0x1124;

    map::Save state;
    ItemScreen rules;
    Pictures::View view;
    Bytes row;  // of the entry in hand

    int list() const { return int(rules.list()); }
    Goods goods() const {
        constexpr Goods all[]{Goods::battleItem, Goods::gear, Goods::fossil, Goods::mineral};
        return all[list()];
    }
    unsigned id(int entry) const { return entry >= 0 && entry < 99 ? unsigned(rules.entries()[unsigned(entry)].id) : 0; }
    int kind(unsigned id) const { return list() == Pictures::fossils ? 0 : list() == Pictures::minerals ? mineralKind(id) : itemKind(id); }

    // --- Rules
    bool act() override {
        const int before = rules.selected();
        const auto message = rules.message();
        const auto step = rules.step();
        const bool hadSave = step == Step::ask || (rules.pen() == ItemScreen::Pen::entry && pen.released);
        std::array<uint16_t, 8> health;
        for (unsigned i = 0; i < 8; ++i) health[i] = hp(i);
        bool wakes = false;
        rules.act(pen, state, [&](int item) {
            const auto use = ItemUse::decode(Console::need(console.localized, 0x7CB), unsigned(item));
            wakes = use.health == ItemUse::revive;
            return use;
        }, [this](auto sound) { console.sound(1, unsigned(sound)); });
        if (hadSave) field_save::write(save, state);
        for (unsigned i = 0; i < 8; ++i) {
            const int more = hp(i) - health[i];
            if (more <= 0) continue;
            view.healed[i] = {60, more};
            if (wakes) view.sparkle[i] = 1;
        }
        const int now = rules.selected();
        const bool leaves = rules.step() == Step::leave;
        if (before < 0 && now >= 0) take(now);
        if (message != ItemScreen::Message::none && rules.step() == Step::choose) clear(Pictures::question);
        if (before >= 0 && now < 0) putBack();
        if (rules.message() != message && rules.message() != ItemScreen::Message::none) ask();
        if (list() < Pictures::fossils) yaw = uint16_t(yaw + Pictures::turning);
        look();
        return !leaves;
    }
    bool closing() override {
        rules.act(pen, state, [](int) { return ItemUse{}; }, [this](auto sound) { console.sound(1, unsigned(sound)); });
        return rules.step() != Step::closed;
    }
    uint16_t hp(unsigned member) const { return member ? state.vitals[member - 1].hp : state.party.hp; }
    // What the sprites see
    void look() {
        view.list = list(), view.pen = int(rules.pen()), view.selected = rules.selected();
        view.step = rules.step() == Step::leave ? rules.leavesField() : int(rules.step());
        view.yes = rules.yes(), view.bubbleX = rules.bubbleX(), view.bubbleY = rules.bubbleY();
        view.scroll = rules.scroll(), view.tabDelay = rules.tabDelay();
        view.pressed = pen.pressed, view.x = pen.x, view.y = pen.y;
        if (view.selected >= 0) {
            const auto& e = rules.entries()[unsigned(view.selected)];
            view.count = e.count, view.quality = e.quality, view.customPart = e.customPart;
        }
        for (unsigned i = 0; i < 8; ++i)
            view.team[i] = {!i || species(i), hp(i), i ? state.vitals[i - 1].maxHp : state.maxHp};
        count();
    }
    void count() {
        if (list() != Pictures::fossils) return;
        view.fossilCount = int(rules.size());
        for (unsigned i = 0; i < view.parts.size(); ++i) view.parts[i] = rules.entries()[i].customPart;
    }

    // --- Pages
    void loadPage() {  // 0209860C, 02098518, 02098404 and 02098310
        const auto& f = Pictures::files[unsigned(list())];
        put(unsigned(f[0]), 0), stream(unsigned(f[1]), 6), put(unsigned(f[2]), 15), put(unsigned(f[3]), 16), put(unsigned(f[4]), 17);
        if (list() == Pictures::fossils) std::memset(console.memory.at(console.slot(16) + 1152, 384), 0, 384);
    }
    void putLower(int as) {
        const auto f = Pictures::lowerFiles(as);
        put(unsigned(f[0]), 1), stream(unsigned(f[1]), 12);
    }
    void putLower() { putLower(list()); }
    // The page while nothing is in hand
    void rest() {
        if (list() == Pictures::fossils) return;
        clear(Pictures::description);
        if (list() == Pictures::items) return showTeam();
        for (uint32_t line : {6u, 9u, 12u}) putTrait({0, 0, 0}, line);
    }
    void title() { write(Pictures::title, console.message(unsigned(word(0x020D6298 + 4 * uint32_t(list()))))); }
    void draw() {
        drawList(Pictures::patterns, rules.scroll(), rules.selected(), goods(), [this](int entry) { return id(entry); },
                 [this](int entry) { return Pictures::palette(list(), entry, int(rules.size()), kind(id(entry))); });
    }
    void putTrait(const std::vector<uint16_t>& tiles, uint32_t line) {  // They end in column 6.
        for (uint32_t i = 0; i < tiles.size(); ++i)
            console.memory.writeHalf(console.slot(15) + 2 * (32 * line + 7 - uint32_t(tiles.size()) + i), tiles[i]);
    }

    void take(int entry) {  // 020996F0
        const unsigned number = id(entry);
        scrollLayers(rules.scroll());
        constexpr unsigned files[]{0x7CB, 0x7CB, 0x7CD, 0x7CE};
        const uint32_t size = list() == Pictures::fossils ? 32 : 80;
        row = Console::need(console.localized, files[list()], size * (list() == Pictures::fossils ? number - 501 : number - 1), size);
        view.leavesField = view.heals = false;
        if (list() < Pictures::fossils) view.leavesField = row.half(76) >> 7 & 1, view.heals = row.half(76) >> 5 & 1;
        if (list() == Pictures::items) {
            putLower(Pictures::equipment);
            const auto& f = Pictures::files[Pictures::equipment];
            put(unsigned(f[0]), 0), stream(unsigned(f[1]), 6), put(unsigned(f[3]), 16), put(unsigned(f[4]), 17);
        }
        if (list() != Pictures::fossils) write(Pictures::description, about(list() == Pictures::minerals ? 0x7CF : 0x7CC, row));
        if (list() == Pictures::equipment || list() == Pictures::minerals) {
            putTrait(Pictures::trait(int16_t(row.half(64))), 6);
            putTrait(Pictures::trait(int16_t(row.half(60))), 9);
            putTrait(Pictures::trait(int16_t(row.half(62))), 12);
        }
        if (list() == Pictures::equipment) {  // 0209BFEC
            const unsigned flags = row.half(76);
            if (flags >> 12 & 1) release(suit), showWorn(suit, row, Pictures::playerPlace.y);
            else if (flags >> 9 & 7) release(gear), showWorn(gear, row, Pictures::playerPlace.y);
        } else {
            const auto m = Pictures::model(list(), int(number));
            show(thing, unsigned(m.model), unsigned(m.texture), {{unsigned(std::max(m.clip, 0)), 0}}, 0);
        }
        moving = list() == Pictures::minerals;
        showBubble(goods(), number, unsigned(kind(number)), bubbleCells);
        write(Pictures::bubble, Console::textOf(row, 2));
        write(Pictures::name, Console::textOf(row, list() == Pictures::fossils ? 2 : 24));
        draw();
    }
    void putBack() {  // 02099AAC
        release(thing);
        if (list() == Pictures::equipment) showPlayer();
        clear(Pictures::name);
        if (list() == Pictures::items) {
            const auto& f = Pictures::files[Pictures::items];
            putLower(Pictures::items);
            put(unsigned(f[0]), 0), stream(unsigned(f[1]), 6), put(unsigned(f[3]), 16), put(unsigned(f[4]), 17);
        }
        rest();
        draw();
    }
    void showPlayer() {  // 0209BFEC
        release(suit), release(gear);
        showWorn(suit, itemRow(state.party.equipment), Pictures::playerPlace.y);
        showWorn(gear, itemRow(state.gear[0]), Pictures::playerPlace.y);
    }

    void ask() {  // 0209B23C and 0209B3A8
        using Message = ItemScreen::Message;
        const auto shown = rules.message();
        if (shown == Message::useless) name = Console::textOf(row, 2), console.text.names[0] = name.data();
        const unsigned number = shown == Message::leaveField ? 0x4D2 : shown == Message::useless ? 0x4D5 : shown == Message::discard ? 0x4D6 : 0x4D9;
        const auto& p = Pictures::question;
        if (rules.step() == Step::tell) return write(p, console.message(number));
        const auto yes = console.message(number + 1), no = console.message(number + 2);
        const auto at = [this](const Text& text, int middle) { return list_screen::centered(middle, console.text.measure(text.data(), 0)); };
        write(p, {{console.message(number), p.x, p.y}, {yes, at(yes, Pictures::answers[0]), Pictures::answerLine}, {no, at(no, Pictures::answers[1]), Pictures::answerLine}});
    }
    Text name;

    // --- The team, 02099C5C
    uint32_t record(unsigned member) const { return team + 64 * (member - 1); }
    uint16_t species(unsigned member) const { return save.half(record(member)); }
    void showTeam() {
        const uint32_t map = console.slot(16);
        const auto numbers = [&](int value, int column, int line) {
            const auto tiles = Pictures::health(value);
            for (int i = 0; i < 3; ++i) console.memory.writeHalf(map + 2 * uint32_t(32 * line + column - 2 + i), tiles[unsigned(i)]);
        };
        for (unsigned i = 0; i < 8; ++i) {
            const unsigned number = i ? species(i) : 0;
            const Pictures::View::Member m{!i || number, uint16_t(!i || number ? hp(i) : 0), uint16_t(!i ? state.maxHp : number ? state.vitals[i - 1].maxHp : 0)};
            const int element = i ? Console::need(console.localized, 0x7D2).half(80 * speciesTableRow(number) + 78) & 7 : 0;
            const auto card = Pictures::card(int(i), m, element);
            numbers(m.health, card.column + 10, card.line + 3), numbers(m.maximum, card.column + 14, card.line + 3);
            const Panel name{6, uint16_t(card.name), 1, 6, 0, 2, 0, 0};
            if (!i) write(name, console.message(0x44B));
            else if (number) write(name, Console::textOf({&save.state[record(i) + 32], 32}));
            else clear(name);
            const uint32_t portrait = panel({6, uint16_t(card.portrait), 4, 4, 0, 0, 0, 0});
            putPart(console.common, i ? 0x79E : 0x799, i ? speciesTableRow(number) : 0, 512, portrait);
            console.queue.push_back({portrait, console.slot(6) + 32 * uint32_t(card.portrait), 512});
            if (!i) continue;
            for (int k = 0; k < 36; ++k) {
                const uint32_t cell = map + 2 * uint32_t(32 * (card.line + k / 6) + card.column + k % 6);
                console.memory.writeHalf(cell, uint16_t((half(cell) & 0xFFF) | card.palette << 12));
            }
        }
        putPart(console.common, 0x79F, 0, 32, console.slot(0) + 256);
        putPart(console.common, 0x7A4, 0, 4 * 32, console.slot(0) + 288);
    }
};

} // namespace app
