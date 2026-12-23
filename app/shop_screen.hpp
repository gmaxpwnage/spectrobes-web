// The four shops in the app (Seq_Shop_item, _tool, _equi and _mine, overlay 3: 02098864, 0209A6F0, 0209C558 and 0209F72C).
// The rules are in game/shop.hpp, the pictures in game/shop_pictures.hpp, the files and models in game/shop_rooms.hpp.
#pragma once

#include "../game/money_counter.hpp"
#include "../game/shop.hpp"
#include "../game/shop_pictures.hpp"
#include "../game/shop_rooms.hpp"
#include "book_screen.hpp"
#include "list_view.hpp"

namespace app {

class ShopScreen : public ListView {
public:
    ShopScreen(Console& c, Storage& s, ShopKind k)
        : ListView(c, s, k == ShopKind::tools || k == ShopKind::equipment ? 64 : 32, 0x11F00, 3,
                   k == ShopKind::items ? 0x40000 : 0x20000, k == ShopKind::items ? 0x10000 : 0x8000),
          kind(k), state(field_save::read(s)), money(int32_t(s.word(moneyAt))), rules(k), counter(money) {
        prepare();
        for (const auto& f : Rooms::files(Rooms::Room(k))) {
            if (f.to < 28) put(f.number, f.to);
            else c.put(Console::need(c.localized, f.number), f.to);
        }
        above.offsets[5] = 4;
        const auto blend = Rooms::blend(Rooms::Room(k));
        above.blend = blend.layers, above.blendAlpha = blend.weights;
        struct Colors { Goods goods; uint8_t first, count; };
        const auto colors = std::array<Colors, 4>{{{Goods::battleItem, 1, 1}, {Goods::battleItem, 1, 4}, {Goods::gear, 0, 4}, {Goods::mineral, 0, 5}}}[unsigned(k)];
        for (unsigned slot : {2u, 3u}) putColors(colors.goods, colors.first, colors.count, c.slot(slot) + 32 * 11);
        fill();
        data = c.memory.allocate(9984);
        look();
        if (kind == ShopKind::equipment) {
            wear(), figures.reserve(3);
            show(player, Rooms::player.model, Rooms::player.texture, {{Rooms::player.clip, 0}}, playerPlace);
            for (auto& f : figures) f.size = playerSize;
            for (int i : {0, 1}) showPiece(i, gear(i ? 3 : 0));
        }
        if (kind == ShopKind::minerals) listMinerals();
        scrollList();

        pictures.screen = bookHost(c).pictures.screen;
        auto& m = c.memory;
        pictures.blank = pictures.erase = [&m](uint32_t to, unsigned bytes) { std::memset(m.at(to, bytes), 0, bytes); };
        pictures.move = pictures.show = [&m](uint32_t from, uint32_t to, unsigned bytes) { m.copy(from, to, bytes); };
        pictures.width = [this](uint32_t text, unsigned font) {
            return int(console.text.measure(Console::line([&](unsigned i) { return half(text + 2 * i); }).data(), font));
        };
        pictures.messageWidth = [this](unsigned message) { return int(console.text.measure(console.message(message).data(), 0)); };
        pictures.icon = [this](shops::ShopHost::Icons which, uint16_t id, uint32_t layer, unsigned tile) {
            using Icons = shops::ShopHost;
            putIcon(which == Icons::items ? Goods::battleItem : which == Icons::equipment ? Goods::gear : Goods::mineral, id, console.slot(layer) + 32 * tile);
        };
        pictures.palette = [this](unsigned layer, unsigned at, unsigned palette) {
            for (uint32_t i = 0; i < 16; ++i) {
                const uint32_t cell = console.slot(layer) + 2 * (at + i % 4 + 32 * (i / 4));
                console.memory.writeHalf(cell, uint16_t(palette << 12 | (half(cell) & 0xFFF)));
            }
        };
        host.windowCommand = [known = host.windowCommand](uint32_t command, Window& w) { return command == 0x02097F34 || known(command, w); };  // the text of a question goes
        host.callback = [this](uint32_t callback, Sprite& s) { runSprite(callback, s); };
        host.windowCallback = [this](uint32_t callback, Window& w) { runWindow(callback, w); };
        switch (kind) {
            case ShopKind::items: place(shops::itemSprites, shops::itemWindows); break;
            case ShopKind::tools: place(shops::toolSprites, shops::toolWindows); break;
            case ShopKind::equipment: place(shops::equipmentSprites, shops::equipmentWindows); break;
            case ShopKind::minerals: place(shops::mineralSprites, shops::mineralWindows); break;
        }
        moving = kind == ShopKind::minerals;
        rules.sound = [this](int number) { console.sound(1, unsigned(number)); };
        c.sound(0, kind == ShopKind::equipment ? 2 : kind == ShopKind::minerals ? 14 : 7);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        now = {in.pressed, in.released, in.x, in.y, bool(in.newKeys & Input::a), bool(in.newKeys & Input::b),
               bool(in.newKeys & Input::left), bool(in.newKeys & Input::right)};
        pictures.pen = uint16_t(in.pressed << 2 | in.released << 3);
        bool over = task == Task::over;
        if (kind == ShopKind::minerals) listMinerals(), scrollList();
        runTask();
        if (kind != ShopKind::minerals) over = task == Task::over;  // The shop for minerals looks for the end first.
        sprites::runWindows(windows, host);
        sprites::settleWindows(windows);
        console.runSprites(sprites, host);
        begin();
        turnModels();
        drawModels();
        world.send(0x50, {swap});
        console.blank();
        return !over;
    }

private:
    using Rooms = shops::Rooms;
    using Window = sprites::Window;
    using Placement = screens::Placement;
    using Step = Shop::Step;
    enum class Task { fadeIn, act, fadeOut, over } task = Task::fadeIn;
    enum Place { firstPiece, secondPiece, player, thing };
    static constexpr uint32_t moneyAt = 0x12E4;
    static constexpr int32_t playerPlace = -0x4000, playerSize = 0x666, thingPlace = 0x800, thingSize = 0x555;

