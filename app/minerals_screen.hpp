// The tray with minerals to take into a chamber of the incubator (Seq_VR_mine, overlay 2, 020A0404 and 0209FEB0). The rules
// are in game/incubator/mineral_tray.hpp, the pictures in mineral_pictures.hpp.
#pragma once

#include "../game/incubator/mineral_pictures.hpp"
#include "../game/incubator/mineral_tray.hpp"
#include "incubator_screen.hpp"

namespace app {

class MineralsScreen : public IncubatorScreen {
public:
    MineralsScreen(Console& c, Storage& s) : IncubatorScreen(c, s, 0x20000, 0x4000), sprites(64), windows(32), host(c.spriteHost()) {
        // 020A1104 and 020A0EA4
        lower.control = 0x11F08, lower.layers = {0xF00, 0x1001, 0x1202, 0x1403};
        lower.brightness = 0x401F;
        c.placeLayers(lower, {});
        for (const auto& [file, slot] : {std::pair{0x592u, 0u}, {0x586u, 5u}, {0x5ACu, 15u}, {0x5A2u, 16u}, {0x5A3u, 17u}, {0x590u, 1u}, {0x583u, 12u}})
            c.put(Console::need(c.localized, file), c.slot(slot));
        c.put(Console::need(c.localized, 0x5AB), messageMap);
        c.memory.copyOut(c.slot(17), stripes.data(), unsigned(sizeof stripes));
        for (unsigned i = 0; i < 32 * 32; ++i) c.memory.writeHalf(c.slot(17) + 2 * i, stripes[i % stripes.size()]);  // 020A2F04

        connect();
        // 020A0CD4
        copyIn();
        rules.open(stock, saved);
        copyOut();
        for (unsigned i = 0; i < rules.count; ++i) state.tray[i] = rules.tray[i], place(i, rules.tray[i]);
        view[0] = rules.list.front(), view[1] = rules.list.back();
        for (unsigned i = 0; i < 20; ++i) view[2 + i] = rules.list[i];
        share();
        world.camera = *sceneCamera(2, 0x020A0DC8, world.angles);
        world.aim();
        for (const auto& p : incubator::mineralSprites) {
            state.placing = p.placing;
            if (!sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, 1, host)) throw std::runtime_error("The minerals have too many sprites.");
        }
        for (const auto& p : incubator::mineralWindows) {
            state.placing = p.placing;
            sprites::addWindow(windows, p.layer, uint32_t(p.x), uint16_t(p.y), p.record, 1, host);
        }
        for (unsigned slot : {0u, 1u}) c.put(Console::need(c.common, 0x7A3, 0, 6 * 32), c.slot(slot) + 320);
        scrollTo();
        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 2;
        c.textPalette(0, 2, 0);
        state.buffer = c.memory.allocate(4992);
        panel.emplace(c, s, PartnerView::minerals);
        panel->registers.brightness = 0x401F;
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        auto& now = pictures.input;
        now = {};
        if (in.touching) pens = {Point{in.x, in.y}, pens[0]};
        now.pen = uint16_t((in.touching ? 1 : 0) | (in.pressed ? 4 : 0) | (in.released ? 8 : 0));
        now.x = int16_t(pens[0].x), now.y = int16_t(pens[0].y), now.keys = in.newKeys, now.anyKey = in.newKeys != 0;

        const bool over = !runTask(in);
        runTray(in);
        sprites::runList(sprites, host);
        if (state.scroll != state.drawn || state.changed) look(), scrollTo();
        sprites::runWindows(windows, host);
        console.drawSprites(sprites);
        sprites::settleWindows(windows), sprites::settle(sprites);
        panel->frame();
        advanceClips();
        world.aim();
        drawModels(1);
        console.blank();
        if (over) panel->leave();
        return !over;
    }

private:
    using State = incubator::MineralScreen;
    using Tray = incubator::MineralTray;
    using Refusal = Tray::Refusal;
    struct Point { int x = 0, y = 0; };
    enum class Task { fadeIn, choose, fadeOut };
    // What the next frame does with a place of the tray, in the word with its mineral
    enum Order : uint32_t { appears = 0x80000000, vanishes = 0x40000000, held = 0x20000000, closesUp = 0x10000000 };
    static constexpr uint32_t messageMap = 0x06008800, trayAt = 0x1BE0, stockAt = 0x1504;
    static constexpr int trayHeight = 0x4A00;

