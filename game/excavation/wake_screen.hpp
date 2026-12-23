// The awakening of fossils in the app (Seq_WakeUp, overlay 5, 020A231C to 020A5B30): what the scene loads and shows, on top
// of the rules in game/excavation. The player picks a fossil, calls into the microphone, and names the Spectrobe that wakes up.
#pragma once

#include <algorithm>
#include <cstring>
#include <memory>

#include "awakened_record.hpp"
#include "awakening_session.hpp"
#include "fossil_pictures.hpp"
#include "name_pictures.hpp"
#include "../map/field_save.hpp"
#include "../graphics/model_world.hpp"
#include "../storage/name_keys.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {
namespace dig = excavation;

class WakeScreen : public Screen {
public:
    static constexpr int humSound = 148;
    // The original lets it go on in the lab, and ends it with the banks at the way out.
    ~WakeScreen() override { console.sounds().leaveBehind(humSound, 15); }
    WakeScreen(Console& c, Storage& s)
        : console(c), save(s), world((c.begin(5), c), 0x20000, 0x4000), sprites(0x80), host(c.spriteHost()),
          session(stageFiles(), s.flag(dig::AwakeningScreen::bothModesFlag)) {
        const auto usual = host.callback;
        host.callback = [this, usual](uint32_t callback, Sprite& sprite) {
            if (callback != 0x020A5AF8) return usual(callback, sprite);
            sprite.y -= 4 * 65536;  // the call that rises from the button
            if (++risen >= 28) risen = 0, sprite.y = 100 * 65536;
        };
        auto& voice = session.voice;
        voice.blendControl = 0x152, voice.blend = 0x808;
        voice.successes = save.state[0x10F7];
        main.layers = session.screen.main.backgrounds, sub.layers = session.screen.sub.backgrounds;
        readFossils();
        session.selection.phase = ready() ? Phase::selecting : Phase::waiting;
        loadSelection(true);
        showFull(), buildSelection(), buildMachineSprites();
        space();
        load(tube, true, true);
        registers();
        console.sound(1, humSound);
        console.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        input = in, over = false;
        const auto was = session.voice.phase;
        const int step = session.step;
        stops = 0;
        listen();
        touched = in.touching || in.pressed ? std::pair{in.x, in.y} : touched;
        Carousel::Input at;
        at.x = uint16_t(touched.first), at.y = uint16_t(touched.second);
        at.tap = in.pressed, at.held = in.touching;
        at.left = in.keys & Input::left, at.right = in.keys & Input::right, at.cancel = in.newKeys & Input::b;
        if (step == 1 && middle) session.fossilY = middle->y;
        const auto phase = session.selection.phase;
        if (step == 3) nameIt(at);
        else session.tick(at, inventory, samples, [&](auto event, auto... details) { return run(event, details...); });
        if (step == 1) {
            if (phase == Phase::confirming && middle) middle->y = session.fossilY;
            if (phase == Phase::selecting && session.fade.ready) placeMiddle();
        }
        if (step == 2) followVoice(was);
        if (step == 2 && session.step == 3) startNaming();
        registers();
        console.runSprites(sprites, host);
        console.blank();
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? sub : main; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    const dig::AwakeningSession& rules() const { return session; }

private:
    using Sprite = sprites::Sprite;
    using Phase = dig::Awakening::Phase;
    using Carousel = dig::FossilCarousel;
    using Pictures = dig::FossilPictures;
    using Machine = dig::MachinePart;
    using Slot = dig::DisplaySlot;
    using Look = dig::AwakeningSprite::Part;

    // A model on the stage. The rules know its files, clips and their times.
    struct Figure {
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        std::vector<std::vector<uint8_t>> clips;
        int32_t scale = 4096;
        uint16_t pitch = 0, heading = 0;
        Vector3 position{};
    };
    enum Place : unsigned {  // by MachinePart, then the two others
        backWheel, frontWheel, laser, room, cameraPath, fossilPath, tube, setup, fossil, spectrobe
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<Sprite> sprites;
    sprites::Host host;
    ScreenRegisters main, sub;
    dig::AwakeningSession session;
    Carousel::Inventory inventory{};
    Input input{};
    std::pair<int, int> touched{};
    VoiceSamples samples{};
    int risen = 0, stops = 0;
    bool over = false;

    std::array<Figure, 10> figures;
    std::vector<unsigned> order;  // in the list of the library

    // The sprites of the selection
    struct Shown { Sprite *tens = nullptr, *ones = nullptr, *dot = nullptr, *sign = nullptr, *fossil = nullptr; };
    std::array<Shown, Pictures::slots> shown{};
    Sprite *nameFrame = nullptr, *middleFrame = nullptr, *middle = nullptr, *exit = nullptr, *hint = nullptr;
    std::array<Sprite*, 2> handleDigits{}, ownedDigits{};
    std::array<Sprite*, 3> handle{};
    std::array<Sprite*, 6> machineSprites{};
    std::array<std::vector<uint8_t>, Pictures::slots> icons;
    std::vector<uint8_t> row = std::vector<uint8_t>(32);  // of the chosen fossil in the file 0x7CD

    // Those of the call
    std::vector<Sprite*> marks, lamps, covers;
    Sprite *status = nullptr, *talk = nullptr, *knob = nullptr, *track = nullptr, *prompt = nullptr, *rising = nullptr, *counter = nullptr;
    std::array<Bytes, 2> waves{};
    SpectrobeRecord woken;
    std::vector<uint16_t> partName;

    // -- Files

    std::vector<uint8_t> file(unsigned number) const {  // 0201DB2C or 0201E184
        const auto data = Console::need(console.common, number);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    dig::AwakeningStage::Files stageFiles() {
        return {[this](uint16_t number, int clip) -> std::optional<uint16_t> {
                    const auto data = file(number);
                    return ClipBank{{data.data(), data.size()}}.selectedLength(int16_t(clip));
                },
                [this](uint16_t species) {  // 02022EAC
                    return Bytes{console.memory.at(console.memory.word(0x020837F4 + 4 * speciesTableRow(species)), 200), 200};
                }};
    }
    uint32_t slot(Slot s) const { return console.slot(unsigned(s)); }
    void show(const std::vector<dig::AwakeningScreen::File>& files) {
        for (const auto& f : files) console.put(Console::need(console.localized, f.id), slot(f.slot));
    }
    void place() {  // 0201E56C. The colors and three maps of the lower screen begin empty.
        console.placeLayers(main, sub);
        const std::vector<uint8_t> nothing(0x800);
        for (uint32_t to : {0x05000000u, slot(Slot::subMap + 0), slot(Slot::subMap + 1), slot(Slot::subMap + 2)})
            console.put({nothing.data(), nothing.size()}, to);
    }

    // -- The save

    void readFossils() {
        for (unsigned i = 0; i < inventory.size(); ++i) {
            const uint32_t at = 0x12E8 + 4 * i;
            inventory[i] = {save.half(at), save.state[at + 2], save.state[at + 3]};
        }
    }
    unsigned stored() const {  // 02012750
        const auto& boxes = save.session.boxes;
        unsigned count = 0;
        for (size_t i = 0; i + 64 <= boxes.size(); i += 64) {
            SpectrobeRecord record;
            std::memcpy(&record, &boxes[i], sizeof record);
            count += !record.blank();
        }
        return count;
    }
    bool ready() {  // 020A8804
        if (dig::checkAwakening(field_save::read(save), stored()) == dig::AwakeningCheck::ready) return true;
        return console.sound(1, 11), false;
    }

    // -- Pictures of the selection

    void resetText() {  // 02021694
        console.text.spacing = {}, console.text.names = {}, console.text.ink = console.text.previous = 2;
    }
    Sprite* add(bool onMain, int x, int y, uint32_t look) {
        return sprites::addSprite(sprites, onMain ? 0x07000000 : 0x07000400, x, int16_t(y), look, 0, host);
    }
    static void play(Sprite* s, uint32_t script) {
        if (s) s->script = script, s->wait = 1;
    }
    uint32_t word(uint32_t table, unsigned index) const { return console.memory.word(table + 4 * index); }
    static void hide(Sprite*& s) {
        if (s) s->flags |= 2;
        s = nullptr;
    }
    static void move(Sprite* s, int x, int y) { s->x = x * 65536, s->y = y * 65536; }

    // 020A8434 and 020A8118
    void loadSelection(bool first) {
        auto& voice = session.voice;
        if (!first) {  // 020A7214
            standCamera();
            figures[fossil].position = dig::FossilModel::position;
        }
        main.layers = session.screen.main.backgrounds, sub.layers = session.screen.sub.backgrounds;
        place();
        if (first) voice.blendControl = 0x152, voice.blend = 0x808;
        show(session.screen.files);
        if (first) drawShutters(0, 18);
        loadRow();
        resetText(), console.textPalette(1, 3, 14);
        preview();
    }
    void loadRow() {  // 020A9B14
        const auto id = inventory[unsigned(session.carousel.current)].id;
        if (!id) return;
        const auto data = Console::need(console.localized, 0x7CD, 32 * (id - 501u), 32);
        row.assign(data.data, data.data + 32);
        session.descriptor = uint16_t(row[30] | row[31] << 8);
    }
    void preview() {  // 020A9BD0: the name of the fossil
        std::vector<uint8_t> tiles(256);
        if (inventory[unsigned(session.carousel.current)].id) {
            console.text.ink = 4;
            console.text.draw({tiles.data(), 8, 1, 256, 8}, Console::textOf({row.data(), row.size()}, 2).data(), 1, 0, 0);
            console.text.ink = 2;
        }
        console.send(tiles.data(), 0x06600000 + 32 * (console.memory.half(0x020B378C + 6) & 0x3FF), 256);
    }
    void loadIcons() {  // 020A9B40
        for (int i = 0; i < Pictures::slots; ++i) {
            const auto id = at(i).id;
            if (!id) continue;
            const auto data = Console::need(console.common, 0x79C, 512 * (id - 501u), 512);
            icons[unsigned(i)].assign(data.data, data.data + 512);
        }
    }
    void sendIcons() {  // 020A9A94
        for (unsigned i = 0; i < icons.size(); ++i) console.send(icons[i].data(), slot(Slot::subSpriteTiles) + 32 * word(0x020B4F70, i), 512);
    }
    const dig::Awakening::Record& at(int i) const { return inventory[unsigned(Carousel::wrap(session.carousel.current + i - Pictures::middle))]; }

    // 020A7968
    void buildSelection() {
        const int current = session.carousel.current, owned = Pictures::count(inventory);
        for (auto& icon : icons) icon.assign(512, 0);
        console.put(Console::need(console.common, 0x7A2, 0, 32), slot(Slot::subSpriteColors) + 32 * 15);
        loadIcons(), sendIcons();
        std::vector<Sprite*> all;
        for (const auto& s : Pictures::make(inventory, current, owned)) all.push_back(add(false, s.x, s.y, s.look));
        auto next = all.begin();
        nameFrame = *next++;
        for (auto& s : shown)
            for (Sprite** part : {&s.tens, &s.ones, &s.dot, &s.sign, &s.fossil}) *part = *next++;
        middle = shown[Pictures::middle].fossil;
        middleFrame = *next++;
        next += 4;  // three lines and the title
        next += 2;  // how many there are
        for (auto** s : {&handleDigits[0], &handleDigits[1], &ownedDigits[0], &ownedDigits[1], &handle[0], &handle[1], &handle[2], &exit}) *s = *next++;
        arrange(), moveHandle();
    }
    void arrange() {  // 020A9688
        for (int i = 0; i < Pictures::slots; ++i) {
            const auto s = Pictures::arrange(inventory, session.carousel.current, i);
            auto& to = shown[unsigned(i)];
            if (!s.visible) {
                for (auto* part : {to.fossil, to.tens, to.ones, to.dot, to.sign}) part->x = Pictures::hidden * 65536;
                continue;
            }
            play(to.fossil, s.chosen ? 0x020B3D7C : word(0x020BBC24, unsigned(i)));
            move(to.fossil, s.fossil.x, s.fossil.y);
            play(to.tens, word(0x020BBC70, unsigned(s.tens))), move(to.tens, s.digits.x, s.digits.y);
            play(to.ones, word(0x020BBC70, unsigned(s.ones))), move(to.ones, s.digits.x + 6, s.digits.y);
            move(to.dot, s.digits.x + 12, s.digits.y);
            if (s.fresh) move(to.sign, s.sign.x, s.sign.y);
            else to.sign->x = Pictures::hidden * 65536;
        }
    }
    void moveHandle() {  // 020A953C
        const auto h = Pictures::handle(session.carousel.current);
        handle[0]->x = h.x * 65536;
        handle[1]->x = (h.left ? h.x : Pictures::hidden) * 65536, handle[2]->x = (h.right ? h.x : Pictures::hidden) * 65536;
        play(handleDigits[0], word(0x020BBC70, unsigned(h.tens))), play(handleDigits[1], word(0x020BBC70, unsigned(h.ones)));
        handleDigits[0]->x = (h.x - 13) * 65536, handleDigits[1]->x = (h.x - 8) * 65536;
        ownedDigits[0]->x = (h.x + 2) * 65536, ownedDigits[1]->x = (h.x + 7) * 65536;
    }
    void turn() {  // 020A8F80
        for (int i = 0; i < Pictures::slots; ++i) {
            const auto by = Pictures::step(i, session.carousel.direction);
            auto& s = shown[unsigned(i)];
            play(s.fossil, word(0x020BBC24, unsigned(i)));
            for (auto* part : {s.fossil, s.tens, s.ones, s.dot, s.sign}) part->x += by.x * 65536, part->y += by.y * 65536;
        }
    }
    void placeMiddle() {
        middleFrame->x = session.carousel.previewX * 65536, nameFrame->x = session.carousel.labelX * 65536;
        if (session.carousel.hintHidden) hide(hint);
    }
    // 020A7FDC: why nothing can be woken up
    void showFull() {
        if (session.selection.phase != Phase::waiting) return;
        session.selection.elapsed = 0;
        add(true, 0, 0, 0x020BBB28);
        write(uint16_t(stored() >= 256 ? 0x4C3 : 0x4D1), slot(Slot::mainTiles + 3));
    }
    void write(unsigned message, uint32_t tilesAt) {
        using Text = dig::AwakeningScreen::PartMessage;
        const auto name = console.text.names[0];
        resetText(), console.textPalette(0, 0, Text::colorRow);
        console.text.names[0] = name;
        console.text.ink = 4;
        std::vector<uint8_t> tiles(Text::width * Text::height / 2);
        console.text.draw({tiles.data(), Text::width / 8, Text::height / 8, Text::width, Text::height}, console.message(message).data(), 0, Text::x, Text::y);
        console.text.ink = 2;
        console.put({tiles.data(), tiles.size()}, tilesAt + Text::tiles);
    }
    void buildMachineSprites() {  // 020A7F4C
        session.voice.mainControl = 0x11F18, session.carousel.hintTicks = 0;
        for (unsigned i = 0; i < machineSprites.size(); ++i)
            machineSprites[i] = add(true, int16_t(console.memory.half(0x020B46E4 + 4 * i)), int16_t(console.memory.half(0x020B46E6 + 4 * i)), 0x020BBB4C);
    }

    // -- Shutters on sub background 3

    void drawShutters(int step, int edge, int upperEdge = 6) {  // 020AF73C, 020AF914, 020AF3DC, 020AF5B4 and 020AF254
        const auto source = Console::need(console.localized, dig::AwakeningScreen::shutters);
        std::vector<uint16_t> from(1024);
        for (unsigned i = 0; i < from.size(); ++i) from[i] = source.half(2 * i);
        const auto map = dig::Shutters::draw(from.data(), step, edge, upperEdge);
        console.send(reinterpret_cast<const uint8_t*>(map.data()), shutterMap(), 1536);
    }
    void closeShutters(int step, int edge) {
        if (step != 5) return drawShutters(step, edge);
        console.send(Console::need(console.localized, 0x660).data, shutterMap(), 1536);  // all that is left
    }
    uint32_t shutterMap() const { return 0x06200000 + (sub.layers[3] >> 8 & 31) * 0x800u; }

    // -- The machine

    void standCamera() {
        world.camera.eye = {0, 0x5E65, 0x2E99A}, world.camera.target = {0, 0x1800, 0x2E99A}, world.camera.up = {0, 0, -4096};
    }
    void space() {  // 020A727C
        auto& d = world.display;
        d.control = 0x19, d.clearColor = 0x7310 | 31u << 16 | 63u << 24, d.clearDepth = 0x7FFF, d.fogColor = 0x1F7FFF, d.edges = {};
        for (unsigned i = 0; i < 32; ++i) d.fog[i] = *console.memory.at(0x020B349C + i, 1);
        auto& around = world.surroundings;
        around.lights = {{{{0, -4096, -4096}, 0x7FFF}, {{0, 4096, 4096}, 0x7FFF}, {{0, 4096, 4096}, 0x7FFF}, {{0, 4096, 4096}, 0x7FFF}}};
        around.diffuse = 0x5294, around.ambient = 0x2108, around.specular = 0x7FFF, around.emission = 0;
        world.camera.type = SceneCamera::Type::perspective;
        world.camera.lens = {0x640, 0xEBA, 0x1555, 0x199, 0x800000, 0x2666};
        standCamera();
        world.aim();
    }
    dig::AwakeningStage::Model* staged(unsigned at) {
        auto& model = at == fossil ? session.stage.fossil : at == spectrobe ? session.stage.spectrobe : session.stage.machine[at];
        return model ? &*model : nullptr;
    }
    // 0201A300 puts a model behind the others of the scene, 0201A378 and 0201A594 before them.
    void load(unsigned at, bool first, bool dressed) {
        const auto* from = staged(at);
        auto& f = figures[at];
        f = {};
        if (dressed) f.dress = world.textures(file(from->file));
        f.model = world.actor(file(from->file));
        if (from->texture) f.dress = world.textures(file(from->texture));
        if (f.dress) world.dress(*f.model, *f.dress);
        order.insert(first ? order.begin() : order.end(), at);
        if (at == fossilPath) follow(at, "fossil_locator");
        if (at == cameraPath) follow(at, "camera_locator");
        clips(at);
    }
    void release(unsigned at) {
        auto& f = figures[at];
        if (!f.model) return;
        if (f.dress) world.release(*f.dress);
        f = {};
        order.erase(std::remove(order.begin(), order.end(), at), order.end());
    }
    void clips(unsigned at) {
        auto& f = figures[at];
        auto adjust = std::move(f.model->animation.adjust);
        f.model->animation = {}, f.clips.clear();
        f.model->animation.adjust = std::move(adjust);
        for (const auto& c : staged(at)->clips) {
            f.clips.push_back(file(c.file));
            if (c.number >= 0) ModelWorld::bind(*f.model, f.clips.back(), unsigned(c.number));
        }
    }
    // 020A75A4 and 020A7620: the fossil and the camera hang on a joint of their paths.
    void follow(unsigned at, const char* name) {
        const auto whole = figures[at].model->model->whole();
        const auto joint = NameTable{whole.slice(64, whole.size - 64)}.find(name);
        figures[at].model->animation.adjust = [this, at, joint](unsigned index, JointPose& pose, const std::array<int32_t, 12>&) {
            if (!joint || index != *joint) return;
            const auto& r = pose.rotation;
            const dig::JointPlace place{{r[0], r[1], r[2]}, {r[3], r[4], r[5]}, {r[6], r[7], r[8]}, pose.translation};
            if (at == fossilPath) {
                figures[fossil].position = dig::fossilPosition(place);
            } else {
                const auto camera = dig::PathCamera::at(place);
                world.camera.eye = camera.eye, world.camera.target = camera.target, world.camera.up = camera.up;
            }
        };
    }
    void draw(unsigned at) {  // 020A7554
        auto& f = figures[at];
        if (!f.model) return;
        auto& a = f.model->animation;
        const auto& clips = staged(at)->clips;
        for (unsigned i = 0; i < clips.size(); ++i) {
            const int time = clips[i].track.frame;
            switch (Bytes{f.clips[i].data(), f.clips[i].size()}.word(0)) {
                case 0x30414342: a.jointTime = time; break;
                case 0x30414D42: a.colorTime = time; break;
                case 0x30415442: a.textureTime = time; break;
                case 0x30505442: a.patternTime = time; break;
                case 0x30415642: a.visibilityTime = time; break;
            }
        }
        using title::Rotation;
        const auto turned = Rotation::axis(world.angles, 0, f.pitch).then(Rotation::axis(world.angles, 1, f.heading)).then(Rotation::axis(world.angles, 2, 0));
        world.placeUnderCamera({f.scale, f.scale, f.scale}, turned, {f.position.x, f.position.y, f.position.z});
        world.drawPosed(*f.model);
    }

    // -- What the rules ask for

    int run(dig::Operation op) {
        if (op == dig::Operation::returnToCaller) over = true;
        return 0;
    }
    int run(dig::Awakening::Action action, unsigned = 0) {
        using Action = dig::Awakening::Action;
        switch (action) {
            case Action::cancelSound: play(exit, 0x020B5AA0), console.sound(1, 3); break;
            case Action::prepareRecord:
                load(fossil, true, false);
                figures[fossil].scale = dig::FossilModel::scale, figures[fossil].pitch = dig::FossilModel::pitch;
                figures[fossil].position = dig::FossilModel::position;
                break;
            case Action::prepareSprites:
                for (unsigned at : {backWheel, frontWheel, laser, room}) load(at, false, true);
                load(cameraPath, true, false), load(fossilPath, true, false);
                for (auto* s : machineSprites) s->flags |= 2;
                break;
            case Action::resetDisplay: sprites::hideAll(sprites), hint = nullptr; break;
            default: break;
        }
        return 0;
    }
    int run(Carousel::Event event) {
        using Event = Carousel::Event;
        switch (event) {
            case Event::cancel: play(exit, 0x020B5AA0), console.sound(1, 3); break;
            case Event::hintSound: console.sound(1, 11); break;
            case Event::showHint: hint = add(true, 128, 96, 0x020BB960); break;
            case Event::interpolate: turn(); break;
            case Event::moved: console.sound(2, 146); break;
            case Event::confirm: console.sound(2, 147); break;
            case Event::loadRecord: loadRow(); break;
            case Event::refreshSlots: loadIcons(); break;
            case Event::refreshBar: sendIcons(); break;
            case Event::refreshPreview: preview(); break;
            case Event::refreshLabels: moveHandle(); break;
            case Event::refreshDetails: arrange(); break;
            default: break;
        }
        return 0;
    }
    int run(dig::AwakeningSession::Event event, unsigned which = 0) {
        using Event = dig::AwakeningSession::Event;
        switch (event) {
            case Event::dissolveSelection: closeShutters(session.shutterStep, session.shutterEdge); break;
            case Event::drawSelectionFrame: drawShutters(session.shutterStep, session.shutterEdge); break;
            case Event::loadSelection: readFossils(), loadSelection(false); break;
            case Event::buildSelection: buildSelection(); break;
            case Event::checkCapacity: return ready();
            case Event::refreshSelection: showFull(); break;
            case Event::refreshCursor: buildMachineSprites(); break;
            case Event::begin3d: world.clear(); break;
            case Event::reset3d: world.clearMatrices(); break;
            case Event::drawCameraPath: draw(cameraPath); break;
            case Event::applyCamera: world.aim(); break;
            case Event::startListening:
                clips(laser);
                for (unsigned at : {fossilPath, cameraPath, room}) release(at);
                load(room, false, true), load(fossilPath, true, false);
                break;
            case Event::drawTube: draw(tube); break;
            case Event::drawMachine: draw(std::array<unsigned, 6>{backWheel, frontWheel, room, laser, fossil, fossilPath}[which]); break;
            case Event::raiseFossil: figures[fossil].position.y += 1024; break;
            case Event::drawVoice:
                for (unsigned at : std::vector(order)) draw(at);
                world.placeOrigin();
                break;
            case Event::submit3d: world.send(0x50, {1}); break;
            default: break;
        }
        if (event == Event::prepareScene) return 0;
        if (event == Event::applyCamera && (session.step == 2 || session.selection.phase == Phase::preparing)) figures[laser].heading += 91;
        return 0;
    }

    // -- The call

    // The microphone, as 128 samples. The original only looks for the highest of them.
    void listen() {
        samples = console.ear.voice(input.blowing, save.word(0x1594));
    }
    void placeListening() {  // 020A3ADC
        marks.clear(), lamps.clear(), covers.clear();
        prompt = rising = counter = knob = track = hint = nullptr;
        for (const auto& s : session.sprites) {
            const auto put = [&](uint32_t look) { return add(false, s.x, s.y, look); };
            switch (s.part) {
                case Look::lowMark: marks.push_back(put(0x020BBA08)); break;
                case Look::highMark: marks.push_back(put(0x020BB780)); break;
                case Look::onlyMark: marks.push_back(put(0x020BB7F8)); break;
                case Look::title: put(0x020BB924); break;
                case Look::talkButton: talk = put(0x020BB804); break;
                case Look::cancelButton: exit = put(0x020BB990); break;
                case Look::status: status = put(0x020BB7EC); break;
                case Look::meterCover: covers.push_back(put(0x020BB9D8)); break;
                case Look::lamp: lamps.push_back(put(0x020BB81C)); break;
                case Look::modeKnob: knob = put(0x020BB888); break;
                case Look::modeTrack: track = put(0x020BBBE8); break;
                case Look::frame: break;
            }
        }
    }
    void light(int variant, bool again) {  // 020A4594 and 020A5250: which of the three forms the voice would call
        const unsigned group = session.voice.challenge.variantGroup;
        for (unsigned i = 0; i < 3; ++i) {
            const unsigned color = console.memory.half(0x020B3384 + 6 * group + 2 * i);
            const bool lit = variant >= 0 && word(0x020B32A0, unsigned(variant)) == i;
            lamps[i]->script = word(lit ? 0x020BB6AC : 0x020BB688, color);
            if (again) lamps[i]->wait = 1;
        }
    }
    void refreshMode() {  // 020A5250 and 020A52F4: the lamps, and a piece of the map 0x666 with their names
        const bool timed = session.voice.challenge.mode == dig::VoiceChallenge::Mode::timed;
        if (timed) light(-1, true);
        else for (unsigned i = 0; i < 3; ++i) play(lamps[i], 0x020B51C4);
        const auto names = Console::need(console.localized, 0x666);
        const uint32_t from = 2 * word(0x020B3330, timed ? session.voice.challenge.variantGroup : 9u);
        for (unsigned i = 0; i < 4; ++i) console.send(names.data + from + 64 * i, slot(Slot::subMap + 2) + 0x2C6 + 64 * i, 52);
    }
    void restRemarks() {  // the end of 020A47D4 and 020A4594
        play(talk, 0x020B5744), play(status, 0x020B3F6C), play(exit, 0x020B3F4C);
        const bool timed = session.voice.challenge.mode == dig::VoiceChallenge::Mode::timed;
        if (!timed && rising) rising->update = 0x0201D2F4;  // this one also stands still at once
        hide(rising), hide(counter);
        if (timed) light(-1, false);
        else hide(prompt);
    }
    void followVoice(dig::VoiceScene::Phase was) {
        using P = dig::VoiceScene::Phase;
        auto& voice = session.voice;
        const bool timed = voice.challenge.mode == dig::VoiceChallenge::Mode::timed;
        if (was == P::listening) {
            const bool stopped = voice.phase == P::ready || stops == 2;
            if (stopped) restRemarks();
            else if (timed) light(voice.highlightedVariant, false);
            if (voice.phase == P::dissolve) play(status, 0x020B3F6C), hide(rising);
        }
        if (voice.promptHidden) hide(prompt);
        if (voice.hintHidden) hide(hint);
        if (was == P::ready || was == P::listening) cover();
        if (was == P::switching) {
            knob->x = voice.switchX * 65536;
            if (voice.phase == P::ready) play(knob, 0x020B578C), play(track, timed ? 0x020B53E0 : 0x020B53A8);
            if (voice.phase == P::ready && timed) for (auto*& s : marks) hide(s);
            if (voice.phase == P::ready && timed) marks.clear();
        }
    }
    void cover() {  // 020A5018, with the level before a success or a stop took it back
        dig::VoiceMeter meter = session.voice.challenge.meter;
        meter.level = session.voice.displayedLevel;
        for (unsigned i = 0; i < covers.size(); ++i) {
            const auto s = meter.segment(int(i));
            covers[i]->x = s.x * 65536;
            if (s.frame >= 0) play(covers[i], word(0x020BB6D0, unsigned(s.frame)));
        }
    }
    int run(dig::VoiceScene::Action action) {
        using Action = dig::VoiceScene::Action;
        auto& voice = session.voice;
        const auto look = [&](int part, uint32_t picture) {
            const auto start = dig::AwakeningSprite::listening(voice.challenge, voice.modesUnlocked)[unsigned(part)];
            marks.push_back(add(false, start.x, start.y, picture));
        };
        switch (action) {
            case Action::checkModes: return save.flag(dig::AwakeningScreen::bothModesFlag);
            case Action::loadListening:
                session.carousel.scroll = 0;
                main.layers = session.screen.main.backgrounds, sub.layers = session.screen.sub.backgrounds;
                place(), show(session.screen.files);
                for (unsigned i = 0; i < 2; ++i) waves[i] = Console::need(console.localized, dig::AwakeningScreen::waves[i]);
                break;
            case Action::placeSprites: placeListening(); break;
            case Action::drawEntry: drawShutters(session.shutterStep, session.shutterEdge); break;
            case Action::drawDissolve: closeShutters(session.shutterStep, session.shutterEdge); break;
            case Action::beginCapture:
                play(talk, 0x020B3F9C);
                status->script = 0x020B459C;  // the original means to restart it too, but restarts the button twice
                break;
            case Action::createIndicator: rising = add(false, 128, 100, 0x020BBA14), rising->update = 0x020A5AF8, play(exit, 0x020B3F5C); break;
            case Action::createCounter: counter = add(false, 40, 24, 0x020BB810), risen = 0; break;
            case Action::uploadFirst: console.send(waves[0].data, slot(dig::AwakeningScreen::waveSlot), 2048); break;
            case Action::uploadSecond: console.send(waves[1].data, slot(dig::AwakeningScreen::waveSlot), 2048); break;
            case Action::createTimedPrompt: prompt = add(false, 127, 96, 0x020BBBD0); break;
            case Action::createHoldPrompt: prompt = add(false, 127, 96, voice.challenge.duration == 90 ? 0x020BBBDC : 0x020BBB04); break;
            case Action::createHint: hint = add(true, 128, 96, 0x020BBB40); break;
            case Action::hintSound: console.sound(1, 11); break;
            case Action::switchSound: play(knob, 0x020B423C), console.sound(2, 149); break;
            case Action::cancelSound: play(exit, 0x020B5AA0), console.sound(1, 3); break;
            case Action::startMusic: console.sound(0, 53); break;
            case Action::stopMusic: console.sounds().stop(0); break;
            case Action::successSound: console.sound(6, 156); break;
            case Action::createMarker: look(int(marks.size()), voice.challenge.high < 16 ? marks.empty() ? 0x020BBA08 : 0x020BB780 : 0x020BB7F8); break;
            case Action::refreshMode: refreshMode(); break;
            case Action::stopCapture: ++stops; break;
            case Action::createRecord: record(); break;
            case Action::useFossil: {
                auto state = field_save::read(save);
                dig::useFossil(state, session.selection.selection);
                field_save::write(save, state);
                break;
            }
            case Action::makeName: {
                uint16_t count = save.half(0x1474);
                name = dig::DefaultName::next({row.data(), row.size()}, count);
                std::copy(name.begin(), name.end(), woken.name.begin());
                save.setHalf(0x1474, count);
                break;
            }
            case Action::showRevealLaser: clips(laser); break;
            case Action::hideFossilPath: release(fossilPath); break;
            case Action::showSetup: load(setup, true, true); break;
            case Action::hideSetup:
                save.state[0x10F7] = voice.successes;
                release(setup);
                break;
            case Action::hideFossil: release(fossil); break;
            case Action::loadSpectrobe:
                load(spectrobe, true, false);
                figures[spectrobe].scale = dig::AwakenedSpectrobe::scale, figures[spectrobe].position = dig::AwakenedSpectrobe::hidden;
                break;
            case Action::loadReveal: reveal(); break;
            case Action::spectrobeAppears: clips(spectrobe), figures[spectrobe].position = dig::AwakenedSpectrobe::position; break;
            case Action::spectrobeStands: clips(spectrobe); break;
            case Action::resetDisplay: sprites::hideAll(sprites), hint = nullptr; break;
            case Action::hideMachine: hideMachine(); break;
            case Action::hideLaser: release(laser); break;
            default: break;
        }
        return 0;
    }
    void hideMachine() {
        for (unsigned at : {fossilPath, room, backWheel, frontWheel}) release(at);
    }
    std::array<uint16_t, dig::DefaultName::length + 1> name{};

    void record() {  // 020A55D0
        const auto& chosen = session.selection.selected;
        const auto child = uint16_t(chosen.id - 500);
        const auto& r = inventory[session.selection.selection];
        const auto base = Console::need(console.localized, 0x7D2, 80 * speciesTableRow(child), 80);
        woken = dig::awakenedRecord({r.id, r.value, r.flags}, base, uint8_t(session.voice.challenge.variant));
        part = CustomPart::fromFlags(r.flags);
        picture = dig::awakenedPicture(child, part);
    }
    CustomPart part;
    uint16_t picture = 0;

    // -- The name

    using Names = dig::NamePictures;
    using Keyboard = dig::NameKeyboard;
    static constexpr auto kind = dig::NameEntry::Kind::awakened;
    std::unique_ptr<NameKeys> keys;
    Bytes species;  // the row of the new Spectrobe in 0x7D2
    Sprite* notice = nullptr;

    void startNaming() {
        auto& n = session.naming;
        const auto& v = session.voice;
        n.mainControl = v.mainControl, n.subControl = v.subControl, n.blendControl = v.blendControl;
        n.scrollLeft = v.scrollLeft, n.scrollRight = v.scrollRight;
        n.category = part.evolved;
        std::copy(name.begin(), name.end(), n.keyboard.text.begin());
        n.keyboard.length = n.keyboard.limit = dig::DefaultName::length, n.keyboard.submitEnabled = true;
        if (!keys) keys = std::make_unique<NameKeys>(console, sprites, host, kind, n.keyboard);
    }
    void nameIt(const Carousel::Input& at) {  // 020A25D0
        auto& n = session.naming;
        const auto before = n.keyboard;
        const bool editing = n.phase == dig::NameEntry::Phase::editing && session.fade.ready;
        const auto listed = Console::need(console.localized, 0x7C6);
        std::vector<uint16_t> refused(listed.size / 2);
        for (unsigned i = 0; i < refused.size(); ++i) refused[i] = listed.half(2 * i);
        session.tickNaming({input.newKeys, at.tap, at.x, at.y, input.keys}, keys->tables, NameFilter{refused.data(), refused.size()},
                           [&](auto event, auto...) { return naming(event); });
        if (editing) keys->redraw(before, at.tap, input.newKeys);
        auto& v = session.voice;
        v.mainControl = n.mainControl, v.subControl = n.subControl, v.blendControl = n.blendControl, v.blend = n.blend;
        v.scrollLeft = n.scrollLeft, v.scrollRight = n.scrollRight;
    }
    int naming(Keyboard::Sound sound) { return console.sound(1, unsigned(sound)), 0; }
    int naming(dig::Operation op) {
        if (op == dig::Operation::drawName) drawNamed();
        return 0;
    }
    int naming(dig::NameEntry::Event event) {
        using Event = dig::NameEntry::Event;
        auto& n = session.naming;
        switch (event) {
            case Event::initialize: species = Console::need(console.localized, 0x7D2, 80 * speciesTableRow(woken.species), 80); break;
            case Event::loadGraphics: loadCard(), loadKeyboard(), placeCard(), keys->place(), exit = keys->exit; break;
            case Event::drawEntry: drawShutters(n.frame, 19, 4); break;
            case Event::finishEntry:  // 020AB6B4
                n.mainControl = 0x11F18, n.subControl = 0x11F10;
                main.blend = 0x248, main.blendAlpha = 15;
                break;
            case Event::showError: {  // 020AC718
                console.sound(1, 11);
                const auto look = Names::message(kind)[0];
                notice = add(true, look.x, look.y, look.look);
                std::vector<uint8_t> tiles(0x2000);
                console.text.draw({tiles.data(), 32, 6, 192, 48}, console.message(Names::rejected).data(), 0, 0, 12);
                for (unsigned i = 0; i < 6; ++i) console.put({&tiles[1024 * i], 768}, slot(Slot::mainTiles + 3) + 0x5800 + 1024 * i);
                break;
            }
            case Event::clearError:
                console.memory.fillWords(0, slot(Slot::mainTiles + 3) + 0x5800, 0x1800);
                hide(notice);
                break;
            case Event::saveRecord: keep(); break;
            case Event::resetEditor: main.layers[0] = 3, main.layers[1] = 0x5000, main.layers[2] = 0x5200; break;
            case Event::loadBackdrop: {  // 020AEE3C
                const auto map = [&](unsigned layer) { return 0x06000000 + (main.layers[layer] >> 8 & 31) * 0x800u; };
                console.put(Console::need(console.localized, session.voice.modesUnlocked ? 0x648 : 0x649), slot(Slot::mainColors));
                console.put(Console::need(console.localized, 0x638), 0x06000000 + (main.layers[1] >> 2 & 15) * 0x4000u);
                console.put(Console::need(console.localized, 0x654), map(1)), console.put(Console::need(console.localized, 0x655), map(2));
                break;
            }
            case Event::drawExit: closeShutters(session.shutterStep, session.shutterEdge); break;
            case Event::resetDisplay: sprites::hideAll(sprites), hint = nullptr; break;
            case Event::unloadSpectrobe: release(spectrobe); break;
            case Event::hideMachine: hideMachine(); break;
            case Event::hideLaser: release(laser); break;
            default: break;
        }
        return 0;
    }
    void keep() {  // 020AA660: the Spectrobe goes into the storage
        std::copy_n(session.naming.saved.begin(), dig::DefaultName::length + 1, woken.name.begin());
        auto collection = save.collection();
        auto state = field_save::read(save);
        dig::finishAwakening(state, collection, woken, part, species.half(54), save.timer());
        field_save::write(save, state);
        save.keep(collection);
    }

    void loadCard() {  // 020ABF8C
        auto& n = session.naming;
        n.mainControl = 0x10118, n.subControl = 0x11F10;
        main.layers = {11, 0x1000, 0x1101, 0x1302}, sub.layers[2] = 0x1A05;
        n.scrollLeft = n.scrollRight = 0;
        place();
        show(Names::upperFiles(kind, false));
        resetText();
        const uint32_t map = slot(Slot::mainMap + 1);
        std::array<uint16_t, 1024> cells;
        for (unsigned i = 0; i < cells.size(); ++i) cells[i] = console.memory.half(map + 2 * i);
        const int values[] = {woken.level, woken.maxHp, woken.attack, woken.defense};
        for (unsigned i = 0; i < 4; ++i) Names::awakenedNumbers[i].draw(values[i], cells.data());
        for (unsigned i = 0; i < cells.size(); ++i) console.memory.writeHalf(map + 2 * i, cells[i]);
        const auto line = [&](const uint16_t* text, unsigned columns, uint32_t to) {
            std::vector<uint8_t> tiles(32 * columns);
            console.text.draw({tiles.data(), columns, 1, 8 * columns, 8}, text, 2, 0, 0);
            console.put({tiles.data(), tiles.size()}, slot(Slot::mainTiles + 1) + to);
        };
        line(n.keyboard.text.data(), 6, 0x55A0);
        line(Console::textOf(species, 2).data(), 8, 0x5660);
    }
    void loadKeyboard() {  // 020AB6E8
        session.carousel.scroll = 0;
        show(Names::lowerFiles(kind, session.voice.modesUnlocked));
        keys->load();
    }
    void placeCard() {  // 020AAE48
        Names::Card card{species.half(78), {}, {{{0, woken.hpPoints, species.half(32)}, {0, woken.attackPoints, species.half(40)}, {0, woken.defensePoints, species.half(48)}}}};
        for (const auto& s : Names::awakened(card)) add(true, s.x, s.y, s.look);
        console.put(Console::need(console.common, 0x79E, 512 * speciesTableRow(woken.species), 512),
                    slot(Slot::mainSpriteTiles) + 32 * (console.memory.half(0x020B75DC + 6) & 0x3FF));
        console.put(Console::need(console.common, 0x7A4, 32 * (card.nature() - 1u), 32), slot(Slot::mainSpriteColors) + 384);
    }
    void drawNamed() {  // 020A9CE0
        world.clear(), world.clearMatrices(), world.aim();
        figures[laser].heading += 91, figures[spectrobe].heading += 182;
        session.stage.advance();
        for (unsigned at : std::vector(order)) draw(at);
        world.placeOrigin();
        world.send(0x50, {1});
    }

    void reveal() {  // 020A3DD8
        main.layers = session.screen.main.backgrounds;
        show(session.screen.files);
        if (dig::AwakeningScreen::showsPartMessage(session.voice.record.flags)) {
            partName = Console::textOf(Console::need(console.localized, 0x7D0, 54 * (picture - 1u), 54), 4);
            console.text.names[0] = partName.data();
            write(dig::AwakeningScreen::PartMessage::text, slot(Slot::mainTiles + 1));
        }
        add(true, 0, 0, 0x020BC37C);
    }

    // The registers follow the rules, which keep those of the last step.
    void registers() {
        const auto& v = session.voice;
        main.control = v.mainControl, sub.control = v.subControl;
        sub.blend = v.blendControl, sub.blendAlpha = v.blend;
        main.brightness = v.brightness, sub.brightness = session.bottomBrightness;
        main.offsets[2] = v.scrollLeft, main.offsets[4] = v.scrollRight, sub.offsets[0] = session.carousel.scroll;
    }
};

} // namespace app
