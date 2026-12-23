// The choice of the team in the ship's lab (Seq_TeamSel, overlay 8, 02096AA8 and 02095A84): what the scene loads, its frame
// and its messages, on top of the rules in game/battle/roster_*.hpp. The player drags Spectrobes between the list and the
// seven places above it. Meanwhile the upper screen shows the one in hand.
#pragma once

#include "roster_list.hpp"
#include "../graphics/brightness.hpp"
#include "../storage/roster_screen.hpp"

namespace app {

class TeamScreen : public RosterScreen {
public:
    TeamScreen(Console& c, Storage& s)
        : RosterScreen(c, s, 8, {0x40000, 0x8000}, {110, 30, 50}, state.placing, team::RosterList::listed + 1) {
        // 02097C60
        auto& boxes = save.session.boxes;
        boxes.resize(sizeof(team::Record) * list.listed);
        std::memcpy(pool.data(), boxes.data(), boxes.size());
        std::memcpy(pool[list.nobody].data(), c.memory.at(0x020AF3D0, sizeof(team::Record)), sizeof(team::Record));
        state.page = 2, state.fade = 0x1000000;
        list.open([this](unsigned row) { return attributes(row); });
        list.reset(0);
        for (auto& icon : state.icons) icon = c.memory.allocate(512);
        sheet = c.memory.allocate(sheetSize), note = c.memory.allocate(noteSize);

        // 02097B84
        upper.control = 0x11F08, upper.layers = {0x2002, 0x3100, 0x3201, 0x3303};
        lower.control = 0x11F00, lower.layers = {0x5000, 0x1201, 0x1302, 0x1403};
        upper.brightness = lower.brightness = 0x401F;
        upper.blend = 0x944, upper.blendAlpha = 0x808;
        lower.offsets[0] = 256, lower.offsets[5] = lower.offsets[7] = uint16_t(-70);
        c.placeLayers(upper, lower);
        world.display.control = 0x1D, world.display.clearColor = 63u << 24;
        world.camera = *sceneCamera(8, 0x02096808, world.angles);

        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 2;
        c.textPalette(0, 2, 0), c.textPalette(0, 0, 1);
        connect();
        load();
        for (const auto& all : {team::rosterPlacements(state.placing), team::rosterStatusPlacements(state.placing)}) add(all);
        for (unsigned slot : {2u, 3u, 1u}) c.put(Console::need(c.common, 0x7A4, 0, 4 * 32), c.slot(slot) + 32 * 12);  // the colors of the icons
        showFirst();
        c.sound(0, 2);
        console.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        input.pen = {uint16_t((in.touching ? 1 : 0) | (in.pressed ? 4 : 0) | (in.released ? 8 : 0)), int16_t(in.x), int16_t(in.y)};
        input.pressed = in.newKeys, input.held = in.keys;
        input.tutorial = save.state[0x10F7] == 1, input.childInParty = save.state[0x58];
        const bool over = !runTask();
        input.faded = !(upper.brightness & 31) && !(lower.brightness & 31);
        render();
        if (over) finish();
        return !over;
    }
    const team::Roster& rules() const { return state; }

private:
    using Refusal = team::RosterList::Refusal;
    enum class Task { fadeIn, settle, choose, rest, fadeOut, over };
    static constexpr uint32_t sheetSize = 0x8000, noteSize = 6144;
    static constexpr uint32_t faintedNote = 0x020B1E28, childNote = 0x020B1E1C;

    team::Roster state;
    team::RosterList list{state, pool};
    team::RosterInput input;
    team::RosterHost host;
    Task task = Task::fadeIn;
    uint32_t sheet = 0, note = 0;

    // 02095A84 with what waits for its turn. False once both screens are dark.
    bool runTask() {
        switch (task) {
            case Task::fadeIn:  // 02095C40
                if (fadeScreens(upper.brightness, lower.brightness, 0)) task = Task::settle;
                break;
            case Task::settle:  // 02095C10
                turnFigure(pool[state.entries[team::Roster::onShow]], uint16_t(state.flags));
                for (const auto& p : team::rosterTabPlacements(state.placing)) addSprite(p);
                task = Task::choose;
                break;
            case Task::choose: turnFigure(pool[state.entries[team::Roster::onShow]], uint16_t(state.flags)); break;  // 02095BA8, until the sprite of the button ends it
            case Task::rest:  // 02095A48
                if (!--state.wait) task = Task::fadeOut;
                break;
            case Task::fadeOut:  // 020959A8
                if (fadeScreens(upper.brightness, lower.brightness, 31)) task = Task::over;
                break;
            default: break;
        }
        return task != Task::over;
    }
    // 02095850. The lab stores the team when the player leaves it.
    void finish() {
        list.store();
        std::memcpy(save.session.boxes.data(), pool.data(), save.session.boxes.size());
    }