    ShopKind kind;
    map::Save state;
    int32_t money;
    Shop rules;
    MoneyCounter counter;
    Shop::Input now;
    shops::Screen screen;
    shops::ShopHost pictures;
    std::vector<Window> windows = std::vector<Window>(kind == ShopKind::equipment ? 40 : 32);
    std::map<int, shops::Tile> tiles;  // by the number of the ware
    uint32_t data = 0;                 // the values that the records name by their address
    std::array<uint16_t, 8> asked{};   // the number in a question
    int shownScroll = -1;
    uint32_t paper = 0;

    void prepare() {
        constexpr uint16_t layers[4][4] = {{2, 0x1000, 0x1201, 0x1403}, {1, 0x1000, 0x1202, 0x1403}, {0xF01, 0x1000, 0x1502, 0x1603}, {0xF01, 0x1000, 0x1202, 0x1403}};
        above.control = 0x11F08;
        std::copy_n(layers[unsigned(kind)], 4, above.layers.begin());
        console.placeLayers(above, below);
        auto& d = world.display;  // 0209894C
        d.control = 0x1D, d.clearColor = 63u << 24, d.clearDepth = 0x7FFF;
        swap = 3;
        constexpr uint32_t cameras[]{0x02099AF4, 0x0209B8AC, 0x0209E034, 0x020A1054};
        world.camera = *sceneCamera(3, cameras[unsigned(kind)], world.angles);
        world.aim();
        if (kind == ShopKind::tools) return;
        auto& lights = world.surroundings.lights;  // 02099A78, 0209DFB8 and 020A0FD8
        lights[0].direction = {0, 0, int16_t(kind == ShopKind::minerals ? 4096 : -4096)}, lights[1].direction = {0, 4096, 4096};
        lights[2].direction = {4096, 0, 0}, lights[3].direction = {-4096, 0, 0};
    }

