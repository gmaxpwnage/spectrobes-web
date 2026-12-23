// The scene that moves Spectrobes between a chamber, the team and the storage (Seq_VR_comm, overlay 2, 020AE1F8 and
// 020ADC98). The rules are in game/incubator/moving.hpp, the pictures in moving_pictures.hpp.
#pragma once

#include "../game/incubator/moving.hpp"
#include "../game/incubator/moving_pictures.hpp"
#include "incubator_screen.hpp"

namespace app {

class MovingScreen : public IncubatorScreen {
public:
    MovingScreen(Console& c, Storage& s) : IncubatorScreen(c, s, 0, 0), sprites(160), windows(40), host(c.spriteHost()) {
        // 020AF074 and 020AED64
        world.display.control = 0;
        lower.control = 0x11F00, lower.layers = {0x1000, 0x1201, 0x1402, 0x1603}, lower.brightness = 0x401F;
        c.placeLayers(lower, {});
        for (const auto& [file, slot] : {std::pair{0x598u, 0u}, {0x58Cu, 4u}, {0x5B3u, 14u}, {0x5B4u, 15u}, {0x5B5u, 16u}, {0x5B6u, 17u}, {0x590u, 1u}, {0x583u, 12u}})
            c.put(Console::need(c.localized, file), c.slot(slot));
        const auto species = Console::need(c.localized, 0x7D2);
        state.table = c.memory.allocate(uint32_t(species.size)), c.put(species, state.table);
        panel.emplace(c, s, PartnerView::moving);
        panel->registers.brightness = 0x401F;
        c.text.names = {}, c.text.ink = c.text.previous = 2, c.text.spacing[2] = c.text.spacing[0] = 2;  // 020AECA4

        // 020AEE84 and 020AEC48
        state.chosenPlace = state.toPlace = State::inList;
        state.chosen = {72, 120, 12, 1, 0}, state.answer = 1;
        rules.emplace(panel->stored, panel->number);
        people = c.memory.allocate(sizeof panel->stored);
        c.memory.write(people, reinterpret_cast<const uint8_t*>(panel->stored.data()), sizeof panel->stored);
        share();
        state.shown[9] = state.shown[10] = known({true, 1});
        for (int i = 0; i < 20; ++i) state.shown[unsigned(11 + i)] = known({true, i});
        showPartners();

        connect();
        for (const auto& p : incubator::movingSprites()) {
            state.placing = p.placing;
            if (!sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, 1, host)) throw std::runtime_error("The storage has too many sprites.");
        }
        for (const auto& p : incubator::movingWindows()) state.placing = p.placing, addWindow(p.record, uint16_t(p.y), p.layer);
        for (unsigned slot : {0u, 1u}) c.put(Console::need(c.common, 0x7A4, 0, 4 * 32), c.slot(slot) + 384);
        c.memory.copyOut(c.slot(17), stripes.data(), unsigned(sizeof stripes));
        list.drawn = 1, list.again = true;
        updateList();
        c.sound(1, 148);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        auto& now = pictures.input;
        if (in.touching) now.x = int16_t(in.x), now.y = int16_t(in.y);
        now.pen = uint16_t((in.touching ? 1 : 0) | (in.pressed ? 4 : 0) | (in.released ? 8 : 0));
        now.keys = in.newKeys, now.anyKey = in.newKeys != 0;

        const bool over = !runTask(in);
        updateList();
        sprites::runWindows(windows, host), sprites::settleWindows(windows);
        console.runSprites(sprites, host);
        panel->frame();
        world.send(0x50, {3});
        console.blank();
        if (over) {
            rules->store(panel->stored);
            panel->leave();
        }
        return !over;
    }

private:
    using State = incubator::MovingScreen;
    using Rules = incubator::Moving;
    enum class Task { fadeIn, open, fadeOut };
    static constexpr uint32_t nobody = 0x020B6630;  // an empty record
    static constexpr uint16_t messageRow = 0x342;
    static constexpr uint32_t places = 0x020B73B0;  // x, y and the size of the ring

