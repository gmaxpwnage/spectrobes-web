// The player's team in the app (Seq_TeamSelMB, overlay 7, 020CF618 and 020CE264): what the scene loads, its frame and its
// question, on top of the rules in game/battle/team_list.hpp, page_sprites.hpp, status_windows.hpp and course_team.hpp. The
// phone opens it to change places. A course opens it too, and asks whether to start.
#pragma once

#include "../game/battle/course_team.hpp"
#include "roster_screen.hpp"

namespace app {

class SquadScreen : public RosterScreen {
public:
    SquadScreen(Console& c, Storage& s, uint32_t mode)
        : RosterScreen(c, s, 7, {0x20000, 0x4000}, {60, 30, 20}, list.placing, boxed + 256 + 1), steps(mode) {
        // 020D0564
        upper.control = 0x11F08, upper.layers = {0x2002, 0x3000, 0x3101, 0x3203};
        lower.control = 0x11F00, lower.layers = {0x5000, 0x1201, 0x1302, 0x1403};
        upper.brightness = lower.brightness = 0x401F;
        upper.blend = 0x944, upper.blendAlpha = lower.blendAlpha = 0x808, lower.blend = 0xC10;
        lower.offsets[0] = 256;
        c.placeLayers(upper, lower);
        world.display.control = 0x1D, world.display.clearColor = 63u << 24;
        // 020CF374
        world.camera.orbit = {0, 0, 0, 0};
        world.camera.lens.sine = int16_t(c.memory.half(0x0206F9D0)), world.camera.lens.cosine = int16_t(c.memory.half(0x0206F9D2));
        world.camera.lens.farZ = 2048 * 4096;
        world.camera.eye = {0, 0xF000, 0x32000}, world.camera.target = {0, 0xF000, 0}, world.camera.up = {0, 4096, 0};
        // 020D0634 and 020D0A1C
        readStorage();
        for (unsigned i = 0; i < 7; ++i) list.entries[i] = i, std::memcpy(pool[i].data(), &save.state[record(i)], sizeof(team::Record));
        for (unsigned i = 0; i < 256; ++i) list.stored[i] = boxed + i;
        list.shown = nobody;
        std::memcpy(pool[nobody].data(), c.memory.at(0x020E924C, sizeof(team::Record)), sizeof(team::Record));
        list.page = 2, list.fade = 0x1000000;
        team::reset(list);
        note = c.memory.allocate(noteSize), sheet = c.memory.allocate(sheetSize);

        // 020D023C
        constexpr unsigned all[][2]{{0x781, 0}, {0x77C, 5}, {0x78B, 15}, {0x787, 16}, {0x785, 17}, {0x780, 1}, {0x77B, 12}, {0x784, 2},
                                    {0x77F, 8}, {0x794, 18}, {0x793, 19}, {0x792, 20}, {0x790, 21}, {0x783, 3}, {0x77E, 13}};
        for (const auto& [file, slot] : all) put(file, slot);
        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 2;
        connect();
        const auto own = team::listPlacements(list);
        for (const auto& p : own.sprites) addSprite(p);
        for (const auto& p : own.windows) list.placing = p.placing, sprites::addWindow(windows, 13, 0, uint16_t(p.y), p.sprite, 1, spriteHost);
        for (unsigned slot : {2u, 3u}) iconColors(slot);
        add(team::statusPlacements(list.placing));
        iconColors(1);
        showFirst();
        c.sound(0, 2);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        input.pen = {uint16_t((in.touching ? 1 : 0) | (in.pressed ? 4 : 0) | (in.released ? 8 : 0)), int16_t(in.x), int16_t(in.y)};
        input.pressed = in.newKeys, input.held = in.keys, input.play = steps.mode;
        const bool over = !runTask(in);
        render();
        if (over)  // 020D3AF0
            for (unsigned i = 0; i < 7; ++i)
                if (team::pages::number(pool[i])) pool[i][0x13] = uint8_t(i == 6 ? 1 : i + 2);
        for (unsigned i = 0; i < 7; ++i) std::memcpy(&save.state[record(i)], pool[i].data(), sizeof(team::Record));
        if (over && steps.mode == CourseTeam::course) meet();
        return !over;
    }
    const CourseTeam& rules() const { return steps; }

private:
    using Task = CourseTeam::Task;
    static constexpr unsigned boxed = 7, nobody = boxed + 256;
    static constexpr uint32_t sheetSize = 0x8000, noteSize = 6144, questionNote = 0x020E9020;
    static constexpr uint32_t record(unsigned place) { return place == 6 ? 0x1124 : 0x1164 + 64 * place; }