    std::vector<sprites::Sprite> sprites;
    std::vector<sprites::Window> windows;
    sprites::Host host;
    incubator::MineralHost pictures;
    Tray rules;
    Tray::Stock stock{};
    Tray::Saved saved{};
    State state;
    std::array<Tray::Cell, 22> view{};  // the one in the details, the one under the pen, and the icons
    unsigned taken = 0;                 // the cell that the pen took the mineral from
    std::array<std::unique_ptr<Figure>, 5> figures;
    std::array<uint16_t, 192> stripes{};
    std::array<Point, 2> pens{};
    std::vector<uint16_t> name;
    Task task = Task::fadeIn;

    void copyIn() {
        std::copy_n(&save.state[stockAt], stock.size(), stock.begin());
        std::copy_n(&save.state[trayAt], saved.size(), saved.begin());
    }
    void copyOut() {
        std::copy(stock.begin(), stock.end(), &save.state[stockAt]);
        std::copy(saved.begin(), saved.end(), &save.state[trayAt]);
    }
    void share() {  // the pictures read the same lists
        for (unsigned i = 0; i < Tray::cells; ++i) state.cells[i] = {rules.list[i].mineral, rules.list[i].left};
        for (unsigned i = 0; i < view.size(); ++i) state.icons[i] = view[i].mineral;
        state.count = int32_t(rules.count);
    }
    void refuse(unsigned why) { state.message = uint16_t((state.message & 0xFF00) | why); }

    bool runTask(const Input& in) {
        switch (task) {
            case Task::fadeIn:
                if (fade(-1)) task = Task::choose;
                return true;
            case Task::choose: state.drawn = state.scroll, choose(in); return true;
            case Task::fadeOut: return !fade(1);
        }
        return false;
    }
    void choose(const Input& in) {  // 020A00B0
        if (state.message || in.newKeys || !in.pressed || in.y < 40 || in.y >= 80) return;
        if (in.x >= 156 && in.x < 196) {
            const bool any = rules.count;
            for (unsigned i = 0; i < Tray::places; ++i)
                if (state.tray[i] & 255) state.tray[i] = vanishes;
            rules.clear(), changed();
            state.mode = 0, state.place = 1;
            if (any) pictures.screen.sound(1, 3);
        } else if (in.x >= 200 && in.x < 240) {
            if (const auto why = rules.confirm(stock, saved); why == Refusal::none) {
                copyOut();
                state.flags |= State::leaving, task = Task::fadeOut;
                console.sound(1, 2);
            } else {
                refuse(unsigned(why)), console.sound(1, 11);
            }
            state.mode = 0, state.place = 2;
        }
    }
    void changed() { view[0].mineral = rules.list[unsigned(state.chosen)].mineral, state.changed = 1, share(); }  // the end of 020A32C0

    // --- The models on the tray
    static int32_t across(int pixels) { return (pixels - 127) * 256; }
    void place(unsigned i, unsigned mineral) {  // 020A293C
        auto model = incubator::RoomPictures::mineral(int(mineral));
        model.clips = {int(mineral) + (mineral < 41 ? 0x4CF : 0x4BC), none, none, none};
        auto& f = *(figures[i] = std::make_unique<Figure>());
        load(f, model);
        f.tracks[0].speed = 2048;
        f.place = {across(int(32 * i) + 32), trayHeight, 0}, f.size = 544;
    }
    void vanish(unsigned i) {
        if (figures[i]) remove(*figures[i]);
        figures[i].reset();
    }
    void runTray(const Input& in) {  // 020A2B10
        auto& tray = state.tray;
        for (unsigned i = 0; i < Tray::places; ++i) {
            if (tray[i] & appears) place(i, tray[i] & 255), tray[i] &= ~uint32_t(appears);
            else if (tray[i] & vanishes) vanish(i), tray[i] &= ~uint32_t(vanishes);
            else if (tray[i] & held) move(i, in);
            else if (in.pressed && !state.message && (tray[i] & 255) && figures[i]) {
                const auto at = world.project(figures[i]->place).pixel;
                const int x = in.x - at.x, y = in.y - at.y;
                if (x * x + y * y <= 225) tray[i] |= held, state.mode = State::onTray, state.place = int16_t(i);
            }
        }
        for (unsigned i = 0; i < Tray::places;) {
            if (!(tray[i] & closesUp)) { ++i; continue; }
            for (unsigned k = i; k + 1 < Tray::places; ++k) {
                std::swap(figures[k], figures[k + 1]), tray[k] = tray[k + 1];
                if (tray[k] & 255 && figures[k]) figures[k]->place.x = across(int(32 * k) + 32);
            }
            tray[4] = 0;
        }
    }
    void move(unsigned i, const Input& in) {  // 020A2D24
        auto& f = *figures[i];
        if (in.touching) {
            f.place.x = across(in.x), f.place.y = (96 - in.y) * 256;
            return;
        }
        const auto [x, y] = pens[1];
        const bool off = (x >= 156 && x < 196 && y >= 40 && y < 80) || (x >= 0 && x < 240 && y >= 96 && y < 192);
        if (!off) {
            f.place.x = across(int(32 * i) + 32), f.place.y = trayHeight;
            state.tray[i] &= ~uint32_t(held);
            return;
        }
        rules.remove(i), changed(), look();
        vanish(i);
        share();
        if (!rules.count) state.mode = 0, state.place = 1;
        else if (state.place >= int(rules.count)) state.place = int16_t(rules.count - 1);
        state.tray[i] |= closesUp;
    }