    // --- Files

    void load() {  // 02097858
        constexpr unsigned all[][2]{{0x768, 0}, {0x765, 5}, {0x777, 15}, {0x773, 16}, {0x771, 17}, {0x767, 1}, {0x764, 12}, {0x76B, 2},
                                    {0x763, 8}, {0x76C, 18}, {0x76E, 19}, {0x76F, 20}, {0x770, 21}, {0x76A, 3}, {0x762, 13}};
        for (const auto& [file, slot] : all) put(file, slot);
    }
    // 0209DC7C: the upper screen of a page, while nothing or something is in hand
    void highlight(unsigned look) {
        for (unsigned i = 0; i < 3; ++i) put(console.memory.word(0x020B2138 + 12 * look + 4 * i), 15 + i);
    }
    void buildPage(int16_t page) {
        put(page ? 0x769 : 0x768, 0);  // 0209DBD0
        console.put(Console::need(console.localized, page ? 0x766 : 0x765), sheet);
        console.queue.push_back({sheet, console.slot(5), sheetSize});
        highlight(unsigned(page));
        put(page ? 0x76D : 0x76C, 18);  // 0209DD68
    }

    // --- The background of the list: 25 rows of tiles that go around in a map of 32
    void scrollMap() {
        auto& m = console.memory;
        const int from = state.scroll - 70;
        const uint32_t icons = console.slot(20), lines = console.slot(21);
        for (int i = 0; i < 25; ++i) {
            const int row = from / 8 + i;
            // Above the list the map is empty, below its first 32 rows.
            const int at = row < 0 ? row % 32 + 32 : row % 32;
            if (row < 0) {
                for (uint32_t map : {icons, lines}) std::memset(m.at(map + 64 * unsigned(at), 64), 0, 64);
                continue;
            }
            m.copy(m.word(0x020B206C + 4 * unsigned(row % 6)), lines + 64 * unsigned(at), 64);  // 0209BCCC
            const unsigned line = unsigned(row % 24);
            const uint32_t shapes = m.word(0x020B219C + 4 * line);
            for (unsigned k = 0; k < 30; ++k) {  // 0209BDDC
                const auto& own = pool[state.entries[line / 6 * 5 + k / 6 + team::Roster::firstCell]];
                m.writeHalf(icons + 64 * unsigned(at) + 2 * k, uint16_t(palette(team::pages::number(own), team::halfword(own, 2)) << 12 | (m.half(shapes + 2 * k) & 0xFFF)));
            }
        }
        lower.offsets[5] = lower.offsets[7] = uint16_t(from);
    }
    // --- What the sprites, the numbers and the windows need

    void connect() {
        auto& m = console.memory;
        connectPages(host.page), connectWindows(host.status);
        host.hover = [this](int16_t x, int16_t y) {
            if (!list.hover(x, y)) return false;
            return scrollMap(), true;
        };
        host.select = [this](int16_t x, int16_t y) { list.select(x, y), scrollMap(), list.refresh(); };
        host.drop = [this] {
            bool child = save.state[0x58];
            const auto refusal = list.drop(child);
            save.state[0x58] = child;
            if (refusal == Refusal::fainted) host.window(faintedNote);
            if (refusal == Refusal::keepChild) host.window(childNote);
            scrollMap();
        };
        host.scrollUp = [this] { list.scrollUp(), scrollMap(); };
        host.scrollDown = [this] { list.scrollDown(), scrollMap(); };
        host.refresh = [this] { list.refresh(); };
        host.scrollMap = [this] { scrollMap(); };
        host.buildPage = [this](int16_t page) { buildPage(page); };
        host.highlight = [this](unsigned look) { highlight(look); };
        host.resetPage = [this] { list.reset(state.next); };
        host.window = [this](uint32_t look) { sprites::addWindow(windows, 8, 0, 480, look, 1, spriteHost); };
        host.finish = [this] { task = Task::rest; };
        host.brightness = [this](uint16_t value) { lower.offsets[0] = value; };  // the background with the team slides in and out
        host.level = [this](uint32_t to, const auto& picture) { words(to, picture); };

        spriteHost = console.spriteHost();
        spriteHost.callback = [this, usual = spriteHost.callback](uint32_t callback, Sprite& s) {
            if (!team::runRosterSprite(callback, s, state, pool, input, host) && !team::runRosterStatus(callback, s, state, pool, input, host)) usual(callback, s);
        };
        spriteHost.command = [&m, usual = spriteHost.command](uint32_t command, Sprite& s) {
            if (command != 0x02098364 && command != 0x020983AC) return usual(command, s);
            // So far from its own place for some frames, up or down or to the side
            (command == 0x02098364 ? s.y : s.x) = int32_t((s.words[0] + m.word(s.script)) << 16);
            s.wait = uint8_t(m.word(s.script + 4)), s.script += 8;
            return false;
        };
        spriteHost.windowCallback = [this](uint32_t callback, Window& w) { runWindow(callback, w); };
        spriteHost.windowCommand = [](uint32_t command, Window&) -> bool {
            if (command != 0x020983F4) throw std::runtime_error("The team has a window with an unknown command: " + std::to_string(command));
            return true;  // gives back the memory of a message
        };
        connectTiles();
    }
    void runWindow(uint32_t callback, Window& w) override {
        if (!runNote(callback, w) && !team::runRosterWindow(callback, w, state, pool, host)) throw std::runtime_error("The team has a window with an unknown callback: " + std::to_string(callback));
    }
    // --- The messages at the lower edge (0209FD2C to 020A06F0)

