// The score after a course of battles (Seq_BtlScore, overlay 8, 020A8754, 020A7FC4 and 020A77CC): what the scene loads, its
// frame and what it leaves in the state of the game, on top of the counting in game/battle/course_score.hpp and the pictures
// in score_sprites.hpp.
#pragma once

#include "course_score.hpp"
#include "score_sprites.hpp"
#include "../graphics/tile_list.hpp"
#include "../ultimate/ultimate.hpp"
#include "../console/picture_host.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

// The course is in the state of the game from 0x1B70 on.
struct CourseRecord {
    static constexpr uint32_t place = 0x1B70;
    static battle::Course read(const Storage& save) {
        const auto* at = &save.state[place];
        battle::Course c;
        c.members = at[0], c.layers = at[1], c.minutes = at[2], c.seconds = at[3];
        c.damageDealt = save.word(place + 4), c.damageTaken = save.word(place + 8), c.number = at[12];
        std::copy_n(at + 13, c.bestLayers.size(), c.bestLayers.begin());
        for (unsigned i = 0; i < c.bestScores.size(); ++i) c.bestScores[i] = save.word(place + 20 + 4 * i);
        return c;
    }
    static void write(Storage& save, const battle::Course& c) {
        auto* at = &save.state[place];
        at[0] = c.members, at[1] = c.layers, at[2] = c.minutes, at[3] = c.seconds, at[12] = c.number;
        save.setWord(place + 4, c.damageDealt), save.setWord(place + 8, c.damageTaken);
        std::copy(c.bestLayers.begin(), c.bestLayers.end(), at + 13);
        for (unsigned i = 0; i < c.bestScores.size(); ++i) save.setWord(place + 20 + 4 * i, c.bestScores[i]);
    }
    // 02011F98: a course begins, with everyone who can fight. The field has stored its number in 0x1B7C.
    static void begin(Storage& save) {
        std::fill_n(&save.state[place], 12, uint8_t(0));
        for (unsigned i = 0; i < 6; ++i) save.state[place] += save.half(0x1166 + 64 * i) != 0;
    }
    // 020A9114, after each battle. Returns whether it was won.
    static bool add(Storage& save) {
        const uint32_t own = 0x990 + 888 * save.half(0x10CC);
        const bool won = save.half(0x10E4) == 1;
        auto course = read(save);
        course.add({save.state[0x10D7], save.state[0x10D6], save.word(own + 0x360), save.word(own + 0x35C), won});
        return write(save, course), won;
    }
};

class CourseScreen : public Screen {
public:
    CourseScreen(Console& c, Storage& s) : console((c.begin(8), c)), save(s), rules(CourseRecord::read(s), standing(s), s.half(0x10E4) == 1),
                                          sprites(50), tiles(30), windows(20) {
        upper.control = 0x11F00, upper.layers = {0x3000, 0x3101, 0x3202, 0x3303};  // 020A8F60
        lower.control = 0x11F00, lower.layers = {0x1000, 0x1101, 0x1202, 0x1303};
        upper.blend = lower.blend = 0x1E41, upper.blendAlpha = lower.blendAlpha = 16;
        upper.brightness = lower.brightness = 0x401F;
        c.placeLayers(upper, lower);
        const auto& course = rules.course();
        view.course = course.course(), view.size = course.size(), view.layersWon = course.layers, view.minutes = course.minutes, view.seconds = course.seconds;
        view.damageDealt = course.damageDealt, view.damageTaken = course.damageTaken;
        view.fallenCount = uint8_t(rules.target(battle::CourseScore::fallen) / 500);
        follow();
        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 0;
        load();
        connect();
        for (const auto& p : battle::score::placements) add(p);
        std::memset(c.memory.at(c.slot(15), 2048), 0, 2048), std::memset(c.memory.at(c.slot(20), 2048), 0, 2048);
        c.sound(0, 24);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        const bool going = tick(in);
        follow();
        console.runSprites(sprites, spriteHost);
        sprites::runTiles(tiles, tileHost);
        sprites::runWindows(windows, spriteHost);
        sprites::drawTiles(tiles, tileHost, [this](uint32_t at, unsigned) { return console.memory.half(at); },
                           [this](uint32_t at, unsigned, uint16_t value) { console.memory.writeHalf(at, value); });
        sprites::settleTiles(tiles), sprites::settleWindows(windows);
        console.blank();
        sprites::drawWindows(windows, [this](uint32_t, uint32_t from, uint32_t to, uint32_t bytes) { console.memory.copy(from, to, bytes); });
        if (!going) finish();
        return going;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? lower : upper; }
    void sound(unsigned number) { console.sound(1, number); }

private:
    using Rules = battle::CourseScore;
    using View = battle::ScoreScreen;
    using Sprite = sprites::Sprite;
    using Window = sprites::Window;
    enum class Task { fadeIn, release, pause, score, fadeOut };