    // --- The list
    void look() {  // 020A3B78: the icons go around as the list scrolls
        const int row = state.scroll / 48;
        for (int i = 0; i < 20; ++i) view[unsigned((row % 4 * 5 + i) % 20 + 2)] = rules.list[unsigned(std::min(row * 5 + i, 44))];
        share();
    }
    void scrollTo() {  // 020A31C0 with 020A2FB4: the frames get the colors of their minerals
        state.changed = 0;
        const uint32_t map = console.slot(16);
        int row = (state.scroll - 96) / 8, part = row % 24;
        row %= 32;
        for (int i = 0; i < 25; ++i) {
            if (row < 0) {
                std::memset(console.memory.at(map + 64 * uint32_t(row + 32), 64), 0, 64);
            } else {
                const uint32_t tiles = console.memory.word(0x020B9810 + 4 * uint32_t(part));
                for (int k = 0; k < 5; ++k) {
                    const unsigned colors = incubator::pictures::mineralPalette(view[unsigned(part / 6 * 5 + 2 + k)].mineral, pictures);
                    for (int x = 6 * k + 1; x <= 6 * k + 4; ++x)
                        console.memory.writeHalf(map + 2 * uint32_t(32 * row + x), uint16_t(colors << 12 | (console.memory.half(tiles + 2 * uint32_t(x)) & 0xFFF)));
                }
            }
            row = (row + 1) % 32, part = (part + 1) % 24;
        }
        lower.offsets[5] = uint16_t(state.scroll - 96), lower.offsets[7] = uint16_t((state.scroll - 96) % 48);
    }
    // 020A36E4: where a cell of the list is
    static Point corner(unsigned cell) {
        const int column = int(cell % 5), row = int(cell / 5);
        return {column * 48 + 24 + (column == 0 ? 16 : column == 4 ? -16 : 0), row * 48 + 124};
    }
    bool take(int x, int y) {  // 020A39B8: chooses a cell and takes its mineral
        if (state.message || x < 0 || x >= 240 || y < 96 || y >= 192) return false;
        const int row = std::min((y + state.scroll - 96) / 8 / 6, 8), column = x / 48;
        const unsigned cell = unsigned(row * 5 + column), icon = unsigned(row % 4 * 5 + column + 2);
        const auto at = corner(cell);
        state.x = int16_t(at.x), state.y = int16_t(at.y), state.chosen = int16_t(cell);
        pictures.screen.sound(1, 1);
        view[0].mineral = view[icon].mineral;
        state.mode = State::list, state.place = int16_t(cell), state.flags &= uint16_t(~State::empty);
        const int above = row * 48 - state.scroll;
        if (above < 0) state.scroll = int16_t(state.scroll + above);
        else if (above + 62 >= 96) state.scroll = int16_t(state.scroll + above - 34);
        state.changed = 1;
        const bool there = rules.list[cell].mineral && rules.list[cell].left;
        if (there) taken = cell, view[1].mineral = view[icon].mineral;
        share();
        return there;
    }
    void drag(sprites::Sprite& s, const incubator::pictures::Input& in) {  // 020A16E0
        namespace P = incubator::pictures;
        if (state.pen & State::dragging) {
            if (in.lifts()) {
                if (state.pen & State::overTray) drop();
                s.cell = 0;
                state.pen &= uint16_t(~(State::dragging | State::overTray));
            } else {
                P::place(s, in.x, in.y);
                const bool over = (in.x >= 112 && in.x < 152 && in.y >= 40 && in.y < 80) || (in.x >= 16 && in.x < 176 && in.y >= 10 && in.y < 34);
                state.pen = uint16_t(over ? state.pen | State::overTray : state.pen & ~State::overTray);
            }
        }
        if (!in.touches() || !take(in.x, in.y)) return;
        P::place(s, in.x, in.y);
        s.cell = s.buffer;
        state.pen |= State::dragging;
        const auto colors = uint16_t(P::mineralPalette(view[1].mineral, pictures));
        if (s.words[1] != colors) P::dye(s.buffer, s.buffer, colors, pictures.screen), s.words[1] = colors;
    }
    void drop() {
        if (const auto why = rules.add(taken); why != Refusal::none) {
            refuse(unsigned(why));
            pictures.screen.sound(1, 11);
            return;
        }
        state.tray[rules.count - 1] = rules.tray[rules.count - 1] | appears;
        if (!rules.list[taken].mineral) state.changed = 1;
        view[0].mineral = rules.list[taken].mineral;
        share();
        pictures.screen.sound(1, 2);
        if (rules.check(rules.list[taken].mineral) != Refusal::none) state.place = state.mode = 0, refuse(0);
    }