    std::vector<sprites::Sprite> sprites;
    std::vector<sprites::Window> windows;
    sprites::Host host;
    incubator::MovingHost pictures;
    std::optional<Rules> rules;
    State state;
    incubator::pictures::MovingList list;
    std::array<uint16_t, 192> stripes{};
    uint32_t people = 0;
    Task task = Task::fadeIn;
    int waited = 0;

    bool joined() const { return save.state[0x58] == 1; }
    State::Shown known(Rules::Spot spot) const {
        const auto who = rules->at(spot);
        if (who == Rules::nobody) return {0, 255, 0, 0, 0, 0, 0, nobody + 32};
        const auto& r = panel->stored[unsigned(who)];
        return {r.species, r.hp, r.color, r.level, r.flags, r.number, r.friendNumber, people + 64 * uint32_t(who) + 32};
    }
    void share() {
        for (int i = 0; i < 9; ++i) state.shown[unsigned(i)] = known({false, i});
        for (int i = 0; i < int(state.numbers.size()); ++i) state.numbers[unsigned(i)] = known({true, i}).number;
    }
    void refill(int scroll) {  // 020B0508
        const int row = scroll / 48;
        for (int i = 0; i < 20; ++i) state.shown[unsigned((row % 4 * 5 + i) % 20 + 11)] = known({true, std::min(row * 5 + i, 257)});
    }
    void showPartners() {  // 020B0464
        std::array<std::optional<uint16_t>, 2> now;
        for (int i = 0; i < 2; ++i)
            if (const auto who = rules->at({false, i}); who != Rules::nobody && panel->stored[unsigned(who)].species) now[unsigned(i)] = uint16_t(who);
        panel->show(now);
    }
    void addWindow(uint32_t record, uint16_t row, uint32_t layer = 4) {
        if (!sprites::addWindow(windows, layer, 0, row, record, 1, host)) throw std::runtime_error("The storage has too many windows.");
    }

    bool runTask(const Input& in) {
        switch (task) {
            case Task::fadeIn:
                if (fade(-1)) task = Task::open;
                return true;
            case Task::open: step(in); return true;
            case Task::fadeOut: return !fade(1);
        }
        return false;
    }
    void step(const Input& in) {  // the table at 020B661C
        switch (state.step) {
            case 0: state.message = state.answer = 0, state.step = State::choose; break;
            case State::leave:
                if (!state.shown[2].species && !state.shown[3].species && joined()) {  // the player needs a fighter
                    state.step = 3;
                    addWindow(0x020BA150, messageRow);
                    state.message = 2;
                    console.sound(1, 11);
                } else {
                    state.step = State::closed;
                }
                break;
            case 3: ask(in); break;
            case State::closed:
                if (++waited > 30) task = Task::fadeOut;
                break;
        }
    }
    void ask(const Input& in) {  // 020AE000
        int chosen = -1;
        if (in.pressed) {
            const bool row = std::abs(in.y - 178) <= 16;
            const int on = row && std::abs(in.x - 60) <= 16 ? 1 : row && std::abs(in.x - 180) <= 16 ? 0 : -1;
            if (on == state.answer) chosen = on, console.sound(1, on ? 2 : 3);
            else if (on >= 0) state.answer = uint8_t(on);
        } else {
            if (in.newKeys & Input::a) chosen = state.answer, console.sound(1, state.answer ? 2 : 3);
            if (in.newKeys & (state.answer ? Input::right : Input::left)) state.answer = !state.answer, chosen = -1;
        }
        if (chosen >= 0) state.step = chosen ? uint16_t(State::closed) : uint16_t(0);
    }