    Console& console;
    Storage& save;
    Rules rules;
    View view;
    Task task = Task::fadeIn;
    unsigned marks = 0;  // along the course
    battle::ScoreHost host;
    std::vector<Sprite> sprites;
    std::vector<sprites::TileRect> tiles;
    std::vector<Window> windows;
    sprites::Host spriteHost;
    sprites::TileHost tileHost;
    std::array<sprites::TileLayer, 8> maps{};
    ScreenRegisters upper, lower;
    std::vector<uint16_t> name;

    static uint32_t member(unsigned i) { return 0x1166 + 64 * i; }  // the health of one of the team
    static unsigned standing(const Storage& save) {
        unsigned count = 0;
        for (unsigned i = 0; i < 6; ++i) count += save.half(member(i)) != 0;
        return count;
    }
    // 020A922C and 020A90D4: the best results, and everyone is well again.
    void finish() {
        const auto& course = rules.course();
        CourseRecord::write(save, course);
        save.setHalf(0x15FC, save.half(0x15FE));
        for (unsigned i = 0; i < 6; ++i) save.setHalf(member(i), save.half(member(i) + 2));
    }

    bool tick(const Input& in) {
        switch (task) {
            case Task::fadeIn: if (ultimate::Scene::fade(upper.brightness, lower.brightness, false)) task = Task::release; break;
            case Task::release: if (!in.touching) task = Task::pause; break;
            case Task::pause: task = Task::score; break;
            case Task::score: count(in); break;
            case Task::fadeOut: return !ultimate::Scene::fade(upper.brightness, lower.brightness, true);
        }
        return true;
    }
    void count(const Input& in) {
        const auto step = rules.step();
        const auto line = rules.line();
        rules.update(in.pressed || in.newKeys & Input::a, [this](Rules::Event event, unsigned number) { show(event, number); });
        if (step == Rules::Step::opening || step == Rules::Step::revealing) {  // 020A9A94
            const auto dark = rules.step() == step ? rules.darkness() : 0;
            (step == Rules::Step::opening ? upper : lower).blendAlpha = uint16_t(dark | (16 - dark) << 8);
        }
        if (step == Rules::Step::counting) view.flags |= uint16_t(View::layers << line);
        if (step == Rules::Step::total) view.flags |= View::total;
        if (rules.step() == Rules::Step::closed) task = Task::fadeOut;
    }
    void show(Rules::Event event, unsigned number) {
        using Event = Rules::Event;
        using battle::score::upper;
        constexpr uint32_t marker = 0x020B2C74, record = 0x020B2C2C, label = 0x020B2BF0;
        switch (event) {
            case Event::tick: console.sound(2, 10); break;
            case Event::marker:
                view.placing = marks = number;
                addSprite(upper, int(8 + 24 * number), int(160 - 8 * number), marker);
                if (number) break;
                for (const auto& [x, y, at] : {std::tuple{9, 167, 0x020B2CE0u}, {8, 160, 0x020B2CB0u}, {8, 96, 0x020B2C8Cu}, {4, 172, 0x020B2CC8u}}) addSprite(upper, x, y, at);
                break;
            case Event::label: {
                const uint32_t row = 0x020B2E1C + 12 * number;
                view.placing = number;
                addTiles(15, console.memory.half(row + 2), console.memory.half(row + 4), label);
                break;
            }
            case Event::fanfare: console.sound(0, 48), addTiles(20, 12, 20, 0x020B2D04), addTiles(20, 28, 20, 0x020B2CA4); break;
            case Event::bestLayers: addSprite(upper, 120, 32, record); break;
            case Event::bestScore: addSprite(upper, 120, 56, record); break;
            case Event::complete: sprites::addWindow(windows, 13, 0, 256, 0x020B2CBC, 1, spriteHost); break;
        }
    }
    // What the pictures show of the counting
    void follow() {
        const auto& course = rules.course();
        const auto points = [this](Rules::Line line) { return rules.shown(line); };
        view.column = uint16_t(marks), view.reached = uint8_t(rules.layerReached());
        view.bestLayers = course.bestLayers[course.course()], view.bestScore = course.bestScores[course.course()];
        view.x = uint16_t(rules.x()), view.y = uint16_t(rules.y()), view.climbed = uint16_t(rules.climbed());
        view.layerPoints = uint16_t(points(Rules::layers)), view.timePoints = uint16_t(points(Rules::time)), view.dealtPoints = points(Rules::damageDealt);
        view.completionPoints = uint16_t(points(Rules::completion)), view.takenPoints = points(Rules::damageTaken);
        view.fallenPoints = uint16_t(points(Rules::fallen)), view.defeatPoints = uint16_t(points(Rules::defeat)), view.sum = rules.shownTotal();
    }

