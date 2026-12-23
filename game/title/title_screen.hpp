// The title in the app (Seq_Title and Seq_TitleMenu, overlay 6, 02098C0C and 02098AD8): what the scene loads and shows. The
// rules are in game/title.
#pragma once

#include "menu_pictures.hpp"
#include "microphone_page.hpp"
#include "presentation.hpp"
#include "save_summary.hpp"
#include "../console/message_box.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class TitleScreen : public Screen {
public:
    TitleScreen(Console& c, Storage& s, bool menuEntry)
        : console(c), save(s), world((c.begin(6), c), 0x20000, 0x4000), sprites(0x80), spriteHost(c.spriteHost()) {
        state.begin(menuEntry ? title::Scene::titleMenu : title::Scene::title, save.half(0x1636));
        state.arrows.fill(256 << 16);
        state.options.slider.gain = save.word(0x1594);
        auto& menu = state.controller.menu;
        menu.blend = 0xC4, menu.weights = 0;
        // 02098F08. The second part of the display is above.
        top.control = 0x211318, top.layers = {2, 0x2D02, 0, 0};
        bottom.control = 0x11E10, bottom.layers = {0x2205, 0x2006, 0x2104, 0x2313};
        menu.polygon = bottom.control;
        top.brightness = bottom.brightness = 0x401F;
        top.blend = 0x1F41, top.blendAlpha = 0x030D;
        console.placeLayers(top, bottom);
        world.display.control = 0x39;
        const uint16_t edges[]{0x7FFF, 0x001F, 0x03E0, 0x7C00};
        std::copy_n(edges, 4, world.display.edges.begin());
        console.sound(0, menuEntry ? 25 : 1);
        finish();
    }

    bool frame(const Input& in) override {
        if (wanted) photo();
        console.clearSprites();
        title::Input input;
        input.pen = {in.x, in.y};
        input.held = in.keys, input.pressed = in.newKeys;
        input.touched = in.pressed, input.released = in.released, input.down = in.touching;
        const auto task = state.tasks.current().handler;
        int answer = 0;
        using Task = title::Task;
        using save_file::Job;
        if (task == Task::firstCheck) answer = save.poll(Job::readOptions);
        if (task == Task::secondCheck) answer = save.poll(Job::readAll);
        if (task == Task::readSave) answer = save.poll(Job::readTitle), state.hasSave = save.seconds != 0, state.hasBackup = !save.session.boxes.empty();
        if (task == Task::waitWrite) answer = save.poll(Job::create);
        if (task == Task::checkAlternate) answer = save.poll(Job::readAll);
        if (task == Task::waitBackup) answer = save.poll(Job::saveAll);
        if (task == Task::checkAlternate && answer == 1) {
            state.rewardAvailable = save.flag(0xA9), state.rewardClaimed = save.state[0x1638] != 0;
            state.rewardCount = save.state[0x1504 + 33], state.hasBackup = true;
            state.controller.menu.prompt.saveState = save.half(0x1636);
        }
        if (task == Task::waitGain) answer = save.poll(Job::saveOptions);
        const bool stopped = box && box->failed();
        if (stopped) answer = title::SceneState::stopped;
        const auto hit = [&](int index, Point pen) { return models.hit(state.controller, world.view, index, pen); };
        auto service = [&](title::Action action, int a = 0, int b = 0, int c_ = 0, int d = 0) { act(input, action, a, b, c_, d); };
        if (auto& call = state.options.calibration; call.phase == title::Calibration::listen) {
            call.samples = console.ear.voice(in.blowing, unsigned(state.options.slider.gain));
        }
        state.tick(answer, input, hit, service);
        if (microphone) microphone->update(state.options, state.controller.menu.options == title::Options::close);
        if (stopped && (input.touched || input.pressed & 1)) box->turnPage();
        // 020A22B0: the letters of the intro, until they stand
        if (pictures.letters[0] && !landed)
            for (int i = 0; i < 5; ++i) {
                const auto& from = state.intro.sprites[i];
                auto& to = *pictures.letters[i];
                to.x = from.x * 65536, to.y = from.y * 65536;
                if (from.landed) to.script = console.memory.word(0x02075D54 + 8), to.wait = 1, landed = true;
            }
        for (int i = 0; i < 2; ++i)
            if (pictures.arrows[i]) pictures.arrows[i]->y = state.arrows[i];
        if (box && box->parts[title::Dialog::cursor]) {
            auto& cursor = *box->parts[title::Dialog::cursor];
            cursor.x = state.dialog.cursorX << 16, cursor.y = state.dialog.cursorY << 16;
            if (state.dialog.suppressCursor) cursor.flags |= 1;
        }
        console.runSprites(sprites, spriteHost);
        world.send(0x50, {1});
        finish();
        save.setHalf(0x1636, state.controller.menu.prompt.saveState);
        if (!state.tasks.atRoot()) return true;
        if (demo()) console.sounds().stop(0), save.setHalf(0x7C, save.half(0x7A)), save.setHalf(0x7A, 17);
        else leave();
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? bottom : top; }
    bool mainBelow() const override { return true; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    const title::SceneState& rules() const { return state; }

    // What the player chose, once the scene is over (020993A8)
    struct Choice { unsigned page, entry; };
    bool demo() const { return !state.exitRequested; }  // nobody touched anything for a while
    Choice choice() const { return {state.controller.menu.page, state.exitSelection}; }

private:
    using Action = title::Action;
    using Actor = std::unique_ptr<ModelWorld::Actor>;
    using Dress = std::unique_ptr<ModelWorld::Dress>;

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<sprites::Sprite> sprites;
    sprites::Host spriteHost;
    ScreenRegisters top, bottom;  // the main part and the second one
    title::SceneState state;
    title::ModelView models;
    title::MenuPictures pictures;
    sprites::Sprite* marker = nullptr;
    std::unique_ptr<MicrophonePage> microphone;
    bool texts = false, described = false;  // which of the backgrounds are in the original's memory
    title::Capture capture;
    std::unique_ptr<MessageBox> box;
    std::vector<uint16_t> gift;
    std::vector<uint8_t> records;
    bool landed = false, wanted = false;
    std::vector<uint8_t> picture;
    uint32_t shownControl = 0;
    struct Slot { Actor model; Dress dress; };
    std::array<Slot, 3> page;         // 020A0248
    std::array<Actor, 9> fixed;       // 3 the logo, 4 what all share, 5 the backdrop, 6 to 8 behind the models
    std::array<Dress, 3> fixedDress;  // for 3, 4 and 5
    Dress sharedColors;

    // The end of 020993A8, and 02016E8C for a game that goes on
    void leave() {
        const auto [page, entry] = choice();
        if (page) return;
        if (entry == 0) console.sounds().volume(0, 127), console.sounds().stop(0), save.newGame(console);  // a film stops nothing by itself
        if (entry == 2) {
            save.setHalf(0x78, save.flag(0xA1) && !save.flag(0xA2) ? 0x108 : 0x100);
            save.setWord(0x80, 0x41);
            save.setHalf(0x7C, save.half(0x7A)), save.setHalf(0x7A, 9);
            save.setWord(0x878, 0);
        }
        save.noteTime();
    }

    void finish() {
        auto& menu = state.controller.menu;
        top.brightness = state.top, bottom.brightness = state.bottom;
        console.blank();
        bottom.control |= menu.polygon;
        // The box brings its own mixing of the layers, a cursor that blinks, and the place of that cursor.
        const auto& dialog = state.dialog;
        if (dialog.blend) top.blend = dialog.blend;
        if (dialog.weights) top.blendAlpha = dialog.weights;
        if (dialog.brightness) top.blendLight = dialog.brightness;
        bottom.blend = menu.blend, bottom.blendAlpha = menu.weights, bottom.blendLight = state.intro.brightness;
    }
    std::vector<uint8_t> common(unsigned file) const { return Console::unpack(Console::need(console.common, file)); }
    std::vector<uint8_t> local(unsigned file) const {
        const auto data = Console::need(console.localized, file);
        return {data.data, data.data + data.size};
    }
    sprites::Sprite* addSprite(bool lower, int x, int y, uint32_t sprite) {
        auto* s = sprites::addSprite(sprites, lower ? 0x07000400 : 0x07000000, x, int16_t(y), sprite, 0, spriteHost);
        if (!s) throw std::runtime_error("The title has too many sprites.");
        return s;
    }

    void act(const title::Input& input, Action action, int a, int b, int c, int d) {
        auto& controller = state.controller;
        bool drawn = false;
        auto render = [&](title::CaptureCommand command, unsigned argument) {
            using Command = title::CaptureCommand;
            switch (command) {
                case Command::capture: wanted = true; break;
                case Command::copyTexture:
                    if (!picture.empty()) console.memory.uploadTexture(uint32_t(capture.textureOffset), picture.data(), uint32_t(picture.size()));
                    break;
                case Command::saveDisplay:
                    shownControl = top.control;
                    if (!argument) top.control = 0x10118;
                    break;
                case Command::restoreDisplay: top.control = shownControl; break;
                case Command::draw: drawn = true, world.clear(), world.clearMatrices(), drawTiles(); break;
                case Command::swap: break;  // the bank goes from the display to the program
            }
        };
        const bool mine = capture.handle(controller, input, action, a, b, render);
        if (action == Action::updateEffect && !drawn) world.clear(), world.clearMatrices();
        if (mine) return;
        switch (action) {
            case Action::loadBackground: loadBackground(a); break;
            case Action::scroll: bottom.offsets[7] = uint16_t(a); break;
            case Action::loadSprites: loadSprites(); break;
            case Action::updateSprites: updateSprites(); break;
            case Action::resetCheck: save.session.beginLoad(); break;
            case Action::createDialogSprite: box->create(MessageBox::Part(a)); break;
            case Action::removeDialogSprite: box->remove(MessageBox::Part(a), b != 0); break;
            case Action::beginText: box->begin(); break;
            case Action::drawText: box->write(unsigned(a), unsigned(b)); break;
            case Action::endText: box->end(); break;
            case Action::recordTime: save.noteTime(); break;
            case Action::prepareReward:
                box->create(title::Dialog::frame), box->create(title::Dialog::panel), box->create(title::Dialog::notice);
                break;
            case Action::prepareTextBuffers: gift.assign(1, 0xFFFF), console.text.names[0] = gift.data(); break;
            case Action::grantReward:
                gift = Console::textOf(Console::need(console.localized, 0x7CE), 80 * (a - 1) + 2);
                console.text.names[0] = gift.data();
                break;
            case Action::saveBackup:
                save.state[0x1504 + 33] = state.rewardCount;
                save.state[0x1638] = state.rewardClaimed;
                save.session.beginSave((records = save.session.boxes).data(), 0x80, 1);
                break;
            case Action::showNotice: box->fail(state.status, state.warning); break;
            case Action::prepareWrite:
                if (!a) save.newGame(console);
                box->create(title::Dialog::banner, a ? 0x020D8A48 : 0), box->createBar(), box->create(title::Dialog::detail);
                break;
            case Action::beginWrite: save.beginFile(console); break;
            case Action::replaceNotice: box->remove(title::Dialog::notice, false), save.setWord(0x1594, 0); break;
            case Action::drawWarning: box->progress(save.session.written, save.session.total); break;
            case Action::freeNotice: case Action::disposeSprites: break;  // 020A11EC gives back the text
            case Action::releaseBackup: save.session.boxes.clear(); break;
            case Action::validateBackup: {
                title::BackupRoster roster;
                std::memcpy(roster.records.data(), save.session.boxes.data(), sizeof roster.records);
                state.inspectBackup(roster, {Storage::name(console, 0x020CC9C0), Storage::name(console, 0x020CC9E0)});
                break;
            }
            case Action::resetCamera:
                world.camera.type = SceneCamera::Type::perspective;
                world.camera.orbit = {0, 0, 0, 0x3000};
                world.camera.eye = {controller.eye[0], controller.eye[1], controller.eye[2]};
                world.camera.target = {};
                world.aim();
                break;
            case Action::loadModel: fixed[a] = world.actor(common(b)); break;
            case Action::loadTexture:
            case Action::loadLocalizedTexture: {
                auto set = world.textures(action == Action::loadTexture ? common(b) : local(b));
                if (a == 4 && fixedDress[1]) sharedColors = std::move(set);
                else ModelWorld::dress(*fixed[a], *set), fixedDress[a - 3] = std::move(set);
                break;
            }
            case Action::loadAnimation:
                if (a >= 6) ModelWorld::dress(*fixed[a], *sharedColors);
                world.play(*fixed[a], common(b));
                break;
            case Action::setupAlternate: describeSave(); break;
            case Action::setupAlternateLayers:
                for (auto*& letter : pictures.letters)
                    if (letter) letter->flags |= 2, letter = nullptr;
                break;
            case Action::setupAlternateModels: showPlanet(); break;
            case Action::setupSave: console.put(Console::need(console.localized, a), console.slot(b)); break;
            case Action::setupLayers: pictures.landLetters(); break;
            case Action::setupDefault:
                if (!state.controller.menu.menuEntry) {
                    console.put(Console::need(console.localized, 0x6A4), console.slot(20));
                    pictures.landLetters();
                }
                writeTexts(false);
                break;
            case Action::refreshSelection: pictures.page = uint8_t(controller.menu.prompt.counter), pictures.placeLabels(pictureMenu()); break;
            case Action::bindSlot: break;
            // MenuPictures does this part of the sprites itself.
            case Action::restoreSprites: case Action::updateLabels: break;
            case Action::unloadPage: unloadPage(); break;
            case Action::loadPage: loadPage(a); break;
            case Action::updateMenu: updateModels(); break;
            case Action::sound: case Action::confirmSound: console.sound(unsigned(a), unsigned(b)); break;
            case Action::stopSound: console.sounds().stop(int(a)); break;
            case Action::setupMic: case Action::startMic: case Action::stopMic: break;
            case Action::setGain:
                save.setWord(0x1594, uint32_t(a));
                if (microphone) microphone->showGain(unsigned(a));
                break;
            case Action::showMeter: case Action::hideMeter: microphone->toggle(action == Action::showMeter); break;
            case Action::enterLastPage:  // 020A0770
                sendCommon(0x673, 20), bottom.layers[2] = 0x2118;
                if (texts) sendCommon(0x672, 18), bottom.layers[0] = 0x2219;
                break;
            case Action::openCalibration:
                microphone = std::make_unique<MicrophonePage>(console, state.options.slider, [&](int x, int y, uint32_t look) { return addSprite(false, x, y, look); });
                pictures.turnArrows(true), state.arrows.fill(title::MenuPictures::row);
                pictures.visible = 0;
                console.sounds().volume(0, 0);
                break;
            case Action::closeCalibration:
                microphone->close(), microphone.reset();
                for (auto* s : pictures.labels) s->y = title::MenuPictures::away;
                pictures.turnArrows(false), state.arrows.fill(title::MenuPictures::away);
                console.sounds().volume(0, 127);
                break;
            case Action::saveGain: save.session.beginSave(nullptr, uint32_t(a), 2); break;
            case Action::restoreMenu:  // 020A07E4
                if (described) sendCommon(0x671, 20);
                if (!texts) break;
                for (const auto [file, slot] : {std::pair{0x6A4u, 20u}, {0x6A5u, 18u}}) {
                    const auto data = Console::need(console.localized, file);
                    console.send(data.data, console.slot(slot), uint32_t(data.size));
                }
                bottom.layers[2] = 0x2104, bottom.layers[0] = 0x2205;
                break;
            default: throw std::runtime_error("The title needs a step that is not connected yet: " + std::to_string(int(action)));
        }
        (void)c, (void)d;
    }

    void sendCommon(unsigned file, unsigned slot) {
        const auto data = Console::need(console.common, file);
        console.send(data.data, console.slot(slot), uint32_t(data.size));
    }

    // 020A05A4
    void loadBackground(bool menuEntry) {
        console.loadPacked(0x66E, 2);
        const auto place = [&](unsigned file, unsigned slot) { console.put(Console::need(console.localized, file), console.slot(slot)); };
        const auto packed = Console::unpack(Console::need(console.localized, 0x6A1));
        console.memory.write(console.slot(9), packed.data(), uint32_t(packed.size()));
        place(0x6A5, 18);
        console.loadPacked(0x674, 19);
        if (!menuEntry) place(0x6A4, 20);
        console.loadPacked(0x663, 11), console.loadPacked(0x676, 21);
        console.loadPacked(0x66F, 0), console.loadPacked(0x662, 5), console.loadPacked(0x675, 15);
        console.memory.copy(0x020E0AEC, console.slot(2), 2), console.memory.copy(0x020E0AEC, console.slot(0), 2);
    }

    // 020A18D4
    void loadSprites() {
        const auto packed = Console::unpack(Console::need(console.localized, 0x6A2));
        console.memory.write(console.slot(3), packed.data(), uint32_t(packed.size()));
        console.put(Console::need(console.localized, 0x69F), console.slot(13));
        console.loadPacked(0x670, 1);
        console.textPalette(0, 1, 9), console.textPalette(2, 3, 15);
        console.text.spacing[0] = 2;
        const auto letters = Console::need(console.localized, 0x69E);
        console.memory.copyWordsFrom(letters.data, console.slot(12), uint32_t(letters.size));
        // 020A1CD8
        for (uint32_t i = 0; i < 5; ++i) {
            const uint32_t at = 0x020D90DC + 20 * i;
            pictures.letters[i] = addSprite(true, int16_t(console.memory.word(at)), int16_t(console.memory.word(at + 4)), console.memory.word(at + 16));
        }
        pictures.arrows = {addSprite(false, 0xB2, 0x100, 0x020D89DC), addSprite(false, 0x4E, 0x100, 0x020D8B38)};
        pictures.homes = {0xB2 << 16, 0x4E << 16};
        for (uint32_t i = 0; i < 3; ++i) {
            pictures.labels[i] = addSprite(false, 0, 0, console.memory.word(0x020D8C6C + 12 * state.controller.menu.page + 4 * i));
            pictures.labels[i]->x = (128 + 228 * int(i)) << 16, pictures.labels[i]->y = 256 << 16;
        }
        for (int i : {2, 0, 1}) pictures.icons[i] = addSprite(false, 0, 0x100, 0x020D8910);
        pictures.cursor = addSprite(false, 0x100, 0x100, 0x020D89C4);
        box = std::make_unique<MessageBox>(console, sprites, spriteHost, 0x07000000, 12);
        pictures.visible = 1, pictures.direction = 1;
        pictures.swayArrows(pictureMenu());  // which the rest of 020A10A8 does in this frame
    }

    title::MenuPictures::Menu pictureMenu() const {
        const auto& c = state.controller;
        title::MenuPictures::Menu menu;
        menu.cursor = c.menu.prompt.counter == 2;
        menu.page = c.menu.page, menu.count = c.menu.itemCount;
        menu.turning = uint8_t(c.input.motion), menu.speed = c.input.speed, menu.direction = c.input.direction;
        for (int i = 0; i < 3; ++i) menu.indices[i] = c.menu.slots[i].index;
        return menu;
    }

    // 020A0F48 and the end of 020A0870: the lines over the menu, with the play time and the planet
    void writeTexts(bool saved) {
        using Text = screens::ScreenHost::Text;
        if (!saved) texts = true;
        const auto file = Console::need(console.common, 0x657);
        const uint32_t buffer = console.memory.allocate(uint32_t(file.size));
        console.put(file, buffer);
        std::memset(console.memory.at(buffer + 0x800, 0x4000), 0, 0x4000);
        console.text.ink = 2;
        if (saved) {
            const auto spot = title::SaveSummary::spot(save.half(0x1634));
            const auto time = title::SaveSummary::time(save.seconds);
            const auto heading = [&](uint32_t at) { return Console::line([&](unsigned i) { return console.memory.half(at + 2 * i); }); };
            std::vector<uint16_t> clock(time.begin(), time.end());
            clock.push_back(0xFFFF);
            const std::array<std::vector<uint16_t>, 4> texts{heading(0x020CC7E0), heading(0x020CC800), clock, Console::textOf(planet(spot), 22)};
            for (size_t i = 0; i < 4; ++i) {
                const auto& to = title::SaveSummary::lines[i];
                Text t;
                t.columns = 32, t.rows = 2, t.x = title::SaveSummary::start(to, console.text.measure(texts[i].data(), 0));
                console.write(buffer + to.offset, texts[i], t);
            }
        }
        Text t;
        t.columns = 32, t.rows = 6, t.x = 2, t.y = 2;
        console.write(buffer + 0x3000, console.message(console.memory.word(0x020D9088 + 4 * 14)), t);
        const uint32_t base = 0x06200000 + (bottom.layers[1] >> 8 & 31) * 0x800;
        console.queue.push_back({buffer, base + 0x18000, uint32_t(file.size)});
    }
    Bytes planet(title::SaveSummary::Spot spot) const {
        return Console::need(console.localized, 0x7C7, 52 * title::SaveSummary::namesOf(spot.planet), 52);
    }
    void describeSave() {
        bottom.layers[0] = 0x2219, bottom.layers[2] = 0x2118;
        sendCommon(0x672, 18), sendCommon(0x671, 20);
        described = true;
        writeTexts(true);
    }

    // 020A1D5C and 020A1F18: the planet with its name and a marker
    void showPlanet() {
        const auto spot = title::SaveSummary::spot(save.half(0x1634));
        const auto& picture = title::SaveSummary::picture(spot);
        console.send(Console::need(console.common, picture.map).data, console.slot(3) + 320, 32);
        if (picture.label != title::SaveSummary::none) {
            const auto image = Console::need(console.common, picture.label);
            for (uint32_t i = 0; i < 3; ++i) {
                const auto part = [&](uint32_t k) { return console.memory.word(0x020D8E98 + 16 * i + 4 * k); };
                const uint32_t first = console.memory.half(0x020CE05C + 2 * part(3)) & 0x3FF;
                for (uint32_t row = 0; row < part(2); ++row)
                    console.send(image.data + 32 * (32 * row + part(0)), console.slot(13) + 32 * (first + row * part(1)), 32 * part(1));
            }
            const uint32_t name = console.memory.allocate(128);
            const auto number = int8_t(planet(spot).data[48 + spot.part]);
            if (number != -1) {
                screens::ScreenHost::Text t;
                t.mode = 2, t.columns = 4, t.rows = 1;
                console.write(name, Console::textOf(Console::need(console.localized, 0x7C8, 28 * number, 28)), t);
            }
            console.queue.push_back({name, console.slot(13) + 32 * (console.memory.half(0x020CCD8C + 6) & 0x3FF), 128});
        }
        marker = addSprite(true, 128, 96, 0x020D8AF0);
        addSprite(true, 128, 96, 0x020D8AD8);
        marker->x += picture.x * 65536, marker->y += picture.y * 65536;
    }

    // 020A10A8
    void updateSprites() {
        auto& prompt = state.controller.menu.prompt;
        if (prompt.spriteStage == title::SpriteStage::load) return;
        const auto menu = pictureMenu();
        pictures.stage = title::MenuPictures::Stage(prompt.spriteStage);
        pictures.phases = prompt.current, pictures.steps = prompt.target;
        pictures.frame(menu, [](auto) {});
        prompt.current = pictures.phases, prompt.target = pictures.steps;
    }

    // 020A03AC and 020A0248
    void unloadPage() {
        for (auto& slot : page) {
            if (slot.dress) world.release(*slot.dress);
            slot = {};
        }
        for (auto& s : state.controller.menu.slots) s.loaded = false;
    }
    void loadPage(unsigned number) {
        for (uint32_t i = 0; i < 3; ++i) {
            const uint32_t at = 12 * number + 4 * i, model = console.memory.word(0x020D8DD4 + at), colors = console.memory.word(0x020D8DF8 + at);
            if (!model) continue;
            page[i].model = world.actor(common(model));
            state.controller.menu.slots[i].loaded = true;
            if (!colors) continue;
            page[i].dress = world.textures(common(colors));
            ModelWorld::dress(*page[i].model, *page[i].dress);
        }
    }

    // 0209F9FC
    void updateModels() {
        if (!capture.active) world.clear(), world.clearMatrices(), world.aim();
        models.update(state.controller, world.angles, [&](title::ModelView::Layer layer, int index, const title::Pose& pose, int number) {
            using Layer = title::ModelView::Layer;
            auto& actor = layer == Layer::foreground ? *fixed[3] : layer == Layer::primary ? *page[index].model
                        : layer == Layer::shared ? *fixed[4] : layer == Layer::secondary ? *fixed[6 + index] : *fixed[5];
            if (layer != Layer::foreground && layer != Layer::backdrop) ModelWorld::number(actor, 0, unsigned(number));
            world.place(pose.scale, pose.rotation, pose.position);
            world.draw(actor);
        });
        for (auto& a : fixed)
            if (a) a->track.advance();
        world.placeOrigin();
    }

    // 02096768: the captured picture as a wall of blocks
    void drawTiles() {
        world.send(0x32, {0x20080000}), world.send(0x33, {0x7FFF});
        world.placeOrigin();
        for (int i = 0; i < title::TileGrid::count; ++i) drawTile(i / title::TileGrid::columns, i % title::TileGrid::columns);
    }

    // 02096840 and 02096E5C
    void drawTile(int row, int column) {
        using Grid = title::TileGrid;
        const auto& tile = capture.grid.tiles[row * Grid::columns + column];
        int depth = row < 5 ? -((5 - row) * 4096) / 40 : 0;
        if (column < 7) depth = std::min(depth, -((7 - column) * 4096) / 40);
        world.send(0x11, {});
        world.send(0x1C, {uint32_t(tile.position[0] - 7 * 4096), uint32_t(tile.position[1] + 5 * 4096), uint32_t(tile.position[2] + 0x800 + depth + 0x200)});
        const auto wave = [&](uint16_t angle) {
            const auto* pair = world.angles.sinCos + (angle >> 4) * 2;
            return std::pair{uint32_t(int32_t(pair[0])), uint32_t(int32_t(pair[1]))};
        };
        const auto [sx, cx] = wave(tile.pitch);
        const auto [sy, cy] = wave(tile.yaw);
        world.send(0x1A, {4096, 0, 0, 0, cx, sx, 0, 0 - sx, cx});
        world.send(0x1A, {cy, 0, 0 - sy, 0, 4096, 0, sy, 0, cy});
        world.send(0x1A, {4096, 0, 0, 0, 4096, 0, 0, 0, 4096});
        world.send(0x1B, {uint32_t(tile.scale[0]), uint32_t(tile.scale[1]), uint32_t(tile.scale[2])});
        world.send(0x30, {0x7FFFFFFF}), world.send(0x31, {0x7FFF7FFF});
        world.send(0x2A, {0x5ED00000u | uint32_t(capture.textureOffset) >> 3}), world.send(0x29, {0x3F1F0880});

        // 02096278: the picture reaches half a block over each edge
        constexpr int width = 0x100000 + 0x100000 / 15, height = 0xC0000 + 0xC0000 / 11;
        constexpr int w = width / 15, h = height / 11;
        const auto texel = [&](int right, int down) {
            const int x = column * w + right * w - width / 30, y = row * h + down * h - height / 22;
            return uint32_t(x >> 8 & 0xFFFF) | uint32_t(y >> 8) << 16;
        };
        const std::array<uint32_t, 4> texels{texel(1, 0), texel(1, 1), texel(0, 0), texel(0, 1)};
        world.send(0x40, {1});
        // Each side: its normal, and for its four corners the place in `texels` 1, 0, 2, 3
        constexpr uint8_t sides[6][5]{{0, 2, 0, 4, 6}, {3, 7, 5, 1, 3}, {5, 6, 4, 5, 7}, {2, 3, 1, 0, 2}, {1, 5, 4, 0, 1}, {4, 6, 7, 3, 2}};
        constexpr uint8_t order[4]{1, 0, 2, 3};
        for (const auto& side : sides)
            for (int i = 0; i < 4; ++i) {
                const uint32_t corner = 0x020D6798 + 6 * side[1 + i];
                world.send(0x22, {texels[order[i]]});
                world.send(0x21, {console.memory.word(0x020D6780 + 4 * side[0])});
                world.send(0x23, {console.memory.word(corner), console.memory.half(corner + 4)});
            }
        world.send(0x41, {}), world.send(0x12, {1});
    }

    // The picture that was asked for in the last frame, and its copy for the blocks (0203DA6C)
    void photo() {
        std::vector<uint8_t> pixels(256 * 192 * 2);
        if (photograph) photograph(pixels.data());
        picture = std::move(pixels), wanted = false;
    }
};

} // namespace app
