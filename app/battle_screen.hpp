// A battle in the field (overlay 4, 020959FC and 02095C50): the arena, the six fighters and their effects as models, on top
// of the rules in game/battle/. The arena and the controls are on the lower screen, the status of the fighters is above.
// An Ultimate interrupts the battle, which begins a second time after it.
#pragma once

#include <algorithm>
#include <functional>

#include "../game/battle/controls.hpp"
#include "../game/battle/gear.hpp"
#include "../game/battle/programs.hpp"
#include "../game/battle/resources.hpp"
#include "../game/battle/status_display.hpp"
#include "../game/brightness.hpp"
#include "model_world.hpp"
#include "result_screen.hpp"
#include "screen.hpp"
#include "storage.hpp"

namespace app {

// What the battle's programs ask of the console
class BattleServices : public battle::BattleModels {
public:
    void open(Console& c) {
        audio = &c;
        std::memcpy(atan.data(), c.memory.at(0x02075D80, sizeof atan), sizeof atan);
        std::memcpy(sine.data(), c.memory.at(0x02075F84, sizeof sine), sizeof sine);
        c.memory.copyOut(0x0206F47C, sines.data(), unsigned(sizeof sines));
    }
    battle::MovementTables movementTables() { return {atan.data(), sine.data()}; }
    AngleTables angles() const { return {nullptr, sines.data()}; }

    void bindUnit(unsigned index, const battle::Unit& unit, battle::Animation& animation) {
        BattleModels::bindUnit(index, unit, animation);
        fighterBegins(index);
    }
    void bindActor(unsigned index, unsigned model, const battle::Actor& actor, battle::Animation& animation) {
        BattleModels::bindActor(index, model, actor, animation);
        effectBegins(index, model);
    }
    void releaseActor(battle::Actor& actor) { effectEnds(actor); }
    // What the scene does with its models
    std::function<void(unsigned)> fighterBegins;
    std::function<void(unsigned, unsigned)> effectBegins;
    std::function<void(battle::Actor&)> effectEnds;
    std::function<void(battle::Pass)> pass;

    Input pad;
    unsigned step = 0;
    battle::Target destination = battle::Target::none;
    Party team;
    Party& party() { return team; }
    int argument() { return 0; }
    void initialize(battle::Scene&) {}
    void nextStep() { ++step; }
    void exchange() {}
    int syncStatus() { return 1; }
    int waitStatus() { return 1; }
    void endLink() {}
    void change(battle::Target to) { destination = to; }
    void cleanup() {}
    void prepare() { received = waiting, waiting = sampled; }
    bool disconnected() { return false; }
    bool ready() { return true; }
    // The player's keys and whether the opening banner has ended go through two buffers, as they do on their way to another
    // console (02098748, 020986CC): what a frame leaves counts two frames later.
    struct Sent { uint16_t ended = 0, keys = 0; };
    Sent sampled, waiting, received;
    void readPlayer(unsigned player, battle::Input& in) { in.keys = player ? 0 : received.keys; }
    void input(battle::Input& in) { in.keys = pad.keys; }
    void sample(battle::Input&) { sampled.keys = pad.keys; }
    void upload() {}
    void run(battle::Pass now) { pass(now); }
    unsigned scanline() { return 0; }
    void refreshDisplay() {}
    void swapBuffers(int) {}
    template <class T> void submit(const T&) {}
    int timeLimit() { return 0; }
    void fadeScreens() {}

    // Sprites of the lower screen
    std::function<void(uint32_t sprite, int x, int y, uint32_t data)> show;
    std::function<void(unsigned)> loadBanner;
    std::function<void(battle::Unit&, battle::Actor::Effect, int)> number;
    void introSprite(int which, int x, int y) {
        static constexpr uint32_t all[] = {0x020E78A4, 0x020E7874, 0x020E7904, 0x020E7820};
        show(all[which], x, y, 0);
    }
    void banner(battle::Phase phase, int x, int y) {
        show(phase == battle::Phase::loss ? 0x020E7964 : phase == battle::Phase::win ? 0x020E7838 : 0x020E77FC, x, y, 0);
    }
    void highlight(int x, int y) { show(0x020E7994, x, y, 0); }
    void notice(int x, int y) { show(x == 34 || x == 220 ? 0x020E7958 : x == 148 ? 0x020E7808 : 0x020E7934, x, y, 0); }

    // The song of a battle is a stream, by the arena (020C0F20).
    void startMusic() { audio->sounds().stream(audio->memory.at(0x020C0F20 + arena - 16, 1)[0]); }
    void fadeSound(int frames) { audio->sounds().stopStream(frames); }
    void play(int number) { audio->sounds().stream(number); }
    void playSound(unsigned handle, unsigned number) { audio->sound(handle, number); }
    void audioControl(unsigned, unsigned number) { audio->sounds().stopEffect(0, int(number)); }

    Console* audio = nullptr;
    unsigned arena = 16;