    void load() {  // 020A8CAC
        constexpr unsigned all[][2]{{0x757, 0}, {0x752, 4}, {0x75D, 14}, {0x75C, 15}, {0x75B, 16}, {0x75A, 17}, {0x756, 1}, {0x751, 12},
                                    {0x759, 2}, {0x755, 8}, {0x761, 18}, {0x760, 19}, {0x75F, 20}, {0x75E, 21}, {0x758, 3}, {0x754, 13}};
        for (const auto& [file, slot] : all) console.put(Console::need(console.localized, file), console.slot(slot));
    }
    void addSprite(uint32_t screen, int x, int y, uint32_t record) {
        if (!sprites::addSprite(sprites, screen, x, int16_t(y), record, 1, spriteHost)) throw std::runtime_error("The score has too many sprites.");
    }
    void addTiles(unsigned layer, unsigned x, unsigned y, uint32_t record) { sprites::addTiles(tiles, layer, uint16_t(x), uint16_t(y), record, tileHost, 1); }
    void add(const screens::Placement& p) {
        if (p.kind == screens::Placement::sprite) addSprite(p.layer, p.x, p.y, p.record);
        else if (p.kind == screens::Placement::tiles) addTiles(p.layer, unsigned(p.x), unsigned(p.y), p.record);
        else sprites::addWindow(windows, p.layer, uint32_t(p.x), uint16_t(p.y), p.record, 1, spriteHost);
    }

    void connect() {
        host.screen = pictureHost(console, name);
        host.rewarded = [this](uint16_t item) { return save.state[0x1554 + item - 47] != 0; };
        host.reward = [this](uint16_t item) { save.state[0x1554 + item - 47] = 1; };
        // The original also means to mark mineral 61 as found, but shifts the bit out of the word.
        host.consolation = [this] {
            auto& minerals = save.state[0x1504 + 60];
            if (minerals < 99) ++minerals;
        };
        host.titles = [this] {
            const Bytes picture = Console::need(console.localized, 0x753);
            const uint32_t to = console.memory.allocate(uint32_t(picture.size));
            return console.put(picture, to), to;
        };
        spriteHost = console.spriteHost();
        spriteHost.callback = [this, usual = spriteHost.callback](uint32_t callback, Sprite& s) {
            if (!battle::runScoreSprite(callback, s, view, host)) usual(callback, s);
        };
        spriteHost.windowCallback = [this](uint32_t callback, Window& w) { runWindow(callback, w); };
        for (unsigned slot = 14; slot < 22; ++slot) maps[slot - 14] = {console.slot(slot < 18 ? 4 : 8), 2, console.slot(slot), 2048, 0, 0, 32, 32};
        tileHost.layer = [this](uint32_t slot) -> const sprites::TileLayer& { return maps.at(slot - 14); };
        tileHost.read = spriteHost.read;
        tileHost.callback = [this](uint32_t callback, sprites::TileRect& t) {  // the callbacks see it as a window
            static_assert(sizeof(Window) == sizeof t);
            Window w;
            std::memcpy(static_cast<void*>(&w), &t, sizeof w);
            runWindow(callback, w);
            std::memcpy(static_cast<void*>(&t), &w, sizeof w);
        };
        const auto command = [](uint32_t command) {  // these give back the memory of a picture
            if (command < 0x020A9AB0 || command >= 0x020A9B38) throw std::runtime_error("The score has pictures with an unknown command: " + std::to_string(command));
            return true;
        };
        tileHost.command = [command](uint32_t at, sprites::TileRect&) { return command(at); };
        spriteHost.command = [command](uint32_t at, Sprite&) { return command(at); };
        spriteHost.windowCommand = [command](uint32_t at, Window&) { return command(at); };
        tileHost.error = [] { throw std::runtime_error("The score has a number beside its layer."); };
    }
    void runWindow(uint32_t callback, Window& w) {
        if (callback != still && !battle::runScoreWindow(callback, w, view, host)) throw std::runtime_error("The score has a window with an unknown callback: " + std::to_string(callback));
    }
    static constexpr uint32_t still = 0x0201C32C;  // of a picture that does not change any more
};

} // namespace app