    void updateList() {  // 020AF4F0
        struct Lines {
            MovingScreen& s;
            uint32_t papers, frames;
            void frame(int line, int row) { for (unsigned i = 0; i < 32; ++i) s.console.memory.writeHalf(frames + 64 * uint32_t(line) + 2 * i, s.stripes[unsigned(32 * row) + i]); }
            void blank(int line) { std::memset(s.console.memory.at(papers + 64 * uint32_t(line), 64), 0, 64); }
            void paper(int line, int column, uint16_t value) { s.console.memory.writeHalf(papers + 64 * uint32_t(line) + 2 * uint32_t(column), value); }
        };
        list.scroll = state.scroll;
        list.update(state, pictures, Lines{*this, console.slot(16), console.slot(17)});
        state.scroll = int16_t(list.scroll);
        lower.offsets[5] = lower.offsets[7] = uint16_t(list.offset);
    }

    // --- The one under the pen
    State::Spot placed(int i) const {
        const auto half = [this](uint32_t at) { return console.memory.half(at); };
        const uint32_t at = places + 8 * uint32_t(i);
        return {int16_t(half(at)), int16_t(half(at + 2)), int16_t(i), 257, half(at + 4)};
    }
    static State::Spot listed(int entry, uint16_t ring) {  // 020AF5F8
        const int column = entry % 5, row = entry / 5;
        return {int16_t(column * 48 + 24 + (column == 0 ? 8 : column == 4 ? -8 : 0)), int16_t(row * 48 + 120), int16_t(row % 4 * 5 + column + 11), int16_t(entry), ring};
    }
    bool pick(int x, int y) {  // 020B00A0
        int scroll = state.scroll;
        if (!rules->pick(x, y, scroll)) return false;
        const auto from = rules->source();
        if (from.listed) {
            state.scroll = int16_t(scroll), refill(scroll);
            state.chosen = state.from = listed(from.index, 5);
            state.shown[9] = state.shown[10] = state.shown[unsigned(state.from.shown)];
            state.chosenPlace = State::inList;
        } else {
            state.from = placed(from.index);
            state.shown[10] = state.shown[unsigned(from.index)];
            state.chosenPlace = int16_t(from.index);
        }
        console.sound(1, 1);
        return true;
    }
    bool aim(int x, int y) {  // 020AFEE0
        if (!rules->aim(x, y, state.scroll)) return state.to.frame = 9, false;
        const auto to = rules->target();
        if (!to.listed) return state.to = placed(to.index), true;
        state.to = listed(to.index, to.index ? 5 : 6);
        state.to.x = int16_t(to.index % 5 * 48 + 24), state.to.y = int16_t(state.to.y - state.scroll);
        return true;
    }
    void drop() {  // 020AFE70
        if (const auto why = rules->release(panel->stored, joined()); why != Rules::Refusal::none) {
            state.placing = uint32_t(why);
            addWindow(0x020BA15C, messageRow);
            state.message = 1;
            console.sound(1, 11);
            return;
        }
        console.sound(1, 2);
        share(), refill(state.scroll), showPartners();
        state.shown[9] = state.shown[10] = known({true, state.chosen.entry});
        list.again = true;
    }
    void drag(sprites::Sprite& s, const incubator::pictures::Input& in) {  // 020B1060
        namespace P = incubator::pictures;
        if (state.step != State::choose) return;
        if (state.pen & State::dragging) {
            if (in.lifts()) {
                if (state.pen & State::overPlace) drop();
                s.cell = 0;
                state.pen &= uint16_t(~(State::dragging | State::overPlace | State::moved));
                state.to = {0, 0, 0, 0, 9};
            } else {
                P::place(s, in.x, in.y);
                state.pen = uint16_t(aim(in.x, in.y) ? state.pen | State::overPlace : state.pen & ~State::overPlace);
            }
        }
        if (!in.touches()) return;
        if (pick(in.x, in.y)) {
            P::place(s, in.x, in.y);
            s.cell = s.buffer;
            state.pen |= State::dragging;
            const auto colors = uint16_t(P::palette(state, state.shown[10], pictures));
            if (s.words[1] != colors) P::dye(s.buffer, s.buffer, colors, pictures.screen), s.words[1] = colors;
        }
        state.pen &= uint16_t(~State::moved);
    }

