// The credits (Seq_Staff, overlay 6, 020C12C0 and 020C16B0): the names with the ship, its shadow and the flights behind them, the
// pictures of the story, and at the end the logo and the save. While the ship flies, the main part of the display draws the two
// screens in turn. The rules are in game/story/staff_roll.hpp, credits_flight.hpp, credits_models.hpp and credits_pictures.hpp.
#pragma once

#include "../save/backup_display.hpp"
#include "credits_models.hpp"
#include "credits_pictures.hpp"
#include "staff_roll.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class CreditsScreen : public Screen {
public:
    CreditsScreen(Console& c, Storage& s) : console(c), save(s), world((c.begin(6), c), 0x20000, 0x8000), list(128), spriteHost(c.spriteHost()), clock(s.timer()) {
        main.control = 0x11F18, main.layers = {0x2000, 0x2006, 0x2206, 0x230D};  // 020C1588
        other.control = 0x11435, other.layers = {0x2010, 0x2004, 0x4085, 0x2C11};
        main.brightness = other.brightness = 0x401F;
        c.placeLayers(main, other);
        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 2;
        world.display.control = 0x19, world.display.clearColor = 63u << 24;
        c.memory.copyOut(0x02073580, arctangents.data(), unsigned(sizeof arctangents));
        angles = {arctangents.data(), world.angles.sinCos};
        flight.camera = world.camera;
        flight.scene.viewFlags = ViewFlags::names | ViewFlags::pageA;  // after the first blank
        pictures.mode = CreditsBackdrop::load, pictures.color = 0x739C;
        names.mode = 0;
        ticks();  // 020C1408 reads the timer once.
        copyColor(0), copyColor(2);
        flight.scene.scale = {4096, 4096, 4096};
        for (auto& m : flight.models) m.scale = flight.scene.scale;
        host = hosts();
        c.sound(0, 32);
        console.blank();
    }

    bool frame(const Input& in) override {
        elapsed += StaffRoll::frameTime;
        runTasks();
        pictures.scene = mode, pictures.timer = timer;
        pictures.update(flags(), *this);
        mode = pictures.scene, timer = pictures.timer;
        main.blend = pictures.blend, main.blendAlpha = pictures.alpha;
        if (pictures.brightness != lightBefore) main.blendLight = lightBefore = pictures.brightness;
        updateNames();
        updateFlight(in.newKeys);
        step();
        console.clearSprites();
        console.runSprites(list, spriteHost);
        if (alternating() && !(flags() & ViewFlags::pageA)) showKept();
        world.clear(), world.clearMatrices();
        world.send(0x50, {1});

        flying = alternating();
        if (flying) upper = flags() & ViewFlags::pageA, flight.scene.viewFlags ^= ViewFlags::pageA;  // 020C9608
        else upper = true;
        console.blank();
        return !tasks.empty();
    }
    const ScreenRegisters& registers(bool second) const override { return second ? other : main; }
    bool halves() const override { return flying; }
    bool mainBelow() const override { return !upper; }
    ModelWorld* models3d() override { return &world; }
    Space space() const override { return {&world.engine, &world.display}; }

    // --- What the pictures ask for
    using Load = credits::CreditsBackdrop::Load;
    using Slot = credits::CreditsBackdrop::Slot;
    void load(const Load& f) {
        const auto data = file(f.byLanguage ? console.localized : console.common, f.file, (f.slot == Slot::map15 && f.byLanguage) || f.slot == Slot::map16);
        keep(pages[f.page][f.slot], data);
    }
    void free(int, Slot) {}
    void send(int page, Slot slot) { sendAll(pages[unsigned(page)][slot], credits::CreditsBackdrop::layers[slot]); }
    void blank(Slot slot) {
        static constexpr std::array<uint8_t, 0x800> nothing{};
        console.memory.write(console.slot(credits::CreditsBackdrop::layers[slot]), nothing.data(), 0x800);
    }
    void copyColor(uint16_t color) { console.memory.writeHalf(console.slot(0), color); }
    void copyColor(int slot) { console.memory.writeHalf(console.slot(unsigned(slot)), pictures.color); }
    void firstColor() { pageColor(pictures.color); }
    void pageColor(uint16_t color) { console.memory.writeHalf(pages[0][Slot::palette].at, color); }
    void lastColor() { copyColor(2); }
    void showNames(int m) { names.mode = uint8_t(m); }
    void direct(unsigned number, unsigned slot) { console.loadPacked(number, slot); }
    void lastTiles(unsigned number, unsigned slot) { keep(tiles, file(console.common, number, true)), sendAll(tiles, slot); }
    void freeLast() {}
    void black() { main.brightness = other.brightness = 0x8000; }
    void start(uint32_t task) { tasks.push_back(task == credits::CreditsBackdrop::storyTask ? Task::fadeIn : Task::fadeOut); }
    void manyColors() { main.layers[1] |= 0x80; }