    // --- The wares, 02099924, 0209B6FC, 0209DD70 and 020A0DD0
    void fill() {
        const bool sells = kind == ShopKind::minerals;
        const auto load = [&](unsigned file) {
            const auto from = Console::need(console.localized, file);
            const uint32_t to = console.memory.allocate(uint32_t(from.size));
            return console.put(from, to), to;
        };
        const uint32_t rows = load(sells ? 0x7CE : 0x7CB), texts = load(sells ? 0x7CF : 0x7CC);
        const auto add = [&](int id) {
            const uint32_t row = rows + 80 * uint32_t(id - 1);
            auto& t = tiles[id];
            t.id = int16_t(id), t.price = sells ? int32_t(word(row + 68)) : half(row + 70);
            const int color = sells ? mineralKind(unsigned(id)) : itemKind(unsigned(id));
            t.palette = uint8_t(color + (sells || kind == ShopKind::equipment ? 11 : 10));
            t.name = row + 2, t.title = row + 24, t.description = half(row + 74) ? texts + half(row + 72) : 0;
            if (kind == ShopKind::equipment) t.traits = {int16_t(half(row + 62)), int16_t(half(row + 60)), int16_t(half(row + 68)), int16_t(half(row + 64))};
            if (sells) t.traits = {int16_t(half(row + 62)), int16_t(half(row + 60)), int16_t(half(row + 64)), 0};
            return wareOnSale(kind, uint8_t(id), 0, state).bought;
        };
        std::vector<Ware> wares;
        if (sells) {
            for (int id = 1; id <= 64; ++id)
                if (const int count = state.itemCounts[unsigned(id - 1)])
                    add(id), wares.push_back({int16_t(id), tiles[id].price, int16_t(count), false, bool(word(rows + 80 * uint32_t(id - 1) + 76) >> 3 & 1)});
            return rules.stock(0, wares);
        }
        const auto list = [&](unsigned page, uint32_t from) {  // 02011EB0 to 02011F0C: twenty places
            wares.assign(20, {});
            for (uint32_t i = 0; i < 20; ++i) {
                const int id = half(from + 2 * i);
                if (!id) continue;
                const bool bought = add(id);
                wares[i] = {int16_t(id), tiles[id].price, 0, bought, false};
            }
            rules.stock(page, wares);
        };
        if (kind == ShopKind::items) return list(0, 0x0206EA70 + 40 * state.flag(191));
        if (kind == ShopKind::tools) return list(0, 0x0206EA48);
        for (unsigned page = 0; page < 4; ++page) list(page, 0x0206EAC0 + 160u * (state.flag(191) + state.flag(227)) + 40 * page);
    }
    const shops::Tile& tile(int id) {
        static const shops::Tile none{};
        return id ? tiles[id] : none;
    }