    void connect() {
        auto& m = console.memory;
        auto& h = pictures.screen;
        const auto textAt = [&m](uint32_t at) { return Console::line([&](unsigned i) { return m.half(at + 2 * i); }); };
        h.buffer = [&m](unsigned bytes, uint32_t) { return m.allocate(bytes); };
        h.write = [&m](uint32_t to, const uint16_t* values, unsigned count) { for (unsigned i = 0; i < count; ++i) m.writeHalf(to + 2 * i, values[i]); };
        h.copy = [&m](uint32_t to, uint32_t from, unsigned bytes) { m.copy(from, to, bytes); };
        h.ink = [this](unsigned which, unsigned by) { console.text.spacing[which] = int16_t(by); };
        h.text = [this, textAt](uint32_t to, uint32_t from, const screens::ScreenHost::Text& t) {
            auto line = from ? textAt(from) : std::vector<uint16_t>{0xFFFF};
            if (line.size() > 12) line.resize(12), line.back() = 0xFFFF;
            console.write(to, line, t);
        };
        h.message = [this](uint32_t to, unsigned number, const screens::ScreenHost::Text& t) { console.write(to, console.message(number), t); };
        h.sound = [this](unsigned handle, unsigned number) { console.sound(handle, number); };
        h.half = [&m](uint32_t at) { return m.half(at); };
        h.word = [&m](uint32_t at) { return m.word(at); };
        pictures.erase = [&m](uint32_t at, unsigned bytes) { std::memset(m.at(at, bytes), 0, bytes); };
        pictures.show = [&m](uint32_t from, uint32_t to, unsigned bytes) { m.copy(from, to, bytes); };
        pictures.icon = [this](uint16_t mineral, uint32_t layer, unsigned tile) {
            console.put(Console::need(console.common, 0x79D, 512 * (mineral ? mineral - 1u : 64u), 512), console.slot(layer) + 32 * tile);
        };
        pictures.kind = [&m](uint16_t mineral) { return m.half(0x0206EF74 + 2 * mineral); };
        pictures.insert = [this, textAt](uint32_t text) { name = textAt(text), console.text.names[0] = name.data(); };
        pictures.fadeOut = [this] { task = task == Task::fadeIn ? Task::choose : Task::fadeOut; };
        pictures.display = [this](uint16_t value) { lower.layers[1] = value; };
        const auto table = Console::need(console.localized, 0x7CE);
        state.table = m.allocate(uint32_t(table.size)), console.put(table, state.table);
        state.flags = 3;

        host.callback = [this](uint32_t callback, sprites::Sprite& s) {
            if (callback == 0x0201D2F4 || callback == 0x0201D2F8) return;
            if (callback == 0x020A16E0) return drag(s, pictures.input);
            if (!incubator::runMineralSprite(callback, s, state, pictures)) throw std::runtime_error("The minerals have a sprite with an unknown callback: " + std::to_string(callback));
        };
        host.windowCallback = [this](uint32_t callback, sprites::Window& w) {
            if (!incubator::runMineralWindow(callback, w, state, pictures)) throw std::runtime_error("The minerals have a window with an unknown callback: " + std::to_string(callback));
        };
    }
};

} // namespace app