private:
    using CreditsBackdrop = credits::CreditsBackdrop;
    using ViewFlags = credits::ViewFlags;
    using File = std::vector<uint8_t>;
    enum class Task { fadeOut, wait, fadeIn, save, failed };
    struct Kept { uint32_t at = 0, bytes = 0, room = 0; };
    struct Figure {
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        File clip;
        AnimationTrack track;
    };
    static constexpr uint32_t upperSprites = 0x07000000, lowerSprites = 0x07000400;
    static constexpr uint32_t roles = 0x020DAF24, people = 0x020DB010, titleTiles = 0x020D51BC;  // sprites, whose tiles hold the texts
    static constexpr uint32_t roleScripts = 0x020DAEF4, peopleScripts = 0x020DB034, leavingScripts = 0x020DAE38;
    static constexpr unsigned lines = 0x677, lineSize = 72;

    Console& console;
    Storage& save;
    ModelWorld world;
    ScreenRegisters main, other;
    std::vector<sprites::Sprite> list;
    sprites::Host spriteHost;
    std::array<int16_t, 129> arctangents{};
    AngleTables angles{};
    std::vector<Task> tasks{Task::fadeOut, Task::wait, Task::fadeIn};  // The last one runs.
    int64_t elapsed = 0;       // the view's +0x158, in tenths of a millisecond
    int32_t timer = 0;         // +0x160
    uint8_t mode = 0, shown = 0;  // +0x157 and +0x156
    uint16_t clock, lightBefore = 0;

    CreditsBackdrop pictures;
    std::array<std::array<Kept, CreditsBackdrop::slots>, 2> pages;
    Kept tiles, texts;

    credits::NameSprites names;
    std::optional<StaffRoll> roll;
    int nextLine = 0;
    bool entering = false;
    StaffRoll::Flight takeOff = StaffRoll::Flight::none;

    credits::CreditsFrame flight;
    credits::CreditsFrame::Host host;
    std::array<Figure, 5> figures;
    std::vector<unsigned> order;       // of drawing: a new model comes first
    std::vector<File> files;           // of the models that are being loaded
    CameraBuilder drawn;               // the camera of the last picture with a direction
    bool blind = false;
    bool flying = true, upper = false;

    uint32_t flags() const { return flight.scene.viewFlags; }
    bool alternating() const { return flags() & ViewFlags::names; }
    uint16_t ticks() { return clock = uint16_t(clock * 25173u + 13849u); }  // instead of the console's timer; never the same twice in a row

    static File file(const Pack& pack, unsigned number, bool raw = false) {
        const auto data = Console::need(pack, number);
        return raw || data.data[0] == 'B' ? File(data.data, data.data + data.size) : Console::unpack(data);
    }
    void keep(Kept& k, const File& data) {
        k.bytes = uint32_t(data.size());
        if (k.room < k.bytes) k.at = console.memory.allocate(k.bytes), k.room = k.bytes;
        console.memory.write(k.at, data.data(), k.bytes);
    }
    void sendAll(const Kept& k, unsigned slot) { console.queue.push_back({k.at, console.slot(slot), k.bytes}); }
    sprites::Sprite* add(uint32_t screen, int x, int y, uint32_t look) {
        auto* s = sprites::addSprite(list, screen, x, int16_t(y), look, 0, spriteHost);
        if (!s) throw std::runtime_error("The credits have too many sprites.");
        return s;
    }
    uint32_t word(uint32_t at) { return console.memory.word(at); }

    // --- What waits for its turn
    static bool brighten(uint16_t& a, uint16_t& b, int by, int limit) {  // both screens at their limit already
        const bool there = (a & 31) == limit && (b & 31) == limit;
        for (auto* r : {&a, &b})
            if ((*r & 31) != limit) *r = uint16_t(*r + by);
        for (auto* r : {&a, &b}) *r &= 0xC01F;
        return there;
    }
    void runTasks() {
        switch (tasks.back()) {
        case Task::fadeOut:  // 020C1C70
            if (!brighten(main.brightness, other.brightness, 1, 31)) break;
            tasks.pop_back();
            if (shown == 10) mode = 11;
            else if (shown == 11) pictures.mode = CreditsBackdrop::loadStory;
            else if (shown == 12) {
                pictures.mode = CreditsBackdrop::loadLast, names.mode = 7;
                main.control = (main.control & ~0x1F00u) | 0x1000, other.control = 0x11030;
                copyColor(0);
                tasks.push_back(Task::fadeIn);
            }
            break;
        case Task::fadeIn:  // 020C1DB8
            if (!brighten(main.brightness, other.brightness, -1, 0)) break;
            tasks.pop_back();
            if (shown == 1) pictures.mode = CreditsBackdrop::fade;
            else if (shown == 12) mode = 13;
            break;
        case Task::save: {  // 020C8C30
            const int answer = save.poll(save_file::Job::save);
            if (!answer) { showBar(); break; }
            tasks.pop_back();
            if (answer == 1) mode = 15, console.sound(1, 8);
            else tasks.push_back(Task::failed), flight.scene.viewFlags |= ViewFlags::noStory, write(5);
            break;
        }
        case Task::wait: case Task::failed: break;  // After a failure the game goes no further.
        }
    }
    void showBar() {
        SaveProgress progress;
        progress.update(save.session.written, save.session.total, 136);
        for (unsigned i = 0; i < progress.pieces.size(); ++i) {
            auto& s = *names.ending.marks[i];
            const auto& piece = progress.pieces[i];
            s.x = piece.x << 16;
            if (piece.restart) s.script = word(0x020DB058 + 4 * unsigned(piece.script)), s.wait = 1;
        }
    }
    void write(unsigned number) {  // 020C93AC
        constexpr uint32_t offset = 0x4000, size = 5888;
        if (tiles.room < offset + 32 * 32 * 6) {  // the text can end after the file
            const auto before = tiles;
            tiles.room = offset + 32 * 32 * 6, tiles.at = console.memory.allocate(tiles.room);
            console.memory.copy(before.at, tiles.at, before.bytes);
        }
        std::memset(console.memory.at(tiles.at + offset, size), 0, size);
        console.write(tiles.at + offset, console.message(word(0x020DAF5C + 4 * number)), {0, 32, 6, 0, 2});
        console.queue.push_back({tiles.at + offset, console.slot(9) + offset, size});
    }

    // --- 020C1780: from one part of the credits to the next
    void step() {
        const auto begin = [&](uint8_t scene) { flight.scene.scene = scene, flight.scene.frameState = 1; };
        const auto now = std::exchange(takeOff, StaffRoll::Flight::none);
        if (now != StaffRoll::Flight::none) begin(now == StaffRoll::Flight::names ? 5 : 0);
        if (shown == mode) return;
        shown = mode;
        switch (shown) {
        case 0: mode = 1; break;
        case 2: begin(4); break;
        case 3: pictures.mode = CreditsBackdrop::fade; break;
        case 4:
            mode = 6, names.mode = 3;
            roll.emplace(readLines(), int(elapsed) + StaffRoll::frameTime);
            entering = true;
            openPage();
            break;
        case 10: flight.scene.ending = 1; break;
        case 11:
            flight.scene.viewFlags &= ~ViewFlags::names;
            other.control = (other.control & ~0x1F00u) | 0x1000;
            pictures.mode = CreditsBackdrop::loadStory;
            break;
        case 12:
            console.text.spacing = {}, console.text.names = {}, console.text.ink = console.text.previous = 2;
            console.text.spacing[0] = 2, timer = 0;
            break;
        case 13:  // 020C8B6C
            tasks.push_back(Task::save);
            write(1);
            save.session.beginSave(nullptr, 128, 0);
            flight.scene.viewFlags |= ViewFlags::noLogo;
            mode = 14;
            main.brightness = other.brightness = 0x4000;
            other.control = (other.control & ~0x1F00u) | 0x1200;
            break;
        case 15:
            other.control = (other.control & ~0x1F00u) | 0x1000;
            pictures.mode = CreditsBackdrop::unload, names.mode = 8, flight.scene.frameState = 5;
            break;
        default: break;
        }
    }

    // --- The names. Modes 3 to 5 are the steps of StaffRoll.
    std::vector<StaffRoll::Line> readLines() {
        const auto data = Console::need(console.common, lines);
        std::vector<StaffRoll::Line> all;
        for (uint32_t at = 0; at + lineSize <= data.size; at += lineSize)
            all.push_back({StaffRoll::Kind(data.half(at + 68)), int16_t(data.half(at + 70)), console.text.measure(Console::textOf(data, at).data(), 3)});
        return all;
    }
    uint32_t tilesOf(uint32_t sprite) { return (console.memory.half(sprite + 6) & 0x3FFu) << 7; }
    void clearText(uint32_t offset, uint32_t bytes) {  // 020C9444
        std::memset(console.memory.at(texts.at + offset, bytes), 0, bytes);
        sendText(offset, bytes);
    }
    void sendText(uint32_t offset, uint32_t bytes) { console.queue.push_back({texts.at + offset, console.slot(12) + offset, bytes}); }

    void updateNames() {
        names.select(flags());
        switch (names.mode) {
        case 0: loadMarks(), names.mode = 1; break;
        case 1: names.place(); break;
        case 2:
            for (auto*& s : names.marks) s->flags |= 2, s = nullptr;
            names.hasMarks = false;
            main.control = 0x211F18;
            createNames(), names.mode = 1;
            break;
        case 6: names.clear(); break;
        case 7: loadEnding(), names.mode = credits::NameSprites::idle; break;
        case 8: sprites::hideAll(list), names.mode = credits::NameSprites::idle; break;
        default:
            if (roll && !std::exchange(entering, false)) turnNames();
            if (names.mode != 6) names.place();
        }
    }
    void turnNames() {
        const auto before = roll->current();
        if (before == StaffRoll::State::finished) return;
        roll->update();
        if (before != StaffRoll::State::turning) followRows();
        if (roll->current() == StaffRoll::State::finished) names.mode = 6, names.place(), mode = 10;
        else if (before == StaffRoll::State::turning) openPage();
        takeOff = roll->flight();
    }
    credits::NameRow& row(unsigned i) { return roll->rows()[0].kind == StaffRoll::Kind::title ? names.title : names.rows[i]; }
    void followRows() {
        using Row = credits::NameRow;
        for (unsigned i = 0; i < roll->rows().size(); ++i) {
            const auto& from = roll->rows()[i];
            auto& to = row(i);
            const bool leaves = from.leaving && !(to.flags & Row::left);
            to.x = from.x, to.y = from.y;
            to.flags = (from.moved ? Row::moved : 0) | (from.textShown ? Row::settled : 0) | (from.leaving ? Row::left : 0);
            if (leaves)
                for (unsigned k = 0; k < 2; ++k) to.halves[k]->script = word(leavingScripts + 4 * k), to.halves[k]->wait = 1;
        }
    }
    // 020C8D4C
    void openPage() {
        for (unsigned i = 0; i < 3; ++i) clearText(tilesOf(word(roles + 4 * i)), 1792);
        for (unsigned i = 0; i < 9; ++i) clearText(tilesOf(word(people + 4 * i)), 1536);
        for (auto& r : names.rows) r.label->script = word(peopleScripts + 0x20), r.label->wait = 1;
        const auto data = Console::need(console.common, lines);
        unsigned role = 0, person = 0;
        for (unsigned i = 0; i < roll->rows().size(); ++i) {
            const auto& from = roll->rows()[i];
            auto& to = row(i);
            uint32_t offset = 0;
            unsigned columns = 28;
            to.x = from.x, to.y = from.y, to.flags = credits::NameRow::moved;
            if (from.kind == StaffRoll::Kind::title) offset = tilesOf(titleTiles);
            else if (from.kind == StaffRoll::Kind::role) {
                offset = tilesOf(word(roles + 4 * role));
                to.label->script = word(roleScripts + 4 * role++), to.label->wait = 1;
            } else {
                offset = tilesOf(word(people + 4 * person)), columns = 24;
                to.label->script = word(peopleScripts + 4 * person++), to.label->wait = 1;
            }
            std::memset(console.memory.at(texts.at + offset, 64 * columns), 0, 64 * columns);
            console.write(texts.at + offset, Console::textOf(data, lineSize * unsigned(nextLine++)), {3, columns, 2, uint16_t(roll->textStarts()[i]), 4});
            sendText(offset, 64 * columns);
        }
    }
    void loadMarks() {  // 020C3488
        const auto colors = file(console.localized, 0x6A2);
        console.memory.write(console.slot(1), colors.data(), uint32_t(colors.size()));
        console.put(Console::need(console.localized, 0x69F), console.slot(12));
        for (unsigned i = 0; i < 5; ++i) {
            const uint32_t at = 0x020DB28C + 12 * i;
            names.marks[i] = add(upperSprites, int16_t(word(at)), int16_t(word(at + 4)), word(at + 8));
        }
        names.hasMarks = true, mode = 1;
    }
    void createNames() {  // 020C3150
        console.put(Console::need(console.common, 0x5AA), console.slot(1));
        keep(texts, file(console.common, 0x5A5, true)), sendAll(texts, 12);
        const auto line = [&](credits::NameRow& r, uint32_t label) {
            r.label = add(upperSprites, 300, 300, label);
            r.halves = {add(upperSprites, 300, 300, 0x020DAED0), add(upperSprites, 300, 300, 0x020DAEAC)};
            r.x = r.y = 300, r.present |= 1;
        };
        const uint32_t empty = word(0x020DAEE8);
        line(names.title, 0x020DAE64);
        names.second.flags |= 2;
        line(names.second, empty), names.second.flags |= 1;
        for (auto& r : names.rows) line(r, empty);
        for (unsigned i = 0; i < 3; ++i) clearText(tilesOf(word(roles + 4 * i)), 1792);
        for (unsigned i = 0; i < 9; ++i) clearText(tilesOf(word(people + 4 * i)), 1536);
        clearText(tilesOf(titleTiles), 1792);
        names.sign = add(upperSprites, 300, 300, 0x020DAE7C), names.hasSign = true;
        mode = 1;
    }
    void loadEnding() {  // 020C2B0C
        console.loadPacked(0x615, 3);
        console.put(Console::need(console.localized, 0x696), console.slot(13));
        auto& e = names.ending;
        e.logo = add(lowerSprites, 128, 96, save.word(0x1C60) < 2 ? 0x020DAE4C : 0x020DAEDC);
        e.story = add(lowerSprites, 128, 96, 0x020DAE40);
        e.frame = add(lowerSprites, 128, 96, 0x020DAE70), e.frame->bytes27[4] = 129;
        for (auto*& s : e.marks) s = add(lowerSprites, 512, 120, 0x020DAEB8);
        e.left = add(lowerSprites, 80, 120, 0x020DAE94);
        e.front = add(lowerSprites, 128, 96, 0x020DAE88);
    }

    // --- The flight
    credits::CreditsFrame::Host hosts() {
        credits::CreditsFrame::Host h;
        auto& r = h.models.resources;
        r.acquire = [this](unsigned id, bool) { files.push_back(file(console.common, id)); return uint32_t(files.size()); };
        r.release = [](uint32_t) {};
        r.attach = [this](unsigned slot, unsigned part, uint32_t handle) { attach(slot, part, std::move(files[handle - 1])); };
        r.detach = [this](unsigned slot, unsigned part) {
            auto& f = figures[slot];
            if (part == 4) f.clip.clear(), f.track = {}, f.model->animation = {};
            if (part == 1) world.release(*f.dress), f.dress.reset();
            if (!part) f.model.reset(), order.erase(std::remove(order.begin(), order.end(), slot), order.end());
        };
        r.bindTexture = [this](unsigned slot) { ModelWorld::dress(*figures[slot].model, *figures[slot].dress), files.clear(); };
        r.bounds = [this](unsigned slot) {
            const auto whole = figures[slot].model->model->whole();
            return std::array<int16_t, 3>{int16_t(whole.half(34)), int16_t(whole.half(36)), int16_t(whole.half(38))};
        };
        h.models.apply = [this](const SceneCamera& camera) {
            world.camera = camera, world.aim();
            blind = !vectorDistance(camera.eye, camera.target);
            if (!blind) return;
            std::memset(world.view.view, 0, sizeof world.view.view);
            for (unsigned i = 0; i < 16; ++i) world.view.projection[i / 4][i % 4] = world.builder.lens()[i / 4][i % 4];  // Without a direction there is nothing to see.
        };
        h.models.drawCallback = [this](unsigned slot, uint32_t, unsigned, unsigned, unsigned) {
            figures[slot].model->animation.adjust = [this, slot](unsigned joint, JointPose& pose, const auto&) { turnJoint(slot == 1, joint, pose); };
        };
        h.models.alpha = [this](unsigned slot, unsigned material, unsigned alpha) { ModelWorld::solid(*figures[slot].model, alpha, int(material)); };
        h.models.finish = [this] { tasks.pop_back(); };
        h.timer = [this] { return ticks(); };
        h.readClock = h.applyView = [] {};
        h.begin = [this] { world.placeOrigin(); };
        h.reset = [] {};
        h.drawModels = [this] { drawModels(); };
        h.write = [this](uint32_t at, uint32_t value) { writePort(at, value); };
        h.opening.startTask = [this](uint32_t) { tasks.push_back(Task::fadeOut); };
        return h;
    }
    void attach(unsigned slot, unsigned part, File data) {
        auto& f = figures[slot];
        if (!part) f.model = world.actor(std::move(data)), order.insert(order.begin(), slot);
        else if (part == 1) f.dress = world.textures(std::move(data));
        else {
            f.clip = std::move(data), f.track = {};
            f.track.present = f.track.playing = f.track.loop = true, f.track.speed = 4096;
            f.track.start(ModelWorld::bind(*f.model, f.clip));
        }
    }
    void updateFlight(uint16_t pressed) {
        auto& s = flight.scene;
        auto* sign = names.sign;
        s.viewMode = mode, s.titleVariant = s.swingSide;
        if (sign) s.title = {sign->script, sign->x, sign->y, sign->wait, sign->flags};
        s.titleWait = names.hasSign;
        flight.update(elapsed, pressed, angles, host);
        mode = s.viewMode, names.hasSign = s.titleWait;
        if (sign) sign->script = s.title.callback, sign->x = s.title.x, sign->y = s.title.y, sign->wait = s.title.shown, sign->flags = s.title.flags;
    }
    title::Rotation aboutZ(uint16_t angle) const { return title::Rotation::axis(world.angles, 2, angle); }
    void turnJoint(bool shadow, unsigned joint, JointPose& pose) {  // 020C63A0 and 020C62BC
        if (joint > 9 || (!shadow && joint)) return;
        const auto turned = aboutZ(joint ? flight.models[0].roll : flight.scene.roll);
        if (joint) {
            pose.unitRotation = false;
            for (unsigned i = 0; i < 9; ++i) pose.rotation[i] = turned.rows[i / 3][i % 3];
            return;
        }
        uint32_t values[9];
        for (unsigned i = 0; i < 9; ++i) values[i] = uint32_t(turned.rows[i / 3][i % 3]);
        world.send(0x1A, values, 9);
    }
    void drawModels() {
        if (!blind) drawn = world.builder;
        world.seenFrom = &drawn;
        for (unsigned slot : order) {
            auto& f = figures[slot];
            if (!f.clip.empty()) f.track.advance(), f.model->animation.*ModelWorld::timeOf(f.clip) = f.track.frame;
        }
        const auto& s = flight.scene;
        for (unsigned slot : order) {
            const credits::Model own{s.head, s.shownTilt, s.shownTurn, s.scale, s.position, {}};
            const auto& m = slot ? flight.models[slot - 1] : own;
            if (m.head) continue;
            const auto turn = title::Rotation::axis(world.angles, 0, m.shownTilt).then(title::Rotation::axis(world.angles, 1, m.shownTurn))
                                  .then(title::Rotation::axis(world.angles, 2, slot ? 0 : s.shownRoll));
            world.placeUnderCamera(m.scale, turn, {m.position.x, m.position.y, m.position.z});
            world.drawPosed(*figures[slot].model);
        }
        world.placeOrigin();
    }
    // The particles write to the ports of the commands, value by value.
    std::vector<uint32_t> parameters;
    void writePort(uint32_t at, uint32_t value) {
        const auto op = uint8_t((at - 0x04000400) / 4);
        const unsigned count = GeometryEngine::parameters(op);
        if (count) parameters.push_back(value);
        if (parameters.size() < count) return;
        world.send(op, parameters.data(), count), parameters.clear();
    }
    void showKept() {  // 020C1BB8: the last picture of the other screen as sprites
        for (int y = 0, at = Console::shadowSprites + 0x400; y < 192; y += 64)
            for (int x = 0; x < 256; x += 64, at += 8)
                console.memory.writeHalf(uint32_t(at), uint16_t(y | 0xC00)), console.memory.writeHalf(uint32_t(at) + 2, uint16_t(x | 0xC000)),
                    console.memory.writeHalf(uint32_t(at) + 4, uint16_t(0xF000 + x / 8 + y / 8 * 32));
    }
};

} // namespace app