    // What the pictures see
    void look() {
        auto& r = screen;
        r.step = uint16_t(rules.step()), r.message = rules.message() != Shop::Message::none, r.locked = rules.lockedNow();
        r.chosen = rules.selected(), r.pen = uint16_t(rules.dragging() | rules.aboveBox() << 1 | rules.slides() << 2 | rules.holdsBought() << 5);
        r.boxNumber = int16_t(rules.box()), r.page = uint8_t(rules.page()), r.yes = rules.yes();
        r.scroll = int16_t(rules.scroll()), r.scrollStart = 48;
        const auto at = rules.selectedPlace();
        for (unsigned i = 0; i < Shop::places; ++i) {
            const auto& ware = rules.place(i);
            auto& t = r.tiles[i] = tile(ware.id);
            t.count = uint16_t(ware.count), t.mark = ware.bought, t.index = uint8_t(ware.id ? i : 0);
        }
        r.shown.fill(at ? r.tiles[*at] : shops::Tile{});
        console.memory.writeWord(data + 32, uint32_t(rules.onePrice())), console.memory.writeWord(data + 36, uint32_t(rules.allPrice()));
    }
    // 0209F76C: which mineral each place of the ring of twenty shows
    void listMinerals() {
        const int top = rules.scroll() / 48;
        for (int i = 0; i < 20; ++i) {
            const int from = 5 * top + i;
            const uint32_t to = data + 9196 + 4 * uint32_t((top % 4 * 5 + i) % 20);
            const auto& t = tile(from < Shop::places ? rules.place(unsigned(from)).id : 0);
            console.memory.writeHalf(to, uint16_t(t.id));
            *console.memory.at(to + 2, 1) = t.palette;
        }
    }
    void scrollList() {  // 0209614C
        if (shownScroll == rules.scroll()) return;
        shownScroll = rules.scroll();
        if (kind == ShopKind::minerals) {
            std::array<uint8_t, 20> colors;
            for (uint32_t i = 0; i < 20; ++i) colors[i] = *console.memory.at(data + 9196 + 4 * i + 2, 1);
            const uint32_t map = console.slot(20);
            // 02096060: six lines of paper that repeat behind them
            const uint32_t behind = console.slot(21);
            if (!paper) paper = console.memory.allocate(384), console.memory.copy(behind, paper, 384);
            for (uint32_t i = 0, top = uint32_t(shownScroll / 8); i < 25; ++i) console.memory.copy(paper + 64 * ((top + i) % 6), behind + 64 * ((top + i) % 32), 64);
            Rooms::frames(shownScroll, colors, [this](int line, int column) { return half(word(0x020B1870 + 4 * uint32_t(line)) + 2 * uint32_t(column)); },
                          [&](int line, int column, uint16_t v) { console.memory.writeHalf(map + 2 * uint32_t(32 * line + column), v); });
        }
        below.offsets[5] = below.offsets[7] = uint16_t(shownScroll - 48);
    }

    void runTask() {
        switch (task) {
            case Task::fadeIn: if (fadeScreens(above.brightness, below.brightness, 0)) task = Task::act; return;
            case Task::act: if (!act()) task = Task::fadeOut; return;
            case Task::fadeOut: if (fadeScreens(above.brightness, below.brightness, 31)) task = Task::over; return;
            case Task::over: return;
        }
    }
    bool act() override {
        const auto before = rules.step();
        if (before == Step::start && kind == ShopKind::minerals) release(thing), shownScroll = -1;
        rules.advance(now, state, money);
        if (before == Step::choose && kind == ShopKind::equipment) above.layers[1] = uint16_t((rules.page() + 16) << 8);  // 0209C598
        if (before == Step::ask) field_save::write(save, state), save.setWord(moneyAt, uint32_t(money));
        look();
        if (before == Step::check) ask();
        return rules.step() != Step::closed;
    }
    bool closing() override { return false; }
    void ask() {
        using Message = Shop::Message;
        const bool items = kind == ShopKind::items, sells = kind == ShopKind::minerals;
        uint32_t record = 0;
        switch (rules.message()) {
            case Message::none: return;
            case Message::question: record = items ? 0x020B1444 : sells ? 0x020B1420 : 0x020B1450; break;
            case Message::tooExpensive: record = items ? 0x020B1438 : 0x020B1414; break;
            case Message::tooMany: record = 0x020B1408; break;
            case Message::notForSale: record = 0x020B142C; break;
        }
        if (rules.message() == Message::question) {  // 02095A58
            const auto digits = screens::digits<7>(uint32_t(std::max(rules.quoted(), 0)));
            unsigned length = 0;
            for (uint16_t d : digits)
                if (d < 10) asked[length++] = uint16_t(16 + d);
            asked[length] = 0xFFFF;
            console.text.names[0] = asked.data();
        }
        screen.placing = 1;
        sprites::addWindow(windows, 8, 0, 864, record, 0, host);
    }