    static std::string hex(uint32_t at) {
        char text[12];
        std::snprintf(text, sizeof text, "%08X", unsigned(at));
        return text;
    }
    void unitCallback(uint32_t id, unsigned, battle::Unit&) { throw std::runtime_error("A fighter needs a function that is not recovered: " + hex(id)); }
    void actorCallback(uint32_t id, unsigned, battle::Actor&) { throw std::runtime_error("An effect needs a function that is not recovered: " + hex(id)); }
    bool onContact(uint32_t id, battle::Actor&, battle::Unit&) { throw std::runtime_error("A hit needs a function that is not recovered: " + hex(id)); }
    bool contact(battle::Contact, battle::Actor&, battle::Unit&) { return true; }

private:
    std::array<uint8_t, 512> atan{};
    std::array<int32_t, 1024> sine{};
    std::array<int16_t, 8192> sines{};
};

class BattleScreen : public Screen {
public:
    BattleScreen(Console& c, Storage& s, bool variant, bool returns = false)
        : console(c), save(s), world((c.begin(4), c), 0x80000, 0x10000), effects(battle::Scene::actorCount),
          host(scene, {c.memory.at(base, size), size, base}) {
        host.open(c);
        host.effectBegins = [this](unsigned i, unsigned model) { beginEffect(i, model); };
        host.effectEnds = [this](battle::Actor& a) { close(effects[size_t(&a - scene.actors.data())]); };
        host.fighterBegins = [this](unsigned i) {
            if (!floor.model) {
                prepareEffects({0x020EE440, 0x020EE4D8, 0x020EE570, 0x020F2888, 0x020F17E8, 0x020F1918});  // 02097830
                arena();
            }
            fighter(i);
        };
        host.pass = [this](battle::Pass now) { pass(now); };
        // 02097FA8
        upper.control = 0x11108, upper.layers = {0x2002, 0x2603, 0, 0}, upper.blend = 0x2000;
        lower.control = 0x11F00, lower.layers = {0x0C00, 0x0D01, 0x0E02, 0x0F03};
        upper.brightness = lower.brightness = 0x401F;
        c.placeLayers(upper, lower);
        connect();
        world.display.control = 0x1D, world.display.clearColor = 63u << 24;
        lights();
        world.camera.lens.sine = int16_t(c.memory.half(0x0206F9D0)), world.camera.lens.cosine = int16_t(c.memory.half(0x0206F9D2));  // 020984B4

        host.resources = {{c.memory.at(0x02000000, 0x90000), 0x90000}, {c.memory.at(base, size), size}, c.common.payload};
        for (unsigned i = 0; i < scales.size(); ++i) scales[i] = int32_t(c.memory.word(0x020C9A9C + 4 * i));
        scene.arena.shadowScales = scales.data();
        save.setHalf(0x10A8, returns ? 2 : 0), save.setHalf(0x10AA, variant);
        save.setHalf(0x10CA, 2), save.setHalf(0x10CC, 0), save.setHalf(0x10CE, 1);  // 0209806C: two sides, the player's is the first
        if (!returns) save.setHalf(0x10B2, uint16_t(16 + save.half(0x109C)));
        host.arena = save.half(0x10B2);
        if (!host.enterField({save.state.data(), 0x1600}, 0, c.localized.payload)) throw std::runtime_error("The battle cannot begin.");
        scene.top = scene.bottom = 0x401F;
        openStatus(), openControls();
        host.step = 1;
        blank();
    }