    team::List list;
    team::PageInput input;
    team::PageHost pages;
    team::StatusHost status;
    team::Host host;
    CourseTeam steps;
    uint32_t sheet = 0, note = 0;

    void meet() {  // 020CDF80: who waits in the next battle of the course
        std::array<uint16_t, 3> opponents{};
        uint16_t group = 0;
        steps.leave(save.state[0x1B7C], save.state[0x1B71], [&m = console.memory](unsigned course, unsigned battle) {
            std::array<uint8_t, 4> row;
            return std::memcpy(row.data(), m.at(m.word(0x020E91D8 + 4 * course) + 4 * battle, 4), 4), row;
        }, opponents, group);
        for (unsigned i = 0; i < 3; ++i) save.setHalf(0x1080 + 4 * i, opponents[i]);
        save.setHalf(0x109C, group);
    }
    void readStorage() {
        auto& boxes = save.session.boxes;
        save.session.beginLoad();
        int answer = 0;
        while (!(answer = save.poll(save_file::Job::readBoxes))) {}
        for (unsigned i = 0; i < 256; ++i) {
            if (answer == 1) std::memcpy(pool[boxed + i].data(), &boxes[64 * i], 64);
            else std::memcpy(pool[boxed + i].data(), console.memory.at(0x020E924C, 64), 64);
        }
        if (answer != 1) list.flags |= answer == 2 ? 0x200 : 0x400;
        boxes.clear();
    }
    void iconColors(unsigned slot) { console.put(Console::need(console.common, 0x7A4, 0, 4 * 32), console.slot(slot) + 32 * 12); }

    // What waits for its turn. False once both screens are dark.
    bool runTask(const Input& in) {
        bool over = false;
        const auto before = steps.task;
        if (before == Task::release || before == Task::display) turnFigure(pool[list.shown], uint16_t(list.flags));
        steps.flags = uint16_t(list.flags), steps.timer = list.field6, steps.cursor = list.row;
        std::array<uint16_t, 2> light{upper.brightness, lower.brightness};
        steps.step({in.pressed, in.touching, int16_t(in.x), int16_t(in.y), uint16_t(in.newKeys)}, light, [this](auto sound) { console.sound(1, unsigned(sound)); },
                   [this] {
                       sprites::addWindow(windows, 8, 0, 832, questionNote, 1, spriteHost);
                       steps.flags = uint16_t(list.flags), steps.cursor = list.row;  // its setup changes them
                   }, [&] { over = true; },
                   [this] { for (const auto& p : team::teamPlacements(list)) addSprite(p); });
        upper.brightness = light[0], lower.brightness = light[1];
        list.flags = int16_t(steps.flags), list.field6 = steps.timer, list.row = steps.cursor;
        return !over;
    }

    // --- Pages: 020D49D4, 020D4A80 and 020D4B6C
    void highlight(unsigned look) {
        for (unsigned i = 0; i < 3; ++i) put(console.memory.word(0x020E921C + 12 * look + 4 * i), 15 + i);
    }
    void buildPage(int page) {
        const auto from = [&](uint32_t table) { return console.memory.word(table + 4 * unsigned(page)); };
        put(from(0x020E8EAC), 0);
        console.put(Console::need(console.localized, from(0x020E8EBC)), sheet);
        console.queue.push_back({sheet, console.slot(5), sheetSize});
        highlight(unsigned(page));
        put(from(0x020E8ED4), 18), put(from(0x020E8EC4), 21);
        for (const auto& p : team::pagePlacements(page, list)) addSprite(p);
    }