    // --- Records
    template <size_t N, size_t M>
    void place(const Placement (&some)[N], const Placement (&others)[M]) {
        const auto placing = [this](const Placement& p) { return screen.placing = p.placing < 32 ? p.placing : data + p.placing; };
        for (const auto& p : some) {
            placing(p);
            sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, 0, host);
        }
        unsigned next = 0;
        for (const auto& p : others) {
            placing(p);
            if (p.data >= 9196 && p.data < 9276) *console.memory.at(data + p.data + 3, 1) = uint8_t(next++);
            sprites::addWindow(windows, p.layer, 0, uint16_t(p.y), p.record, p.data ? data + p.data : 0, host);
        }
    }
    void runWindow(uint32_t callback, Window& w) {
        if (callback == 0x02097EF8) return shops::pictures::money(w, counter.shown, pictures, 13, 144);
        if (callback == 0x02097D54) {
            if (counter.update(money, now.pressed)) console.sound(2, 10), shops::pictures::money(w, counter.shown, pictures, 13, 144);
        } else if (!shops::runWindow(callback, w, screen, pictures)) throw std::runtime_error("The shop has a window that is not known.");
    }
    void runSprite(uint32_t callback, Sprite& s) {
        switch (callback) {
            case 0x0209A13C: case 0x0209BEB8: case 0x0209E970: case 0x020A1AA4: return movePen(s);
            case 0x02096C60: {
                const bool before = rules.lockedNow();
                rules.pressBack(now), look();
                if (rules.step() == Step::leave && !before) s.wait = 1, s.script = 0x020ADCF8, s.words[3] = 1;
                return;
            }
            case 0x0209EE4C:  // a tab
                s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t((s.y >> 16) + 38);
                s.words = {uint16_t(screen.placing), 0, 0, 0};
                s.cell = word(0x020B1B5C + 4 * screen.placing);
                return;
            case 0x0209EC30: {
                const unsigned i = s.words[0];
                const bool moved = rules.tabMoving(i), raised = rules.tabRaised(i);
                rules.moveTab(i, now), look();
                if (!moved) return;
                if (rules.tabMoving(i)) s.y += raised ? -2 * 65536 : 2 * 65536;
                else if (raised) s.script = 0x0206EDF4, s.cell = word(0x020B1B5C + 4 * i);
                else s.wait = 1, s.script = word(0x020B1B6C + 4 * i);
                return;
            }
            case 0x020A1A50:  // the slider
                s.words = {uint16_t(s.x >> 16), uint16_t(s.y >> 16), 5, 624};
                s.cell = 0x020AEBF8;
                return;
            case 0x020A1904:
                if (screen.busy()) return;
                s.cell = rules.slides() ? 0x020AEBE8 : 0x020AEBF8;
                rules.moveSlider(now), look();
                s.y = (std::clamp(rules.scroll() / 5, 0, 624) + s.words[1]) * 65536;
                return;
            case 0x020A18A0:  // an arrow
                s.field38 = screen.placing, s.words = {uint16_t(s.x >> 16), uint16_t(s.y >> 16), uint16_t(screen.placing ? 1 : 0xFFFF), 0};
                s.cell = screen.placing ? 0x020AEBD8 : 0x020AEBC8;
                return;
            case 0x020A17C4:
                if (rules.pressArrow(s.field38, now)) s.words[3] = 1, look();
                else if (now.released && !now.pressed) s.words[3] = 0;
                s.cell = s.field38 ? (s.words[3] ? 0x020AEBE0 : 0x020AEBD8) : (s.words[3] ? 0x020AEBD0 : 0x020AEBC8);
                return;
            case 0x0201D2F4: case 0x0201D2F8: return;
            default:
                if (!shops::runSprite(callback, s, screen, pictures)) throw std::runtime_error("The shop has a sprite that is not known: " + std::to_string(callback));
        }
    }
    void movePen(Sprite& s) {
        if (screen.busy()) return;
        const bool held = rules.dragging();
        rules.movePen(now);
        const auto at = rules.selectedPlace();
        if (now.pressed && at && (rules.dragging() || rules.holdsBought())) {  // 020958D8. The outer columns are 16 pixels further in.
            const int column = *at % 5;
            screen.x = int16_t(48 * column + 24 + (column == 0 ? 16 : 0) - (column == 4 ? 16 : 0)), screen.y = int16_t(*at / 5 * 48 + 24);
        }
        if (rules.aboveBox()) screen.drop = {uint16_t(kind == ShopKind::tools ? 104 : 120 - 48 * rules.box()), 4};
        look();
        if (held && !rules.dragging()) s.cell = 0;
        if (!rules.dragging()) return;
        s.x = now.x * 65536, s.y = now.y * 65536;
        if (held) return;
        s.cell = s.buffer;
        if (kind == ShopKind::items) return;
        for (uint32_t part = 1; part <= 4; ++part) {  // 02095A08
            const uint32_t cell = s.buffer + 6 * part;
            console.memory.writeHalf(cell, uint16_t(screen.shown[0].palette << 12 | (half(cell) & 0xFFF)));
        }
    }