    struct Line { unsigned message, x, y; };
    struct Note {
        uint32_t frame, setup, end;
        std::array<Line, 3> lines;
    };
    static constexpr std::array<Note, 5> notes{{
        {0x0209FD2C, 0x0209FDB4, 0x020AE824, {{{0x516, 40, 4}}}},  // of the children's page
        {0x0209FEB4, 0x0209FF3C, 0x020AE814, {{{0x527, 40, 4}}}},  // when the first Spectrobe is there
        {0x020A0030, 0x020A01CC, 0x020AE804, {{{0x4C8, 40, 4}, {0x4C9, 52, 32}, {0x4CA, 124, 32}}}},  // no team: yes or no
        {0x020A0408, 0x020A0490, 0x020AE7F4, {{{0x4C5, 40, 4}}}},  // no health
        {0x020A0584, 0x020A060C, 0x020AE7E4, {{{0x4C7, 40, 4}}}},  // one child has to stay
    }};
    static constexpr unsigned hint = 0, question = 2;

    bool runNote(uint32_t callback, Window& w) {
        for (unsigned i = 0; i < notes.size(); ++i) {
            const auto& n = notes[i];
            if (callback == n.setup) return openNote(w, i), true;
            if (callback != n.frame) continue;
            if (i == question) answer(w);
            else if (input.pressed || input.pen.flags & 4) closeNote(w, i);
            return true;
        }
        return false;
    }
    void sendNote(const Window& w) { console.queue.push_back({note, w.target, noteSize}); }
    void openNote(Window& w, unsigned which) {
        w.size = 0, w.field2C = note;
        std::memset(console.memory.at(note, noteSize), 0, noteSize);
        console.text.ink = 2, console.text.spacing[0] = 2;
        for (const auto& line : notes[which].lines)
            if (line.message) text(note, console.message(line.message), 32, 6, 0, line.x, line.y);
        sendNote(w), console.sound(1, 11);
        state.flags |= int16_t(which == hint ? 0x210 : which == question ? 0x30 : 0x10);
        if (which == question) state.choice = 1;
    }
    void closeNote(Window& w, unsigned which) {
        state.flags &= int16_t(which == question ? ~0x30 : ~0x10);
        std::memset(console.memory.at(note, noteSize), 0, noteSize);
        sendNote(w);
        w.wait = 1, w.script = notes[which].end;
    }
    void answer(Window& w) {
        const auto choose = [&](int16_t to) { state.choice = to, console.sound(1, 1); };
        const auto decide = [&] {
            console.sound(1, 2);
            if (state.choice) return closeNote(w, question);
            state.flags |= 0x100;
            w.wait = 1, w.script = notes[question].end;
        };
        if (input.pen.flags & 4) {
            for (int16_t i = 0; i < 2; ++i)
                if (team::pages::within(input.pen, i ? 133 : 60, 173, 40, 20)) return state.choice == i ? decide() : choose(i);
            return;
        }
        if (input.pressed & Input::left) { if (state.choice) choose(0); }
        else if (input.pressed & Input::right) { if (!state.choice) choose(1); }
        if (input.pressed & Input::a) decide();
    }

};

} // namespace app