    // 02096E98: a frame of the battle takes two of the display.
    bool frame(const Input& in) override {
        if (rests = !rests; !rests) return host.destination == battle::Target::none;
        console.clearSprites();
        host.pad = in, scene.signals = {host.waiting.ended, 0};
        scene.dispatch(scene.combat.mode, host.step, host);
        upper.brightness = uint16_t(scene.top), lower.brightness = uint16_t(scene.bottom);
        if (host.step >= 2) scene.dispatch(scene.combat.mode, 2, host);
        draw();
        blank();
        return host.destination == battle::Target::none;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? lower : upper; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    bool mainBelow() const override { return true; }

    battle::Target left() const { return host.destination; }
    // For tests: how much health everyone has left
    void setHealth(unsigned side, int16_t hp) {
        for (auto& h : scene.combat.teams[side].hp)
            if (h > 0) h = hp;
    }
    // Where everyone stands: health, species and place
    std::vector<int> standing() const {
        std::vector<int> all;
        for (unsigned i = 0; i < 6; ++i) {
            const auto& u = scene.units[i];
            all.insert(all.end(), {u.present | int(u.flags) << 1 | int(u.state) << 16, scene.combat.teams[i / 3].hp[i % 3], int(u.species), u.position.x, u.position.y, u.position.z});
        }
        return all;
    }
    bool won() const { return scene.combat.won == 1; }
    // For the scene of an Ultimate, after which the battle goes on
    void interrupt() { host.encounter().store(scene, save.state.data()); }
    // 0209C3B8: the health and the used item. After a victory the result scene does this.
    void keep() {
        save.setHalf(0x10E4, won());
        if (save.half(0x10AA) == 1) {  // 02096D20: a battle of a course. Its score needs more, and a defeat ends it.
            interrupt();
            return Aftermath::keep(save, scene.combat, scene.records, scene.combat.local, {host.team(0), host.team(1)});
        }
        if (won()) return Aftermath::keep(save, scene.combat, scene.records, scene.combat.local, {host.team(0), host.team(1)});
        Party team = *Party::decode({save.state.data(), 0x1600});
        scene.records.store(team, scene.combat, scene.turns[scene.combat.local]);
        save.setHalf(0x15FC, team.hp);
        for (unsigned i = 1; i < team.members.size(); ++i) save.setHalf(0x1126 + 64 * i, team.members[i]);
        std::copy(team.inventory.begin(), team.inventory.end(), &save.state[0x1554]);
        save.state[0x1579] = team.selectedItem;
    }
    const battle::Scene& rules() const { return scene; }

private:
    static constexpr uint32_t base = 0x020957E0, size = 0x75120;
    using Triple = title::Triple;

    // One model of the scene's list with its textures and up to four clips, each with a time of its own
    struct Figure {
        model_scene::Model place;
        std::unique_ptr<ModelWorld::Actor> model;
        std::shared_ptr<ModelWorld::Dress> dress;
        std::array<std::vector<uint8_t>, 4> clips;
        int pose = -1;
        unsigned jointClip = 0;         // the one that the time of the bones comes from
        std::vector<unsigned> earlier;  // those before it
    };
    using Dress = std::shared_ptr<ModelWorld::Dress>;
    // What a fighter wears (020A2520), with the times of its clips
    struct Worn {
        battle::Gear gear;
        Figure figure;
        Bytes record;
        std::array<AnimationTrack, 4> tracks{};
    };
    struct Fighter {
        Figure body, shade;
        Bytes record;
        std::array<Worn, 4> worn;
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<Figure> effects;
    std::vector<Figure*> list;  // in the order of drawing
    battle::Scene scene;
    battle::Programs<BattleServices> host;
    std::array<int32_t, 32> scales{};
    std::array<Fighter, 6> fighters;
    Figure floor, backdrop;
    std::array<Bytes, 6> items;  // the leader's equipment
    struct Prepared { std::vector<uint8_t> model; Dress dress; };
    std::array<Prepared, 178> prepared;  // 020A0AB0: the effects' files
    ScreenRegisters upper, lower;  // of the main part of the display, which is below, and of the other
    bool rests = false;

    // The displays: sprites over the arena, windows for the pictures of the buttons and names, rectangles of the status
    using Sprite = sprites::Sprite;
    using Window = sprites::Window;
    using Status = battle::StatusDisplay;
    using Controls = battle::ControlDisplay;
    std::vector<Sprite> sprites = std::vector<Sprite>(28);
    std::vector<Window> windows = std::vector<Window>(40);
    std::vector<sprites::TileRect> tiles = std::vector<sprites::TileRect>(34);
    sprites::Host spriteHost;
    sprites::TileHost tileHost;
    std::array<sprites::TileLayer, 2> maps{};
    Status status;
    Controls controls;
    uint32_t digits = 0;     // the pictures of the numbers of damage, 32 bytes for each sprite

    void blank() {
        console.blank();
        sprites::drawWindows(windows, [this](uint32_t, uint32_t from, uint32_t to, uint32_t bytes) { console.memory.copy(from, to, bytes); });
    }
    void put(unsigned number, unsigned slot, uint32_t from = 0) {
        const auto data = Console::unpack(Console::need(console.localized, number));
        console.memory.write(console.slot(slot) + from, data.data(), uint32_t(data.size()));
    }
    void connect() {
        auto& m = console.memory;
        // 02097D88
        static constexpr unsigned packed[][2]{{0x62D, 2}, {0x624, 8}, {0x630, 21}, {0x631, 20}, {0x632, 19}, {0x633, 18}, {0x62E, 1}, {0x625, 12}};
        for (const auto& [number, slot] : packed) put(number, slot);
        for (const auto& [number, slot] : {std::pair{0x418u, 0u}, {0x416u, 5u}, {0x41Au, 15u}}) console.put(Console::need(console.common, number), console.slot(slot));
        put(0x62F, 1, 2 * 96), put(save.half(0x10AA) == 1 ? 0x62C : 0x628, 12, 32 * 256);  // how it begins

        host.loadBanner = [this](unsigned number) { put(number, 12, 32 * 256); };
        host.show = [this](uint32_t sprite, int x, int y, uint32_t data) { sprites::addSprite(sprites, 0x07000000, x, int16_t(y), sprite, data, spriteHost); };
        host.number = [this](battle::Unit& unit, battle::Actor::Effect effect, int amount) {  // 020A1C28
            const auto at = world.project({unit.position.x, 0x10000, unit.position.z}).pixel;
            host.show(effect == battle::Actor::Effect::heal ? 0x020E78B0 : 0x020E7880, at.x, at.y, uint32_t(amount));
        };
        digits = m.allocate(32 * uint32_t(sprites.size()));

        spriteHost = console.spriteHost();
        const auto word = [&m](uint32_t at) { return m.word(at); };
        spriteHost.callback = [this, word, usual = spriteHost.callback](uint32_t callback, Sprite& s) {
            if (callback == 0x020A8798 || callback == 0x020A8928) return Controls::rise(s);
            if (callback == 0x020A87EC || callback == 0x020A897C) return raise(s, Controls::digitPictures[callback == 0x020A897C]);
            if (!controls.run(callback, s, word, [] { return 0; })) usual(callback, s);
        };
        spriteHost.command = [this, usual = spriteHost.command](uint32_t command, Sprite& s) {
            return Controls::announce(command, scene.combat.flags, host.sampled.ended) || usual(command, s);
        };
        spriteHost.windowCallback = [this](uint32_t callback, Window& w) {
            StatusHost files{*this, w.data};
            if (callback != 0x0201CAB0 && !controls.run(callback, w) && !status.run(callback, w, person(w.data), files)) unknown(callback);
        };
        spriteHost.windowCommand = [usual = spriteHost.windowCommand](uint32_t command, Window& w) {
            return command == 0x0209A768 || usual(command, w);  // gives back the memory of a text
        };
        maps = {{{console.slot(8), 2, console.slot(18), 2048, 0, 0, 32, 32}, {console.slot(8), 2, console.slot(19), 2048, 0, 0, 32, 32}}};
        tileHost.layer = [this](uint32_t slot) -> const sprites::TileLayer& { return maps.at(slot - 18); };
        tileHost.read = word;
        tileHost.callback = [this](uint32_t callback, sprites::TileRect& t) {
            StatusHost files{*this, t.data};
            if (!status.run(callback, t, person(t.data), files)) unknown(callback);
        };
        tileHost.command = [](uint32_t command, sprites::TileRect&) { return command == 0x0209A768 || (unknown(command), false); };
        tileHost.error = [] { throw std::runtime_error("The battle has a number beside its layer."); };
    }
    static void unknown(uint32_t at) { throw std::runtime_error("The battle's display needs a function that is not recovered: " + BattleServices::hex(at)); }
    void raise(Sprite& s, uint32_t picture) {
        const uint32_t own = digits + 32 * uint32_t(&s - sprites.data());
        Controls::Digits parts;
        console.memory.copyOut(picture, parts.data(), sizeof parts);
        Controls::raise(s, parts, own, s.data);
        for (unsigned i = 0; i < parts.size(); ++i) console.memory.writeHalf(own + 2 * i, parts[i]);
    }

    // What the displays show. The data of a window or a rectangle is the fighter's place plus one.
    std::array<Status::Fighter, 6> people{};
    const Status::Fighter* person(uint32_t data) const { return data ? &people[data - 1] : nullptr; }
    void look() {
        const auto& combat = scene.combat;
        const unsigned own = combat.local;
        for (unsigned i = 0; i < people.size(); ++i) {
            const auto& unit = scene.units[(i + 3 * own) % 6];
            people[i] = {unit.kind, unit.species, unit.maxHp, combat.teams[(i / 3 + own) % 2].hp[i % 3]};
        }
        status.clock = {combat.timer.hundredths, combat.timer.seconds, combat.timer.minutes};
        const auto& pad = scene.actions[own];
        controls.charge = pad.charge, controls.reserve = pad.reserve, controls.available = pad.available;
        controls.lock = pad.lock, controls.mode = pad.mode, controls.heldSelect = pad.heldSelect, controls.weapon = combat.teams[own].variant;
        controls.flags = combat.flags, controls.combo = combat.combo, controls.course = save.half(0x10A8), controls.layer = save.state[0x1B71], controls.side = uint8_t(own);
        const auto menu = [&](unsigned slot, unsigned page) { return console.memory.word(host.script(3 * own + slot).definition + 4 * page); };
        for (unsigned i = 0; i < controls.icons.size(); ++i) controls.icons[i] = console.memory.half((pad.menu ? pad.menu : menu(0, 0)) + 16 * i + 2);
        for (unsigned i = 0; i < controls.fighters.size(); ++i) {
            const auto& unit = scene.units[3 * own + i];
            auto& f = controls.fighters[i];
            f = {unit.present, combat.teams[own].hp[i], {unit.timers[2], unit.timers[3]}, 0};
            if (const uint32_t commands = unit.present ? menu(i, 1) : 0) f.price = uint8_t(console.memory.word(commands + 12) >> 24);
        }
    }
    struct StatusHost {
        BattleScreen& screen;
        uint32_t data;
        Memory& memory() { return screen.console.memory; }
        const battle::Unit& unit() const { return screen.scene.units[(data - 1 + 3 * screen.scene.combat.local) % 6]; }
        uint32_t buffer(unsigned bytes, uint32_t) { return memory().allocate(bytes); }
        void put(uint32_t buffer, unsigned index, uint16_t tile) { memory().writeHalf(buffer + 2 * index, tile); }
        uint32_t barTiles(unsigned index) { return memory().word(Status::bars + 4 * index); }
        void ink(int color) { screen.console.text.ink = uint8_t(color); }
        void write(uint32_t to, const std::vector<uint16_t>& line, unsigned columns) {
            screens::ScreenHost::Text t;
            t.columns = columns, t.rows = 1, t.mode = 2;
            screen.console.write(to, line, t);
        }
        void nothing(uint32_t, unsigned) {}
        void message(uint32_t to, unsigned number, unsigned columns) { write(to, screen.console.message(number), columns); }
        void nameOf(uint32_t to, unsigned columns, unsigned kind) {
            const auto& u = unit();
            if (kind == Status::Fighter::spectrobe) return write(to, Console::textOf({&screen.save.state[0x1164 + 64 * (u.slot - 1)], 64}, 32), columns);
            const auto row = battle::BattleCatalog::usa(screen.host.resources.main, screen.console.localized.payload).species(3, u.species);
            write(to, Console::textOf(row, kind == Status::Fighter::enemy ? 24 : 2), columns);
        }
        void station(uint32_t, unsigned, unsigned) { throw std::runtime_error("Battles with another console are not connected."); }
        void copy(uint32_t from, uint32_t to, unsigned bytes) { memory().copy(from, to, bytes); }
        void picture(unsigned file, unsigned row, uint32_t layer, unsigned at) {
            screen.console.put(Console::need(screen.console.common, file, 512 * row, 512), screen.console.slot(layer) + 32 * at);
        }
        void species(unsigned number, uint32_t layer, unsigned at) { picture(0x79E, speciesTableRow(number), layer, at); }
        void enemy(unsigned number, uint32_t layer, unsigned at) { picture(0x79B, *speciesRow(3, number), layer, at); }
        unsigned element(unsigned number) { return Console::need(screen.console.localized, 0x7D2).half(80 * speciesTableRow(number) + 78) & 7; }
        void enemyColors(unsigned number, unsigned palette) {  // 02022B60 and 02021FFC
            const unsigned colors = memory().half(0x0206EFF8 + 2 * *speciesRow(3, number));
            screen.console.put(Console::need(screen.console.common, 0x7A1, 32 * colors, 32), screen.console.slot(2) + 32 * palette);
        }
        void clear(uint32_t layer, unsigned at) { std::memset(memory().at(screen.console.slot(layer) + 32 * at, 512), 0, 512); }
        uint16_t* map() { return reinterpret_cast<uint16_t*>(memory().at(screen.console.slot(20), 2048)); }
    };
    void openStatus() {  // 020987D8
        console.text.spacing[2] = 0;
        console.put(Console::need(console.common, 0x7A4, 0, 4 * 32), console.slot(2) + 32 * 9);
        look();
        status.mode = uint16_t(scene.combat.mode), status.encounter = save.half(0x10B2), status.layer = int8_t(save.state[0x1B71]);
        for (unsigned i = 0; i < 2; ++i) {
            const auto& team = host.team(i ? 1 - scene.combat.local : scene.combat.local);
            status.sides[i].elements = team.stages;
            for (unsigned k = 0; k < 4; ++k) status.sides[i].reserve[k] = {team.members[3 + k].kind, uint16_t(team.members[3 + k].hp)};
        }
        const auto add = [this](const Status::Placement& p) {
            const uint32_t data = p.place < 0 ? 0 : uint32_t(p.place + 1);
            if (p.layer == 8) sprites::addWindow(windows, 8, 0, p.y, p.what, data, spriteHost);
            else sprites::addTiles(tiles, p.layer, p.x, p.y, p.what, tileHost, data);
        };
        for (const auto& p : Status::layout) add(p);
        for (const auto& p : Status::lastCorners) add(p);
    }
    void openControls() {  // 0209708C
        for (const auto& p : Controls::layout) host.show(p.what, p.x, p.y, 0);
        host.show(Controls::escape.what, Controls::escape.x, Controls::escape.y, 0);
        std::array<uint32_t, 3> pictures{};  // files 0x621 to 0x623
        for (unsigned i = 0; i < pictures.size(); ++i) {
            const auto data = Console::unpack(Console::need(console.localized, 0x621 + i));
            console.memory.write(pictures[i] = console.memory.allocate(uint32_t(data.size())), data.data(), uint32_t(data.size()));
        }
        for (const auto& s : Controls::strips) sprites::addWindow(windows, 12, pictures[s.file - 0x621], s.row, s.what, 0, spriteHost);
    }

    std::vector<uint8_t> file(unsigned number) const {
        const auto data = Console::need(console.common, number);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    Dress textures(unsigned number) {
        return Dress(world.textures(file(number)).release(), [this](ModelWorld::Dress* old) { world.release(*old), delete old; });
    }
    // 0201A594 puts a model before all others, 0201A528 behind them.
    void open(Figure& f, std::vector<uint8_t> model, Dress dress, bool first = false) {
        close(f);
        f.model = world.actor(std::move(model)), f.dress = std::move(dress);
        ModelWorld::dress(*f.model, *f.dress);
        list.insert(first ? list.begin() : list.end(), &f);
    }
    void close(Figure& f) {
        list.erase(std::remove(list.begin(), list.end(), &f), list.end());
        f = {};
    }
    static Triple even(int scale) { return {scale, scale, scale}; }
    void arena() {  // 020A3204
        const auto& stage = *host.arenaOfBattle();
        auto model = file(stage.floor.model);
        open(floor, std::move(model), textures(stage.floor.texture), true);
        floor.place.yaw = stage.floor.yaw, floor.place.scale = even(stage.floor.scale);
        model = file(stage.backdrop.model);
        open(backdrop, std::move(model), textures(stage.backdrop.texture));
        backdrop.place.yaw = stage.backdrop.yaw, backdrop.place.scale = even(stage.backdrop.scale), backdrop.place.position = {0, 0x4000, 0};
    }

    // 020A0AB0. The other effects share the textures of the first four, if they use the same.
    void prepareEffect(unsigned number) {
        auto& p = prepared.at(number);
        if (!p.model.empty()) return;
        const auto record = host.resources.actorModel(number);
        p.model = file(record.half(0));
        const unsigned texture = record.half(2);
        bool shared = false;
        for (unsigned i = 0; number > 3 && i < 4; ++i) shared |= host.resources.actorModel(i).half(2) == texture;
        if (!shared) return void(p.dress = textures(texture));
        for (unsigned i = 0; i < 4; ++i)
            if (host.resources.actorModel(i).half(2) == texture) p.dress = prepared[i].dress;
        if (!p.dress) throw std::runtime_error("The textures of an effect are not loaded.");
    }
    void prepareEffects(std::initializer_list<uint32_t> rows) {
        for (const uint32_t row : rows) prepareEffect(console.memory.half(row + 34));
    }
    void beginEffect(unsigned i, unsigned number) {  // 020A0688
        prepareEffect(number);
        open(effects[i], prepared[number].model, prepared[number].dress);
        effects[i].place.mode = model_scene::DrawMode::hidden;
    }

    // 0209B1E8: the shadow, the body, what it wears and the effects of its attacks
    void fighter(unsigned i) {
        const auto& unit = scene.units[i];
        if (!unit.present) return;
        auto& f = fighters[i];
        const auto definition = host.script(i).definition;
        const auto word = [&](uint32_t at) { return console.memory.word(at); };
        unsigned color = 0, shape = 0;
        if (unit.kind == 1) leaderItems();
        else if (unit.side == scene.combat.local) color = save.state[0x1164 + 64 * (unit.slot - 1) + 16], shape = save.state[0x1164 + 64 * (unit.slot - 1) + 18] >> 1 & 3;
        const auto look = [&](unsigned slot) { return items[slot].data ? items[slot].word(76) >> 18 & 3 : 0; };

        auto model = file(unit.side == scene.combat.local ? 0x127 : 0x128);
        open(f.shade, std::move(model), textures(unit.side ? 0x11E : 0x11F), true);
        f.record = host.resources.unitModel(unit.kind, unit.species);
        model = file(f.record.half(0));
        open(f.body, std::move(model), textures(unit.kind == 1 ? console.memory.half(0x020775D8 + 2 * look(5)) : f.record.half(2 + 2 * color)));
        f.shade.place.mode = f.body.place.mode = model_scene::DrawMode::hidden;

        static constexpr uint32_t leaders[] = {0x02077600, 0x020775F4, 0x0207760C, 0x02077618};
        for (unsigned slot = 0; slot < f.worn.size(); ++slot) {
            const uint32_t scripts = unit.kind == 1 ? items[slot].data ? word(0x020E7ADC + 4 * slot) : 0 : word(definition + 0xEC + 16 * shape + 4 * slot);
            if (!scripts) continue;
            auto& w = f.worn[slot];
            const uint32_t at = unit.kind == 1 ? word(leaders[slot] + 4 * look(slot)) : f.record.word(0x98 + 16 * shape + 4 * slot);
            w.record = {console.memory.at(at, 24 + 8 * 16), 24 + 8 * 16};
            model = file(w.record.half(0));
            open(w.figure, std::move(model), textures(unit.kind == 1 && slot == 3 ? console.memory.half(0x020775E0 + 2 * look(5)) : w.record.half(2 + 2 * color)));
            w.figure.place.mode = model_scene::DrawMode::hidden;
            w.gear.begin(scripts, wearer(i), uint16_t(unit.side), console.memory.half(scripts + 14), console.memory.half(scripts + 12), word(scripts + 16));
            w.gear.flags |= battle::Gear::following(word(scripts));
            for (unsigned k = 0; k < 4; ++k) w.gear.clips[k].loaded = w.tracks[k].present = w.record.half(16 + 2 * k) != 0;
        }
        for (uint32_t effects = word(definition + 0x11C); effects && word(effects); effects += 4) prepareEffects({word(effects)});
    }
    void leaderItems() {  // 02016B90
        static constexpr unsigned order[] = {0, 1, 2, 5, 4, 3};
        const auto catalog = battle::BattleCatalog::usa(host.resources.main, console.localized.payload);
        for (unsigned i = 0; i < items.size(); ++i) {
            const unsigned id = save.state[0x1574 + order[i]];
            items[i] = id || i == 3 ? catalog.item(id ? id : 67) : Bytes{};
        }
    }

    battle::Gear::Wearer wearer(unsigned i) {
        const auto& unit = scene.units[i];
        const auto& script = host.script(i);
        battle::Gear::Wearer w;
        w.species = unit.species, w.health = scene.combat.teams[i / 3].hp[i % 3];
        w.state = unit.state, w.action = unit.action, w.reaction = script.phase, w.ending = script.previousPhase;
        w.left = uint32_t(unit.radius);
        w.offset = {unit.offset.x, unit.offset.z, unit.offset.y}, w.at = {unit.center.x, unit.center.y, unit.altitude};
        w.angles = {unit.rotation[0].angle, unit.rotation[1].angle, unit.rotation[2].angle};
        w.clip = script.animation.index, w.clipMode = script.animation.options;
        for (unsigned k = 0; k < 4; ++k) {
            const auto& t = script.animation.tracks[k];
            w.clips[k] = {t.present, uint32_t(t.frame), t.finished, t.playing, t.loop, uint32_t(t.speed)};
        }
        return w;
    }
    // What the scripts of worn models ask for
    struct GearHost {
        BattleScreen& screen;
        unsigned index;
        Worn& worn;
        uint32_t word(uint32_t at) { return screen.console.memory.word(at); }
        unsigned level(unsigned slot) { return screen.items[slot].data ? screen.items[slot].word(76) >> 20 & 15 : 0; }
        void bind(unsigned part, unsigned clip) {
            const auto number = int16_t(worn.record.half(24 + 8 * clip + 2 * part));
            if (auto length = screen.length(worn.record.half(16 + 2 * part), number)) worn.tracks[part].start(*length);
            worn.gear.clips[part].frame = 0, worn.gear.clips[part].over = false;
        }
        void sound(uint32_t handle, uint32_t number) { screen.console.sound(handle, number); }
        void aim(uint16_t cone, int32_t distance) {
            auto& unit = screen.scene.units[index];
            const auto aim = unit.aim;
            battle::Targeting{screen.scene.units, screen.scene.combat, screen.host.movementTables()}.nearest(unit, cone, distance);
            unit.candidate = unit.aim, unit.aim = aim;
        }
        void forget() { screen.scene.units[index].candidate = {}; }
        void launch(const battle::Gear::Launch& l) {
            battle::Launch request{l.row, l.argument, int(l.first), int(l.second << 12), {l.offset[0], l.offset[1], l.offset[2]}};
            if (l.place >= 0) request.source = battle::Launch::Source::teammate, request.teammate = unsigned(l.place);
            screen.host.launch(index, request);
        }
        bool command(uint32_t at, battle::Gear&, bool&) { throw std::runtime_error("Equipment needs a function that is not recovered: " + BattleServices::hex(at)); }
    };
    std::optional<uint16_t> length(unsigned number, int16_t clip) const {
        if (!number) return {};
        return ClipBank{console.common.entry(number)}.selectedLength(clip);
    }

    template <class F> void eachWorn(F&& f) {
        for (unsigned i = 0; i < fighters.size(); ++i)
            for (auto& w : fighters[i].worn)
                if (w.gear.scripts) f(i, w);
    }
    void pass(battle::Pass now) {
        using Pass = battle::Pass;
        auto& m = console.memory;
        switch (now) {
        case Pass::beginSprites: look(), sprites::runWindows(windows, spriteHost); break;
        case Pass::animateSprites: look(), sprites::runList(sprites, spriteHost); break;
        case Pass::update1BE0C: sprites::runTiles(tiles, tileHost); break;
        case Pass::update1BBA8:
            sprites::drawTiles(tiles, tileHost, [&](uint32_t at, unsigned) { return m.half(at); }, [&](uint32_t at, unsigned, uint16_t v) { m.writeHalf(at, v); });
            break;
        case Pass::finishSprites: sprites::settle(sprites); break;
        case Pass::endSprites: sprites::settleWindows(windows); break;
        case Pass::update1BEC8: sprites::settleTiles(tiles); break;
        case Pass::updateAuxiliary:  // 020A244C
            eachWorn([&](unsigned i, Worn& w) {
                if (w.gear.active() && !w.gear.tick(uint16_t(scene.combat.teams[i / 3].variant)) && host.does(w.gear.update))
                    throw std::runtime_error("Equipment needs a function that is not recovered: " + BattleServices::hex(w.gear.update));
            });
            break;
        case Pass::auxiliaryScripts:  // 020A22BC
            eachWorn([&](unsigned i, Worn& w) {
                for (unsigned k = 0; k < 4; ++k) w.gear.clips[k].frame = uint32_t(w.tracks[k].frame), w.gear.clips[k].over = w.tracks[k].finished;
                const auto fighter = wearer(i);
                GearHost services{*this, i, w};
                w.gear.step(&fighter, services);
                tracks(w);
            });
            break;
        case Pass::publishAuxiliary: publish(); break;
        case Pass::finishAuxiliary: eachWorn([](unsigned, Worn& w) { w.gear.settle(); }); break;
        case Pass::submitSprites:  // the effects' places are known now (0209FBA4)
            for (unsigned i = 0; i < effects.size(); ++i) {
                const auto& actor = scene.actors[i];
                if (!actor.active() || !effects[i].model) continue;
                stand(effects[i], actor.rotation, actor.position);
                effects[i].place.scale = {actor.scale.x, actor.scale.z, actor.scale.y};
                effects[i].place.mode = model_scene::DrawMode(actor.modelFlags);
            }
            console.drawSprites(sprites);
            break;
        case Pass::resetGeometry:  // 020198A4 has moved all clips on
            eachWorn([](unsigned, Worn& w) { for (auto& t : w.tracks) t.advance(); });
            break;
        default: break;
        }
    }
    static void tracks(Worn& w) {
        for (unsigned k = 0; k < 4; ++k) {
            auto& t = w.tracks[k];
            const auto& c = w.gear.clips[k];
            t.frame = int(c.frame), t.playing = c.running, t.loop = c.once, t.speed = int(c.speed);
        }
    }
    static void stand(Figure& f, const std::array<battle::Rotation, 3>& r, const Vector3& at) {
        f.place.yaw = uint16_t(r[0].angle >> 12), f.place.pitch = uint16_t(r[1].angle >> 12), f.place.roll = uint16_t(r[2].angle >> 12);
        f.place.position = {at.x, at.y, at.z};
    }
    void publish() {  // The end of 0209A794, and 020A2038
        for (unsigned i = 0; i < fighters.size(); ++i) {
            const auto& unit = scene.units[i];
            auto& f = fighters[i];
            if (!unit.active() || !f.body.model) continue;
            const auto& script = host.script(i);
            stand(f.body, unit.rotation, unit.position);
            f.body.place.scale = even(unit.scale), f.body.place.mode = model_scene::DrawMode(script.phase);
            f.shade.place.position = {unit.position.x, 4096, unit.position.z}, f.shade.place.scale = {unit.shadowScale, 4096, unit.shadowScale};
            f.shade.place.mode = model_scene::DrawMode(script.previousPhase);
        }
        eachWorn([&](unsigned i, Worn& w) {
            if (!w.gear.active()) return;
            const auto& o = scene.arena.origin;
            const auto pose = w.gear.follow(wearer(i), scene.units[i].present, {o.x, o.z, o.y});
            tracks(w);
            w.figure.place.position = {pose.at[0], pose.at[2], pose.at[1]};
            w.figure.place.yaw = pose.angles[0], w.figure.place.pitch = pose.angles[1], w.figure.place.roll = pose.angles[2];
            w.figure.place.scale = even(int(console.memory.word(w.gear.scripts + 20))), w.figure.place.mode = model_scene::DrawMode(pose.look);
        });
    }

    // 0209859C: from above, with the middle ones from the sides
    void lights() {
        const auto high = int16_t(-(int32_t(console.memory.word(0x02075F84 + 0x5C0)) >> 16));
        const auto front = int16_t(int32_t(console.memory.word(0x02075F84 + 0x1C0)) >> 16);
        world.surroundings.lights = {{{{0, high, front}, 0x7FFF}, {{4096, high, front}, 0x4210}, {{-4096, high, front}, 0x4210}, {{0, high, front}, 0x7FFF}}};
    }

    // 0209F2F8, 020A1F40 and 020A3144: four clips for a pose. `rows` is where the numbers begin, `files` where the files are.
    template <class Tracks> void pose(Figure& f, Bytes record, unsigned files, unsigned rows, int index, const Tracks& now) {
        if (!f.model) return;
        if (f.pose != index) {
            f.pose = index;
            f.model->animation = {}, f.earlier.clear(), f.jointClip = 0;
            for (unsigned i = 0; i < 4; ++i) {
                const unsigned number = record.half(files + 2 * i);
                if (!number) continue;
                if (f.clips[i].empty()) f.clips[i] = file(number);
                const int clip = int16_t(record.half(rows + 8 * index + 2 * i));
                if (clip < 0) continue;
                // Some effects have a second motion for the bones, or the same one again. The game draws the average.
                const auto joints = f.model->animation.joints;
                ModelWorld::bind(*f.model, f.clips[i], unsigned(clip));
                if (joints && f.clips[i][1] == 'C') f.model->animation.layers.push_back({*joints, 0}), f.earlier.push_back(f.jointClip);
                if (f.clips[i][1] == 'C') f.jointClip = i;
            }
        }
        for (unsigned i = 0; i < 4; ++i)
            if (!f.clips[i].empty()) f.model->animation.*timeOf(f.clips[i]) = now[i].frame;
        if (f.model->animation.joints) f.model->animation.jointTime = now[f.jointClip].frame;
        for (size_t i = 0; i < f.earlier.size(); ++i) f.model->animation.layers[i].time = now[f.earlier[i]].frame;
    }
    static int ModelAnimation::*timeOf(const std::vector<uint8_t>& file) {
        switch (file[1]) {  // BCA0, BMA0, BTA0, BTP0 and BVA0
            case 'M': return &ModelAnimation::colorTime;
            case 'T': return file[2] == 'P' ? &ModelAnimation::patternTime : &ModelAnimation::textureTime;
            case 'V': return &ModelAnimation::visibilityTime;
            default: return &ModelAnimation::jointTime;
        }
    }
    void draw() {
        for (unsigned i = 0; i < fighters.size(); ++i) {
            auto& f = fighters[i];
            if (!f.body.model) continue;
            if (!scene.units[i].present) {
                close(f.body), close(f.shade);
                continue;
            }
            const auto& animation = host.script(i).animation;
            pose(f.body, f.record, 16, 24, animation.index, animation.tracks);
        }
        eachWorn([&](unsigned, Worn& w) { pose(w.figure, w.record, 16, 24, w.gear.clip, w.tracks); });
        for (unsigned i = 0; i < effects.size(); ++i) {
            if (!effects[i].model) continue;
            const auto& script = host.actorScript(i);
            pose(effects[i], host.resources.actorModel(script.model), 12, 20, script.animation.index, script.animation.tracks);
        }
        floor.place.yaw = host.arenaOfBattle()->floor.yaw, backdrop.place.yaw = host.arenaOfBattle()->backdrop.yaw;  // some turn
        world.camera.eye = scene.camera.eye, world.camera.target = scene.camera.focus, world.camera.up = scene.camera.up;
        world.aim(), world.clear(), world.clearMatrices();
        struct Drawing {
            ModelWorld& world;
            const std::vector<Figure*>& list;
            unsigned next = 0;  // the figure that comes now, and behind the last one the place of the origin
            // Whole models have the camera in the projection matrix, single shapes do not (02019A74).
            void place(const Triple& scale, const title::Rotation& r, const Triple& at) {
                using Mode = model_scene::DrawMode;
                while (next < list.size() && (list[next]->place.mode == Mode::hidden || list[next]->place.mode == Mode::hiddenAgain)) ++next;
                if (next < list.size() && list[next]->place.mode != Mode::firstShape) world.placeUnderCamera(scale, r, at);
                else world.place(scale, r, at);
            }
            void placeUnder(const std::array<int32_t, 12>&, const Triple&, const title::Rotation&, const Triple&) { missing(); }
            ModelWorld::Actor& figure() { return *list[next++]->model; }
            void firstShape(const model_scene::Model&) { world.drawFirstShape(figure()); }
            void model(const model_scene::Model&) { world.drawPosed(figure()); }
            static void missing() { throw std::runtime_error("A model of the battle is drawn in a way that is not connected."); }
        } drawing{world, list};
        std::vector<model_scene::Model*> places;
        for (auto* f : list) places.push_back(&f->place);
        model_scene::draw(places, world.angles, drawing);
        world.send(0x50, {3});
    }
};

} // namespace app