    // --- Models
    void begin() { world.clear(), world.clearMatrices(), world.aim(); }
    void turnModels() {
        if (kind != ShopKind::minerals) yaw = uint16_t(yaw + Rooms::turning);  // The minerals have clips instead.
        const bool chosen = rules.selected();
        const int id = screen.shown[0].id;
        if (kind == ShopKind::equipment) {  // 0209CB74
            const unsigned page = rules.page();
            const bool suit = page == 3;
            wearPiece(0, chosen && !suit ? id : gear(suit ? 0 : page));
            wearPiece(1, chosen && suit ? id : gear(3));
            return;
        }
        if (now.pressed && (rules.dragging() || (kind == ShopKind::tools && rules.holdsBought()))) {
            release(thing);
            const auto m = kind == ShopKind::minerals ? Rooms::mineral(id) : Rooms::item(half(0x0206F11C + 2 * uint32_t(id)));
            show(thing, unsigned(m.model), unsigned(m.texture), {{unsigned(std::max(m.clip, 0)), 0}}, thingPlace);
            figures.front().size = thingSize;
        } else if (!chosen) release(thing);
    }
    std::array<int, 2> worn{};
    int gear(unsigned i) const { return save.state[0x1574 + i]; }  // the glove, two more pieces, the suit
    void showPiece(int which, int id) {  // 02096520
        const int look = id ? int(word(tile76(id)) >> 18 & 3) : 0;
        const auto m = Rooms::piece(id, look, [this](uint32_t at) { return half(at); }, [this](uint32_t at) { return word(at); });
        show(which, unsigned(m.model), unsigned(m.texture), {{unsigned(m.clip), 0}}, playerPlace);
        figures.front().size = playerSize, worn[unsigned(which)] = id;
    }
    // 020968CC draws the others while the new model loads.
    void wearPiece(int which, int id) {
        if (worn[unsigned(which)] == id) return;
        release(which);
        drawModels(), world.send(0x50, {swap}), begin();
        showPiece(which, id);
    }
    uint32_t rowsAt = 0;
    uint32_t tile76(int id) {
        if (!rowsAt) {
            const auto from = Console::need(console.localized, 0x7CB);
            rowsAt = console.memory.allocate(uint32_t(from.size)), console.put(from, rowsAt);
        }
        return rowsAt + 80 * uint32_t(id - 1) + 76;
    }
    // 0209DC10: what the player's things give now, and the same with what they start with
    void wear() {
        constexpr std::array<uint8_t, 4> fields{62, 60, 68, 64};
        constexpr std::array<int, 4> first{30, 15, 0, 100};
        for (uint32_t i = 0; i < 4; ++i) {
            const int id = gear(i);
            const int value = id ? int16_t(half(tile76(id) - 76 + fields[i])) : 0;
            console.memory.writeHalf(data + 9852 + 2 * i, uint16_t(value));
            if (i != 2) console.memory.writeHalf(data + 9844 + 2 * i, uint16_t(value + first[i]));
        }
    }
};

} // namespace app