    void connect() {
        auto& m = console.memory;
        auto& h = pictures.screen;
        const auto textAt = [&m](uint32_t at) { return Console::line([&](unsigned i) { return m.half(at + 2 * i); }); };
        h.buffer = [&m](unsigned bytes, uint32_t) { return m.allocate(bytes); };
        h.write = [&m](uint32_t to, const uint16_t* values, unsigned count) { for (unsigned i = 0; i < count; ++i) m.writeHalf(to + 2 * i, values[i]); };
        h.copy = [&m](uint32_t to, uint32_t from, unsigned bytes) { m.copy(from, to, bytes); };
        h.font = [this](unsigned ink) { console.text.ink = uint8_t(ink); };
        h.ink = [this](unsigned which, unsigned by) { console.text.spacing[which] = int16_t(by); };
        h.text = [this, textAt](uint32_t to, uint32_t from, const screens::ScreenHost::Text& t) { console.write(to, textAt(from), t); };
        h.message = [this](uint32_t to, unsigned number, const screens::ScreenHost::Text& t) { console.write(to, console.message(number), t); };
        h.queue = [this](uint32_t from, uint32_t to, unsigned bytes) { console.queue.push_back({from, to, bytes}); };
        h.sound = [this](unsigned handle, unsigned number) { console.sound(handle, number); };
        h.half = [&m](uint32_t at) { return m.half(at); };
        h.word = [&m](uint32_t at) { return m.word(at); };
        pictures.erase = pictures.clear = [&m](uint32_t at, unsigned bytes) { std::memset(m.at(at, bytes), 0, bytes); };
        pictures.show = pictures.move = [&m](uint32_t from, uint32_t to, unsigned bytes) { m.copy(from, to, bytes); };
        pictures.icon = [this](uint16_t species, uint32_t layer, unsigned tile) {
            console.put(Console::need(console.common, 0x79E, 512 * speciesTableRow(species), 512), console.slot(layer) + 32 * tile);
        };
        pictures.row = [](uint16_t species) { return speciesTableRow(species); };
        pictures.refill = [this](int scroll) { refill(scroll); };
        pictures.width = [this](unsigned message) { return int(console.text.measure(console.message(message).data(), 0)); };

        host.callback = [this](uint32_t callback, sprites::Sprite& s) {
            if (callback == 0x0201D2F4 || callback == 0x0201D2F8) return;
            if (callback == 0x020B1060) return drag(s, pictures.input);
            if (!incubator::runMovingSprite(callback, s, state, pictures)) throw std::runtime_error("The storage has a sprite with an unknown callback: " + std::to_string(callback));
        };
        host.windowCallback = [this](uint32_t callback, sprites::Window& w) {
            if (callback != 0x0201D2F4 && !incubator::runMovingWindow(callback, w, state, pictures))
                throw std::runtime_error("The storage has a window with an unknown callback: " + std::to_string(callback));
        };
        host.command = [this, usual = host.command](uint32_t command, sprites::Sprite& s) {
            if (command != 0x020B2218) return usual(command, s);
            const auto next = [&] { return console.memory.word(std::exchange(s.script, s.script + 4)); };
            s.y = int32_t((s.words[0] + next()) << 16), s.wait = uint16_t(next() & 255);  // the sign floats up and down
            return false;
        };
        host.windowCommand = [](uint32_t command, sprites::Window&) {  // gives back the memory of a text
            if (command != 0x020B0CC0) throw std::runtime_error("The storage has a window with an unknown command: " + std::to_string(command));
            return true;
        };
    }
};

} // namespace app