    // --- What the sprites and the windows need
    void connect() {
        connectPages(pages), connectWindows(status);
        pages.random = [this](uint16_t below) { return uint16_t(console.random(below)); };
        pages.startTask = [this](uint32_t) { steps.task = Task::decide; };
        pages.linkLevel = [] { return 0; };
        status.allocatePanel = [this](unsigned, uint32_t) { return note; };
        status.allocationSize = [](uint32_t) { return noteSize; };
        status.panelText = [this](uint32_t to, unsigned message, unsigned x, unsigned y) { text(to, console.message(message), 32, 6, 0, x, y); };
        status.replaceIcon = [this](uint16_t number, uint32_t to) { putIcon(number, to); };
        host.sound = [this](unsigned number) { console.sound(1, number); };
        host.icon = pages.icon;
        host.highlight = [this](unsigned look) { highlight(look); };
        host.buildPage = [this](int page) { buildPage(page); };
        host.window = [this] { sprites::addWindow(windows, 8, 0, 800, 0x020E8FFC, 1, spriteHost); };

        spriteHost = console.spriteHost();
        spriteHost.callback = [this, usual = spriteHost.callback](uint32_t callback, Sprite& s) {
            if (!runList(callback, s) && !runPage(callback, s)) usual(callback, s);
        };
        spriteHost.command = [&m = console.memory, usual = spriteHost.command](uint32_t command, Sprite& s) {
            if (command != 0x020D0C04) return usual(command, s);
            // A picture for some frames, so far from the sprite's own place
            s.wait = uint8_t(m.word(s.script)), s.cell = m.word(s.script + 4);
            s.x = int32_t((s.words[0] + m.word(s.script + 8)) << 16), s.y = int32_t((s.words[1] + m.word(s.script + 12)) << 16);
            s.script += 16;
            return false;
        };
        spriteHost.windowCallback = [this](uint32_t callback, Window& w) { runWindow(callback, w); };
        spriteHost.windowCommand = [](uint32_t, Window&) { return true; };  // gives back the memory of a message
        connectTiles();
    }
    void runWindow(uint32_t callback, Window& w) override {
        if (!team::runStatusWindow(callback, w, list, pool, status)) throw std::runtime_error("The team has a window with an unknown callback: " + std::to_string(callback));
    }
    bool runPage(uint32_t callback, Sprite& s) {
        team::PageSprite p;
        p.update = s.update, p.animation = s.script, p.cell = s.cell, p.x = s.x, p.y = s.y, p.restart = s.wait;
        p.savedX = int32_t(s.field38), p.buffer = s.buffer, p.words = s.words;
        p.counter = s.bytes48[0], p.slot = s.bytes48[1], p.place = s.bytes48[2];
        if (!team::runPageSprite(callback, p, list, pool, input, pages)) return false;
        s.update = p.update, s.script = p.animation, s.cell = p.cell, s.x = p.x, s.y = p.y, s.wait = p.restart;
        s.field38 = uint32_t(p.savedX), s.buffer = p.buffer, s.words = p.words;
        s.bytes48[0] = p.counter, s.bytes48[1] = p.slot, s.bytes48[2] = p.place;
        return true;
    }
    // The list itself and the sprite that turns the pages
    bool runList(uint32_t callback, Sprite& s) {
        switch (callback) {
            case 0x020D432C:
                if (list.page != 2) s.update = 0x020D40DC;
                return true;
            case 0x020D40DC: {
                team::Sprite own{s.update, int32_t(s.cell), s.x, s.y, int32_t(s.buffer), s.words[1]};
                team::frame(list, own, input.pen, pool, host);
                s.update = own.callback, s.cell = uint32_t(own.field10), s.x = own.x, s.y = own.y, s.words[1] = own.shownNumber;
                return true;
            }
        }
        team::Switch own{s.update, s.bytes48[0], s.bytes48[1]};
        switch (callback) {
            case 0x020D46BC: team::startSwitch(list, own); break;
            case 0x020D4498: team::button(list, own, 0, host); break;
            case 0x020D440C: team::button(list, own, 1, host); break;
            case 0x020D4524: team::fadeOut(list, own, lower.offsets[0], host); break;
            case 0x020D45EC: team::fadeIn(list, own, lower.offsets[0], host); break;
            default: return false;
        }
        s.update = own.callback, s.bytes48[0] = own.counter, s.bytes48[1] = own.page;
        return true;
    }
};

} // namespace app
