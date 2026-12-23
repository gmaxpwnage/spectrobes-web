// The field: a room with the player, the partner and everyone in it (overlay 1, 020982A0 and 0209708C).
#pragma once

#include "actor_view.hpp"
#include "arrival.hpp"
#include "partner.hpp"
#include "scene.hpp"
#include "../save/species.hpp"
#include "buried.hpp"
#include "scenery.hpp"
#include "weather.hpp"
#include "shade.hpp"
#include "../graphics/billboard_world.hpp"
#include "field_save.hpp"
#include "map_dialogue.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class MapScreen : public Screen, public MapDialogue {
public:
    map::Scene scene;
    map::Save save;
    map::Target left = map::Target::none;  // where the player went

    static constexpr int rainSound = 52;
    // The original lets the rain go on in the next room, because both have the same banks.
    ~MapScreen() override { console.sounds().leaveBehind(rainSound, 15); }
    MapScreen(Console& c, Storage& s) : MapDialogue(c), console((c.begin(1), c)), storage(s), world(c, 0x40000, 0x4000), flats(c, world) {
        save = field_save::read(storage);
        console.memory.copyOut(0x0207347C, arctangent.data(), unsigned(sizeof arctangent));
        console.memory.copyOut(0x02073580, turns.data(), unsigned(sizeof turns));
        world.angles.arctangent = turns.data();
        scene.scripts.emplace();
        scene.scripts->overlay = {console.memory.at(0x020957E0, 0x44000), 0x44000};
        scene.scripts->localized = console.localized;
        scene.font = map::DialogueFont::load(console.common);
        scene.pack = console.common;
        setDisplay();
        enter();
        refresh();
    }

    bool frame(const Input& in) override {
        input = in;
        scene.overlay = turn & 1;
        scene.player.steadyWalk = BillboardWorld::steady;
        std::tie(scene.player.frame, scene.player.frameTick) = BillboardWorld::mark(*hero);  // for the sound of the steps
        const auto target = scene.tick(save, *this);
        showBrightness();
        placeUpperHalf();
        refresh();
        if (target == map::Target::none) return true;
        left = target;
        field_save::write(storage, save);
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? above : below; }
    bool mainBelow() const override { return !swapped; }
    bool halves() const override { return both; }
    ModelWorld* models3d() override { return &world; }
    Space space() const override { return {&world.engine, &world.display}; }

    // What the recovered scene asks for
    Bytes archive(const std::string& path) { return console.file(path); }
    MapScreen& player() { return *this; }
    MapScreen& symbols() { return *this; }
    MapScreen& dialogue() { return *this; }
    bool flag(unsigned id) { return save.flag(id); }
    int entryEvent() const { return save.mapId; }
    unsigned pressed() const { return input.newKeys; }
    unsigned held() const { return input.keys; }
    void interact() {}
    void clearPause() { pulse.found = false; }
    void resolveGround() {}
    bool animationTick() const { return turn & 1; }
    void clip(unsigned number, bool restart) { flats.play(*hero, number, restart); }
    void finishPlayer() {
        const auto& p = scene.player;
        for (auto* flat : {hero, heroShadow}) flat->angles = {p.modelPitch, 0, p.roll};
    }
    void sound(int number) { console.sound(1, unsigned(number)); }
    void stopSound(int number) { console.sounds().stopEffect(0, number); }
    bool musicChanged() const {  // whether the room to go to has other music
        return int8_t(map::selectRoom(save.location.flags, save, [this](unsigned id) { return storage.flag(id); }).cue) != save.fieldMusic;
    }
    void fadeMusic(int frames) { console.sounds().stop(0, frames); }
    bool musicBlocked() const { return save.flies != 0; }
    void playMusic(int song) { console.sounds().music(0, song); }
    void battleMusic(int song) { console.sounds().stop(0), console.sounds().music(0, song); }
    void change(map::Target) {}
    void updateOverlay() {}
    void finishFrame() {}

    AngleTables& angles() override { return world.angles; }
    Vector3 up() const { return {0, 4096, 0}; }
    int farZ() const { return int(header.word(0)); }
    void submit(const Camera& camera) { world.view = camera; }
    void swapBuffers(unsigned mode) { world.send(0x50, {mode}); }
    void run(map::Pass pass) {
        using P = map::Pass;
        switch (pass) {
            case P::upload:
                if (!both) console.clearSprites();
                if (backdropColors) console.queue.push_back({backdropColors + 2, 0x05000002, backdropSize - 2}), backdropColors = 0;
                break;
            case P::draw:
                moveBackdrop();
                moveScenery();
                break;
            case P::resetGeometry: world.clear(); break;
            case P::resetState: world.clearMatrices(); break;
            case P::advanceAnimations:
                for (auto& model : models)
                    for (auto& c : model->clips) c.track.advance();
                break;
            case P::updateModels:
                // The walks of the events move the player, too (0209EA6C), without the rest of his own step.
                if (flight) put(*hero, flight->body), put(*heroShadow, flight->shadow);
                else put(*hero, scene.player.model), put(*heroShadow, scene.player.shadow);
                flats.draw();
                break;
            case P::finishCamera:
                showBosses();
                for (auto& model : models) drawModel(*model);
                world.placeOrigin();
                break;
            case P::extra: drawShade(); break;
            default: break;
        }
    }
    // 020C10F8
    bool inspect(int event) {
        map::FieldCommands ahead;
        ahead.scripts = *scene.scripts;
        const auto seen = ahead.inspect(unsigned(event), save, *this);
        if (!seen) throw std::runtime_error("The script of an event is damaged.");
        scene.message.wantsShade = seen->shade, scene.message.keepShade = seen->keepShade;
        return seen->visible;
    }
    // 020C033C: one screen for the room, one for the event
    void switchScreens() {
        std::memcpy(colors.data(), console.memory.at(0x05000000, colors.size()), colors.size());
        both = false, turn = 0, scene.overlay = false, console.clearSprites(); }
    // 020C0AF0
    void loadScript(int) {
        scrollReset = 4;
        console.memory.fillWords(0, 0x06860000, 0x20000), console.memory.copy(0x06880000, 0x06860000, 0x10000);
        console.memory.fillWords(0, 0x06840000, 0x20000);
        below.control = 0x00A10058 | 0x1F00, below.layers = {0x0002, 0x0007, 0x0310, 0x0519};
        above.control = 0x00A10330, above.layers = {0x000B, 0x0212, 0x0419, 0x4084};
        scene.layers = 31;
    }
    // 020BFBE8: the pictures of the event make room for the room's again
    void release(bool) { console.memory.copy(0x06860000, 0x06880000, 0x10000); }
    // 020BF918
    void restore(bool) {
        console.memory.fillWords(0, 0x06840000, 0x20000), console.memory.fillWords(0, 0x06860000, 0x20000);
        console.memory.writeHalf(0x05000000, 0), console.memory.writeHalf(0x05000400, 0);
        below.control = 0x00A11F58, below.layers = {0x0002, 0x0007, 0x0108, 0x0209};
        above.control = 0x00A11833, above.layers = {0x0009, 0x0210, 0x041A, 0x4087};
        scene.layers |= 3;
    }
    // 02099844
    void onReturn() {
        both = again = true, turn = 0;
        console.memory.write(0x05000000, colors.data(), unsigned(colors.size()));
        clearSprites(0), clearSprites(1);
    }
    bool renamed() const override { return save.flag(159); }
    void scrollText(int x, int y) override { textScroll = {uint16_t(x & 511), uint16_t(y & 511)}; }
    bool confirm() const { return input.newKeys & 1; }
    bool toggle() const { return input.newKeys & 0x30; }
    bool touch(int& x, int& y) const { return x = input.x, y = input.y, input.pressed; }
    void drawObject(map::Scene::Actor) {}
    void releaseObject(map::Scene::Actor) {}

    // 0209BD8C. The kinds of the items are in a file of the main pack.
    // `save` is the copy that becomes the state once the room is open.
    void bury(Bytes directory, map::Save& save) {
        buried.clear(), scene.field.objects.clear();
        if (!(fieldEntry(directory, 1).half(42) & 2)) return;
        const auto room = map::BuriedItems::load(directory);
        if (!room) throw std::runtime_error("The buried items of a room are damaged.");
        switch (map::BuriedItems::source(save.location.scene)) {
        case map::BuriedItems::Source::fresh: {
            save.dug.fill(0);
            const auto kinds = Console::need(console.common, map::BuriedItems::kindFile);
            const auto parts = Console::need(console.localized, 0x7CD);  // 02023870
            buried = room->bury([&](unsigned n) { return console.random(n); }, [&](unsigned kind) { return int16_t(kinds.half(4 + 4 * kind)); },
                                [&](int item) { return parts.half(32 * (item - 501) + 30); });
            break;
        }
        case map::BuriedItems::Source::saved:  // 020A8ED0
            for (unsigned i = 0; i < room->items && i < save.objects.size(); ++i) buried.push_back(map::BuriedItem::from(save.objects[i]));
            break;
        case map::BuriedItems::Source::empty: buried.resize(room->items);
        }
        for (const auto& item : buried) scene.field.objects.push_back(item.words());
    }
    void moveWeather() {
        if (!weather) return;
        weather->update(sky(), [&](unsigned n) { return console.random(n); });
        for (size_t i = 0; i < flakes.size(); ++i) {
            const auto& flake = weather->flakes[i];
            put(*flakes[i], flake.at);
            flakes[i]->angles[2] = flake.turn;
            if (flake.clip) flakes[i]->sequence = flake.clip;
            flakes[i]->polygon = (flakes[i]->polygon & ~0x1F00u) | uint32_t(flake.alpha) << 8;
        }
    }
    // The roaming enemies and the people
    void spokeTo(Vector3 at) {
        const auto pixel = world.view.project(at).pixel;
        storage.setWord(0x60, pixel.x & 255), storage.setWord(0x64, pixel.y & 255);
    }
    unsigned random(unsigned limit) { return console.random(limit); }
    unsigned frame() const { return turn; }
    unsigned pitchDegrees() const { return scene.rig.pitchDegrees; }
    int sine(unsigned angle) const { return world.angles.sinCos[2 * angle]; }
    int cosine(unsigned angle) const { return world.angles.sinCos[2 * angle + 1]; }
    std::optional<int> floor(Vector3 at) { return ground(at, false); }
    void offsets(Vector3 at, int& y, int& z) {
        const auto offset = rolling.offset(at.z, joints);
        y = offset.y, z = offset.z;
    }
    void remember(unsigned, Vector3) {}

    // The search and the partner (020A8630 and 020A1CC4)
    void companions() {
        if (!header.half(26)) rolling.update(flight ? scene.field.position.z : scene.player.position.z);  // before the player moves
        if (scene.field.request == map::Exit::idle) showSymbols();
        showPeople();
        if (!pet) return;
        searchItems();
        map::Partner::Map m;
        m.searches = pulse.found;
        m.player = scene.field.position, m.trail = &scene.player.trail, m.valid = &scene.player.valid;
        m.angle = scene.rig.pitchDegrees, m.runs = scene.player.running, m.still = scene.field.scripted, m.evenFrame = !(turn & 1);
        // The strips of the floor have no places before the room was drawn once.
        const auto offset = drawn ? rolling.offset(partner.position.z, joints) : map::RollingFloor::Offset{};
        drawn = true;
        const auto mark = BillboardWorld::mark(*pet);
        const auto shown = partner.update(m, {mark.first, mark.second}, pet->scale[1], {offset.y, offset.z}, RadianTable{arctangent.data()}, *this);
        scene.field.offset = partner.position;  // +0x37F0
        put(*pet, shown.body), put(*petShadow, shown.shadow);
        for (auto* flat : {pet, petShadow}) flat->angles[0] = shown.heading;
        if (scene.field.scripted || entryEvent() != 0xFFFE) return;  // 020A1F90: no circle during an event
        map::Partner::Circle circle{scene.player.resume, {}};
        const auto on = world.view.project(partner.position);
        partner.call(input.touching ? std::optional(Point{input.x, input.y}) : std::nullopt, input.keys & 0x100,
                     on.inside ? std::optional(on.pixel) : std::nullopt, pulse.found, circle, *this);
        scene.player.resume = circle.held;
    }
    // 020A86C4: the ring that grows around the partner, and the marks over what it finds
    void searchItems() {
        pulse.active = scene.player.resume;
        const auto fossils = std::count_if(save.fossils.begin(), save.fossils.end(), [](const auto& f) { return !f.blank(); });
        pulse.tick(save, scene.field, buried, itemKinds, partner.position, unsigned(fossils), scene.field.scripted, !(turn & 1),
                   input.pressed ? std::optional(Point{input.x, input.y}) : std::nullopt, *this);
        scene.player.resume = pulse.active;
        for (size_t i = 0; i < marks.size(); ++i) marks[i]->visible = pulse.marks[i].visible;
        for (unsigned i = 0; i < 4; ++i) {
            const auto wave = i < 3 ? pulse.waves[i] : map::SearchPulse::Wave{};
            setAlpha(*ringModels[i]->actor, 0, unsigned(wave.opacity / 4096));
            ringModels[i]->at = {pulse.center.x, pulse.center.y + wave.height, pulse.center.z};
            ringModels[i]->scale = {pulse.scale, pulse.scale, pulse.scale};
        }
    }
    ScreenPoint project(Vector3 at) const { return world.view.project(at); }
    int markHeight(unsigned i) const { return marks[i]->position[1]; }
    void message(int event) { scene.tasks.queue(scene.field, uint16_t(event)); }
    void show(unsigned clip) { flats.play(*pet, clip, true); }
    std::optional<int> ground(Vector3 at, bool up) {
        if (const auto hit = scene.player.roomGround->probe(at, up)) return hit->coordinates.y;
        return {};
    }

private:
    using Item = BillboardWorld::Item;
    using Set = BillboardWorld::Set;
    struct Figure {
        std::unique_ptr<ModelWorld::Actor> actor;
        bool visible = true, plain = false;  // plain: the camera is not in the projection matrix
        title::Triple scale{4096, 4096, 4096}, at{};
        std::array<uint16_t, 3> turns{};
        struct Clip {
            std::vector<uint8_t> file;
            AnimationTrack track;
            uint32_t kind = 0;
        };
        std::vector<Clip> clips;
    };
    struct Person {
        Item *body = nullptr, *shadow = nullptr;
        std::array<Figure*, 2> special{};  // or two models instead
        map::ActorView view;
        bool fixed = false, shadowed = true;
    };

    Console& console;
    Storage& storage;
    ModelWorld world;
    BillboardWorld flats;
    Input input;
    // The room fills both screens. The 3D is drawn for each of them in turn, the upper one on odd turns,
    // and the other screen shows its last picture. Events use one screen only.
    unsigned turn = 0;
    bool both = true, swapped = false;
    ScreenRegisters below, above;
    bool again = false, doubled = false;
    std::array<uint8_t, 0x800> colors{};  // the room's, while an event has its own
    std::array<int16_t, 129> arctangent{}, turns{};  // in radians and in parts of 65536
    std::vector<uint8_t> headerData;
    Bytes header;
    map::RollingFloor rolling;
    std::vector<map::BuriedItem> buried;
    std::array<uint16_t, 2> textScroll{};
    unsigned scrollReset = 0;
    Set* whirl = nullptr;
    std::optional<map::Weather> weather;
    std::vector<Item*> flakes;
    std::vector<Item*> whirls;  // the symbols of enemies
    std::vector<map::RollingFloor::Matrix> joints;
    std::vector<std::unique_ptr<Figure>> models;  // in the order of drawing
    std::vector<std::unique_ptr<ModelWorld::Dress>> dresses;
    std::vector<std::unique_ptr<Set>> sets;
    std::vector<Person> people;
    Set* shadows = nullptr;
    Item *hero = nullptr, *heroShadow = nullptr, *pet = nullptr, *petShadow = nullptr;
    map::Partner partner;

    static void put(Item& item, Vector3 at) { item.position = {at.x, at.y, at.z}; }
    static std::vector<uint8_t> copy(Bytes b) { return {b.data, b.data + b.size}; }

    // An entry of a file of the field, unpacked, and its place in the memory
    std::vector<uint8_t> entry(const std::string& path, unsigned number) { return Console::unpack(fieldEntry(console.file(path), number)); }
    uint32_t load(const std::string& path, unsigned number) {
        const auto data = entry(path, number);
        const auto at = console.memory.allocate(uint32_t(data.size()));
        return console.memory.write(at, data.data(), uint32_t(data.size())), at;
    }
    std::string fileName(uint32_t descriptor) {
        std::string name;
        for (auto at = console.memory.word(descriptor + 4); *console.memory.at(at); ++at) name += char(*console.memory.at(at));
        return name;
    }

    // 02098A4C: the 3D in layer 0 under three layers, and a picture of 16 bits on the upper screen
    void setDisplay() {
        below.control = 0x00811F58, below.layers = {0x0002, 0x0007, 0x0108, 0x0209};
        above.control = 0x00A11833, above.layers = {0x2001, 0x2000, 0x0002, 0x4087};
        below.blend = 0x2E41, below.blendAlpha = 0x0800, above.blend = 0x0040;
        scene.layers = 0x13;
        clearSprites(0), clearSprites(1);
        world.send(0x60, {0xBFFF0000}), world.send(0x50, {2});
    }
    // 02005714: off the screens, and turned by nothing
    void clearSprites(unsigned engine) {
        const uint32_t at = Console::shadowSprites + 0x400 * engine;
        for (unsigned i = 0; i < 128; ++i) {
            auto& m = console.memory;
            m.writeHalf(at + 8 * i, 0x01C0), m.writeHalf(at + 8 * i + 2, 0), m.writeHalf(at + 8 * i + 4, 0);
            m.writeHalf(at + 8 * i + 6, i % 4 == 0 || i % 4 == 3 ? 0x100 : 0);
        }
    }
    // 0209C434: the pattern behind the room
    void placeBackdrop() {
        const unsigned kind = header.half(28);
        const auto at = console.memory.word(0x020D40AC + 4 * (kind >> 8)) + 8 * (kind & 0xFF);
        const auto pack = load(fileName(at), console.memory.word(at));
        const auto part = [&](unsigned i) { return std::pair{pack + 32 + console.memory.word(pack + 32 + 8 * i), console.memory.word(pack + 36 + 8 * i)}; };
        const auto tiles = console.memory.word(part(1).first);
        console.queue.push_back({part(2).first + 4, 0x06000000, 0x800});
        console.queue.push_back({part(1).first + 4, 0x06004000, ((tiles >> 8) - (tiles & 0xF0 ? 0 : 4) + 31) & ~31u});
        backdropColors = part(3).first, backdropSize = std::min(part(3).second, 512u);
    }
    uint32_t backdropColors = 0, backdropSize = 0;
    // 0209AD60. The kinds lie like the keys of a number pad, and 5 stands still.
    void moveBackdrop() {
        const unsigned kind = header.half(44);
        const int speed = header.half(46);
        if (!kind || kind > 9 || kind == 5) return;
        const int right = int(kind - 1) % 3 - 1, up = int(kind - 1) / 3 - 1;
        auto& [x, y] = backdropAt;
        x = right ? x - right * speed : 0, y = up ? y + up * speed : 0;
        below.offsets[2] = uint16_t(x >> 12 & 511), below.offsets[3] = uint16_t(y >> 12 & 511);
    }
    std::pair<int, int> backdropAt{};

    // What stands in the room besides its own model (0209C5C4)
    map::Scenery scenery;
    Figure *device = nullptr, *beam = nullptr;
    std::array<Figure*, 2> rings{};
    std::vector<unsigned> hiddenJoints;
    Figure* stand(unsigned model, unsigned pictures, std::optional<unsigned> clip = {}, bool last = false) {
        const auto file = [&](unsigned number) { return Console::unpack(Console::need(console.common, number)); };
        auto figure = std::make_unique<Figure>();
        figure->actor = world.actor(file(model));
        dresses.push_back(world.textures(file(pictures)));
        ModelWorld::dress(*figure->actor, *dresses.back());
        if (clip) addClip(*figure, file(*clip));
        return models.insert(last ? models.end() : models.begin(), std::move(figure))->get();  // 0201A528 or 0201A594
    }
    void placeScenery() {
        using S = map::Scenery;
        const auto room = map::RoomScenery::of(save.location.flags >> 12 == 8 ? save.display : save.location.flags);
        auto& body = *models.front()->actor;
        std::vector<unsigned> materials;
        const auto flag = [&](unsigned id) { return save.flag(id); };
        scenery.enter(room, world.angles.sinCos, flag, materials);
        for (const unsigned i : materials) setAlpha(body, i, 0);
        if (scenery.device.present) {
            const bool gate = (save.location.flags & 0xFFF8) == 0x6300;
            const auto& files = !gate ? S::deviceFiles : flag(map::RoomScenery::gateOpened) ? S::openGateFiles : S::gateFiles;
            device = stand(files[0], files[1]);
            device->turns[1] = scenery.device.turn, fog(*device->actor);
        }
        if (scenery.rings.present)
            for (unsigned i = 0; i < 2; ++i) rings[i] = stand(S::ringFiles[i], S::ringFiles[2], {}, i == 1), fog(*rings[i]->actor), rings[i]->plain = true;
        if (rings[1]) ModelWorld::number(*rings[1]->actor, 0, 21);
        if (scenery.beam.present) beam = stand(S::beamFiles[0], S::beamFiles[2], S::beamFiles[1]), fog(*beam->actor), beam->visible = false;
        if ((save.location.flags & 0xFFF8) == 0x108)
            for (const auto& part : map::RoomScenery::machines)
                if (flag(part.event) != part.shown)
                    if (const auto joint = body.model->skeleton.joints.find(part.material)) hiddenJoints.push_back(*joint);
        if (!hiddenJoints.empty())
            body.animation.hides = [this](unsigned joint) { return std::find(hiddenJoints.begin(), hiddenJoints.end(), joint) != hiddenJoints.end(); };
    }
    void moveScenery() {
        const auto at = [](Figure& f, Vector3 v) { f.at = {v.x, v.y, v.z}; };
        const bool goes = scene.player.walk.ignoreGround && save.location.scene != 5;
        if (scenery.update(goes ? std::optional<int>(scene.tasks.exitDelay) : std::nullopt, [&](int z) { return rolling.offset(z, joints); }))
            sound(map::Scenery::beamSound);
        if (device) at(*device, scenery.device.shown);
        for (unsigned i = 0; i < 2; ++i)
            if (rings[i]) at(*rings[i], scenery.ringPlaces[i]), rings[i]->turns[1] = scenery.ringTurns[i];
        if (beam) {
            at(*beam, scenery.beam.shown), beam->turns[0] = scenery.beamTilt;
            beam->visible = !scenery.beamFrame;  // +0x450C
            beam->scale = {scenery.beamScale, scenery.beamScale, scenery.beamScale};
        }
    }
    // 02002CA0 and 02002C1C: twelve sprites, on even turns, are the last picture of the upper screen
    void placeUpperHalf() {
        if (!both) return;
        // The frame in which an event ends fills the whole table with them.
        const uint32_t at = Console::shadowSprites + 0x400;
        for (unsigned i = 0; i < (again ? 128u : 12u); ++i) {
            const unsigned part = (i < 60 ? i : i + 4) % 12, row = 2 - part / 4, column = part % 4;
            if (turn & 1) console.memory.writeHalf(at + 8 * i, 0x01C0);
            else console.memory.writeHalf(at + 8 * i, uint16_t(0x0C00 | 64 * row)), console.memory.writeHalf(at + 8 * i + 2, uint16_t(0xC000 | 64 * column)),
                 console.memory.writeHalf(at + 8 * i + 4, uint16_t(0xF000 | row << 8 | 8 * column));
        }
        if (!again && doubled) for (unsigned i = 12; i < 128; ++i) console.memory.writeHalf(at + 8 * i, 0x01C0);
        doubled = again, again = false;
    }
    void refresh() {  // 0209A36C and 0209A2EC
        below.control = (below.control & ~0x1F00u) | (scene.layers & 31) << 8;
        if (scrollReset && !--scrollReset) scrollText(0, 0);  // 020C007C, three steps after the script was loaded
        for (unsigned i = 2; i < 4; ++i)  // 02003108: a layer that is off keeps its place
            if (scene.layers >> i & 1) below.offsets[2 * i] = textScroll[0], below.offsets[2 * i + 1] = textScroll[1];
        if (!both && scene.layers == 1) above.control &= ~0x1F00u;  // an event ends
        console.blank();
        swapped = both && turn & 1;
        if (both) ++turn;
    }
    void showBrightness() {
        const auto level = [](int v) { return uint16_t(v > 0 ? 0x4000 | v : v < 0 ? 0x8000 | -v : 0); };
        below.brightness = level(scene.tasks.top), above.brightness = level(scene.tasks.bottom);  // `top` is the main part, wherever it shows
    }

    void enter() {
        bossFiles();
        map::returnFromBattle(save, scene.field, storage.half(0x10E4));
        const Bytes angleTable{console.memory.at(0x0207347C, 258), 258};
        if (!scene.enterRoom(angleTable, save, *this)) throw std::runtime_error("The room cannot be opened.");
        const auto room = *map::archiveName(save.location.flags, save);
        headerData = entry(room, scene.selection.entry);
        header = fieldEntry({headerData.data(), headerData.size()}, 1);
        rolling = map::RollingFloor::decode(header);
        joints.resize(rolling.strips + 1u);
        scene.rig.distance = int(header.word(4)), scene.rig.pitchDegrees = header.half(30);

        // 02098808: fog and light
        auto& d = world.display;
        d.control = uint16_t(0x1D | 0x80 | header.half(24) << 8);
        d.fogOffset = uint16_t(header.word(8)), d.fogColor = header.half(32) | uint32_t(int16_t(header.half(22))) << 16;
        for (unsigned i = 0; i < 32; ++i) d.fog[i] = *console.memory.at(0x020C8898 + 4 * i) & 0x7F;
        d.clearColor = 0x3F008000, d.clearDepth = 0x0400;

        // 0209B17C: the room itself
        auto figure = std::make_unique<Figure>();
        const auto pictures = entry(room, 2);
        dresses.push_back(world.textures(copy(fieldEntry(whole(pictures), 1))));
        const auto shape = entry(room, 1);
        figure->actor = world.actor(copy(fieldEntry(whole(shape), 1)));
        ModelWorld::dress(*figure->actor, *dresses.back());
        fog(*figure->actor);
        if (const unsigned count = header.half(40)) {
            const auto pack = entry(room, header.half(54));
            for (unsigned i = 0; i < count; ++i) addClip(*figure, copy(fieldEntry(whole(pack), i + 1)));
        }
        if (!header.half(26))
            figure->actor->animation.adjust = [this](unsigned joint, JointPose& pose, const std::array<int32_t, 12>& parent) {
                if (joint < rolling.firstJoint || joint - rolling.firstJoint >= rolling.strips) return;
                const auto strip = joint - rolling.firstJoint;
                // 0209B7B0 reads the matrix so far back from the hardware, with nothing in the projection.
                world.send(0x10, {0}), world.send(0x11, {}), world.send(0x15, {}), world.send(0x12, {1}), world.send(0x10, {2});
                const auto r = title::Rotation::axis(world.angles, 0, rolling.angles[strip]);
                pose.unitRotation = false;
                for (unsigned i = 0; i < 9; ++i) pose.rotation[i] = r.rows[i / 3][i % 3];
                joints[strip] = parent;
            };
        models.push_back(std::move(figure));

        placeScenery();
        placeBackdrop();
        shadows = keep(flats.open(load(fileName(0x020C8818), 1)));
        if (save.flies) return fly(save.location.flags == 0x100);
        placePlayer();
        // 02098CD4: without a partner there is nothing to search with.
        if (const unsigned species = storage.half(0x1124); species && species <= 22) placePartner(species), search();
        placeSymbols();
        placeWeather();
        placePeople();
        if (save.location.flags == 0x100) placePod();
        begin();
    }
    void begin() {
        save.location.enter(2);
        scene.objects.insert(map::Scene::Actor::player);
    }
    // 020A17FC and 020A1588
    std::optional<map::Flight> flight;
    void fly(bool pod) {
        openPlayer(0x020C89E0);
        flight.emplace().start(save, scene.field);
        scene.player.actors.emplace(), scene.bosses.clear();
        scene.flight = [this] {
            const auto mark = BillboardWorld::mark(*hero);
            const int begins = flight->tick(save, scene.field, scene.rig.pitchDegrees, turn & 1, mark.first, mark.second, *this);
            if (begins) flats.play(*hero, unsigned(begins), true);
            if (flight->stops) hero->stopped = true;
            for (auto* flat : {hero, heroShadow}) flat->angles[0] = flight->pitch;
            heroShadow->scale = {flight->shadowSize, flight->shadowSize, flight->shadowSize};
        };
        if (pod) placePod();
        begin();
    }
    // 020A7E28 and 020A844C. Those that wait for the player have pictures of their own.
    void placeSymbols() {
        if (!scene.placeSymbols(save, *this)) throw std::runtime_error("The enemies of a room cannot be placed.");
        Set* common = whirl = keep(flats.open(load("Apl_Kan/Voltex_PACK.bin", 1)));
        for (const auto& symbol : scene.symbols) {
            const bool special = scene.encounters.spawns.at(symbol.index).rules.behavior == 4;
            auto* item = flats.add(special ? *keep(flats.open(load("Apl_Kan/Voltex2_PACK.bin", 1))) : *common, false);
            item->scale = {map::EncounterSymbol::size, map::EncounterSymbol::size, map::EncounterSymbol::size};
            whirls.push_back(item);
        }
    }
    void showSymbols() {
        for (size_t i = 0; i < whirls.size(); ++i) {
            const auto& symbol = scene.symbols[i];
            auto& item = *whirls[i];
            put(item, symbol.model);
            item.angles[0] = symbol.pitch;
            item.visible = symbol.visible;
            item.polygon = (item.polygon & ~0x1F00u) | uint32_t(symbol.opacity) << 8;
        }
    }
    // The kind of weather is in the room's header, from 1 on.
    map::Weather::View sky() const { return {scene.field.eye, scene.field.focus, scene.field.position}; }
    // The camera still looks at the corner of the map when the weather begins.
    map::Weather::View firstSky() const {
        const auto* turned = world.angles.sinCos + 2 * (uint16_t(scene.rig.pitchDegrees * 182) >> 4);
        const int away = scene.rig.distance + 4;
        return {{0, away * turned[0], away * turned[1]}, {}, scene.field.position};
    }
    void placeWeather() {
        const unsigned kind = header.half(38);
        if (!kind || kind > 4) return;
        auto* set = keep(flats.open(load(map::Weather::files[kind - 1], 1)));
        weather.emplace();
        weather->start(map::Weather::Kind(kind - 1), firstSky(), flag(map::Weather::moreSpores), [&](unsigned n) { return console.random(n); });
        if (weather->kind == map::Weather::Kind::rain) console.sounds().stop(0), sound(rainSound);  // instead of music
        for (const auto& flake : weather->flakes) {
            auto* item = flakes.emplace_back(flats.add(*set, false));
            if (weather->kind == map::Weather::Kind::rain) item->scale = {4 * 4096, 4 * 4096, 4 * 4096};
            put(*item, flake.at);
            if (flake.clip) item->sequence = flake.clip;
        }
    }
    static Bytes whole(const std::vector<uint8_t>& v) { return {v.data(), v.size()}; }
    Set* keep(Set set) { return sets.push_back(std::make_unique<Set>(std::move(set))), sets.back().get(); }
    static void setAlpha(ModelWorld::Actor& a, unsigned material, unsigned alpha) {  // 0202F310
        auto& byte = a.file[size_t(a.model->whole().data - a.file.data()) + a.model->materialRecord(material) + 14];
        byte = uint8_t((byte & 0xE0) | alpha);
    }
    static void fog(ModelWorld::Actor& a) {  // 0202EEBC
        for (unsigned i = 0; i < a.model->materials.count(); ++i) a.file[size_t(a.model->whole().data - a.file.data()) + a.model->materialRecord(i) + 13] |= 0x80;
    }
    void addClip(Figure& figure, std::vector<uint8_t> file, unsigned number = 0) {
        ModelWorld::Actor one;
        world.play(one, std::move(file), true, number);
        figure.clips.push_back({std::move(one.clip), one.track, 0});
        auto& mine = one.animation;
        auto& all = figure.actor->animation;
        auto& kind = figure.clips.back().kind;
        if (mine.joints) all.joints = mine.joints, kind = 0;
        if (mine.colors) all.colors = mine.colors, kind = 1;
        if (mine.textures) all.textures = mine.textures, kind = 2;
        if (mine.patterns) all.patterns = mine.patterns, kind = 3;
        if (mine.visibility) all.visibility = mine.visibility, kind = 4;
    }
    void drawModel(Figure& f) {
        if (!f.visible) return;
        auto& a = f.actor->animation;
        int* times[] = {&a.jointTime, &a.colorTime, &a.textureTime, &a.patternTime, &a.visibilityTime};
        for (const auto& c : f.clips) *times[c.kind] = c.track.frame;
        const auto axis = [&](int i) { return title::Rotation::axis(world.angles, i, f.turns[unsigned(i)]); };
        const auto turned = axis(0).then(axis(1)).then(axis(2));
        if (f.plain) world.place(f.scale, turned, f.at);
        else world.placeUnderCamera(f.scale, turned, f.at);
        world.drawPosed(*f.actor);
    }

    void drawShade() {
        map::Shade shade;
        shade.shown = 1, shade.from = scene.field.eye, shade.toward = scene.field.focus;
        shade.angle = uint16_t(scene.rig.pitchDegrees), shade.alpha = scene.message.alpha, shade.target = scene.message.targetAlpha;
        std::array<int32_t, 12> view;
        for (unsigned i = 0; i < 12; ++i) view[i] = world.view.view[i / 3][i % 3];
        // The registers of the commands follow each other from 0x04000440, number 0x10, and 0x04000400 takes any.
        std::vector<uint32_t> values;
        unsigned op = 0, left = 0;
        map::drawShade(shade, view, world.angles, [&](uint32_t to, uint32_t value) {
            static constexpr auto count = [](unsigned number) { return number == 0x17 ? 12u : number == 0x1A ? 9u : number == 0x1B || number == 0x1C ? 3u : number == 0x23 ? 2u : number == 0x11 || number == 0x41 ? 0u : 1u; };
            if (!left) {
                op = to == 0x04000400 ? value : (to - 0x04000400) / 4, left = count(op), values.clear();
                if (to == 0x04000400) return;
                if (!left) return world.send(uint8_t(op), {});
            }
            values.push_back(value);
            if (!--left) world.send(uint8_t(op), values.data(), unsigned(values.size()));
        });
    }
    // 0201890C for the picture and for its shadow, which is 16 of 31 opaque and has the number 1
    std::pair<Item*, Item*> pair(Set& set, int scale) {
        auto* body = flats.add(set, true);
        auto* shadow = flats.add(*shadows, false);
        shadow->polygon = (shadow->polygon & ~0x7FF00u) | 0x3000;
        body->scale = shadow->scale = {scale, scale, scale};
        return {body, shadow};
    }

    map::Arrival::Saved saved() const {
        map::Arrival::Saved s;
        s.before = save.location.scene, s.event = save.mapId, s.entrance = save.status;
        s.position = save.location.position, s.heading = save.location.heading;
        s.eye = save.eye, s.target = save.focus, s.partner = field_save::place(storage, 0xA8);
        return s;
    }
    // 020A0094 and 020A118C
    void openPlayer(uint32_t file) {
        const auto items = Console::need(console.localized, 0x7CB);
        unsigned color = 0;
        for (uint32_t at = 0; at + 80 <= items.size; at += 80)
            if (items.half(at) == save.party.equipment) color = items.word(at + 0x4C) >> 16 & 3;
        std::tie(hero, heroShadow) = pair(*keep(flats.open(load(fileName(file), 1), 4 + color)), 4 * 4096);
    }
    void placePlayer() {
        openPlayer(0x020C89A4);
        auto s = saved();
        auto& p = scene.player;
        p.height = hero->scale[1];
        auto here = map::Arrival::player(s, save.location.position, *p.roomGround, [&](unsigned id) { return save.flag(id); }, scene.rig, scene.field);
        if (here.settles) map::Arrival::settle(here.position, 4096, *p.roomGround);  // before the size of the picture is set
        if (here.heading) p.heading = *here.heading;
        if (here.clearsSurface) save.surfaceFlag = false;
        hero->visible = heroShadow->visible = here.visible;
        keepsPartner = here.keepsPartner;
        p.position = p.lastPosition = scene.field.position = here.position;
        p.pitchDegrees = scene.rig.pitchDegrees;
        scene.field.heading = p.heading;
        scene.field.focus = {here.position.x, here.position.y, here.position.z - 40960};
        if (save.mapId == map::Arrival::opening) p.walk.start(save, scene.field, map::Arrival::openingWalk, 240, true, 8);
    }
    bool keepsPartner = false;
    // 020A6DF8 and 020A6B34
    void placePartner(unsigned species) {
        partner.body = species - 1;
        std::tie(pet, petShadow) = pair(*keep(flats.open(load(fileName(0x020C8A38 + 8 * partner.body), 1), 4 + storage.state[0x1134])), 4 * 4096);
        partner.position = map::Arrival::partner(saved(), scene.field.position, keepsPartner, [&](unsigned id) { return save.flag(id); });
        if (save.mapId == map::Arrival::opening) pet->visible = petShadow->visible = false;
    }
    // 020A8FA8: the ring of the search and its waves
    void search() {
        auto pictures = copy(Console::need(console.common, 0x82));
        dresses.push_back(world.textures(std::move(pictures)));
        for (unsigned i = 0; i < 4; ++i) {
            auto figure = std::make_unique<Figure>();
            figure->actor = world.actor(copy(Console::need(console.common, 0x83)));
            ModelWorld::dress(*figure->actor, *dresses.back());
            ModelWorld::number(*figure->actor, 0, 0x33 + i);
            ringModels[i] = figure.get();
            models.insert(models.begin(), std::move(figure));
        }
        // 020A927C: a mark over each buried item
        const auto kinds = Console::need(console.common, map::BuriedItems::kindFile);
        for (unsigned i = 0; 4 * i + 8 <= kinds.size; ++i) itemKinds.push_back({int8_t(kinds.data[4 * i + 6]), int8_t(kinds.data[4 * i + 7])});
        auto* set = keep(flats.open(load(fileName(0x020C8B54), 1)));
        for (const auto& item : buried) {
            auto* mark = marks.emplace_back(flats.add(*set, false));
            put(*mark, {item.position.x, map::BuriedItems::stand(item.position, *scene.player.roomGround), item.position.z});
            mark->angles[0] = 0xC004, mark->scale = {0x4000, 0x4000, 0x4000};
            if (const auto clip = map::BuriedItems::clip(item.item)) mark->sequence = *clip;
        }
        // 020237B8: the partner's record, or that of the one the map shows instead
        const unsigned species = storage.word(0x880) ? (storage.word(0xB4) + 1) & 0xFFFF : storage.half(0x1124);
        const unsigned senses = Console::need(console.localized, 0x7D2).half(80 * spectrobes::speciesTableRow(species) + 78);
        pulse.range = map::searchRange(senses >> 7 & 15), pulse.senses = senses >> 11;
        pulse.modelRadius = int16_t(ringModels[3]->actor->model->whole().half(50));
        pulse.marks.resize(buried.size());
    }
    bool drawn = false;
    map::SearchPulse pulse;
    std::vector<map::ItemKind> itemKinds;
    std::vector<Item*> marks;
    std::array<Figure*, 4> ringModels{};
    // 02098FA0 and 020AA3F0
    void placePeople() {
        const auto& all = *scene.player.actors;
        people.resize(all.size());
        for (unsigned i = 0; i < all.size(); ++i) {
            const auto spawn = scene.room.spawn(i);
            // Without a picture it is only a place where something can be looked at.
            if (!spawn || scene.room.definitions[i].resource == UINT32_MAX) continue;
            if (spawn->kind == map::RoomActors::Kind::large) {
                for (auto& boss : scene.bosses)
                    if (boss.actor == i) boss.figure.look(all[i], scene.field), standBoss(boss.figure);
                continue;
            }
            auto& person = people[i];
            if (spawn->kind == map::RoomActors::Kind::special) {
                person.view.alpha = 0;  // 020AB2CC leaves it at zero, so it fades in
                // 020AB3C8 has places for a second model, but no one uses it.
                if (spawn->model >= 29 && spawn->model < 32) person.special[0] = stand(150 - spawn->model, 147 - spawn->model);
                continue;
            }
            if (spawn->kind != map::RoomActors::Kind::normal) continue;
            const auto file = scene.room.resources.at(spawn->model);
            const bool mark = file == 34;
            person.fixed = file == map::ActorView::fixedModel, person.shadowed = !person.fixed;
            auto* set = mark ? whirl : keep(flats.open(load(fileName(0x020C8BBC + 8 * file), 1)));  // 020AA738 or 020AA7DC
            std::tie(person.body, person.shadow) = pair(*set, 4 * 4096);
            if (mark) person.shadow->scale = {0, 0, 0};
            (*scene.player.actors)[i].modelHeight = person.body->scale[1];
            if (!header.half(26) && std::abs(int64_t(all[i].position.z) - scene.player.position.z) >= map::ActorView::sight)
                person.view.alpha = 1, person.view.visible = person.view.shadow = false;
        }
    }
    void showPeople() {
        const auto& all = *scene.player.actors;
        for (size_t i = all.size(); i-- > 0;) {
            auto& person = people[i];
            const auto& actor = all[i];
            if (auto* figure = person.special[0]) {
                const auto at = person.view.placeSpecial(actor.position, rolling.offset(actor.position.z, joints));
                if (!header.half(26)) person.view.fadeSpecial(actor.position.z, scene.player.position.z);
                figure->visible = person.view.visible && !actor.hidden && !actor.removed;
                figure->at = {at.x, at.y, at.z};
                for (unsigned k = 0; !header.half(26) && k < figure->actor->model->materials.count(); ++k) setAlpha(*figure->actor, k, unsigned(person.view.alpha));
            }
            if (!person.body) continue;
            // Before the distance is looked at (020A9C4C), so that everyone takes the first pose in the first frame
            if (person.view.change(actor.clip, !(turn & 1))) flats.play(*person.body, actor.clip, true);
            if (!header.half(26)) person.view.fade(actor.position.z, scene.player.position.z, person.shadowed);
            person.body->visible = !actor.hidden && !actor.removed && person.view.visible;
            person.shadow->visible = person.body->visible && person.shadowed && person.view.shadow;
            person.body->polygon = (person.body->polygon & ~0x1F00u) | uint32_t(person.view.alpha) << 8;
            const auto offset = rolling.offset(actor.position.z, joints);
            const auto at = map::ActorView::place(actor.position, offset, person.body->scale[1]);
            put(*person.body, at.model), put(*person.shadow, at.shadow);
            for (auto* flat : {person.body, person.shadow}) flat->angles[0] = person.fixed ? uint16_t(0) : uint16_t(0xFFFF - scene.rig.pitchDegrees * 182);
        }
    }
    // The bosses that stand in a room (020AFE10, 020B0028 and 020AFCE4) have the models of their battles.
    struct Standing { Figure* figure; uint16_t model; };
    std::vector<Standing> standing;
    Bytes enemyRecord(unsigned enemy) const {  // 02022E78
        return {console.memory.at(console.memory.word(0x020836E8 + 4 * *spectrobes::speciesRow(3, enemy)), 200), 200};
    }
    void standBoss(map::BossFigure& boss) {
        if (!boss.model) return;
        auto* figure = stand(boss.model, boss.texture);
        figure->scale = {map::BossFigure::scale, map::BossFigure::scale, map::BossFigure::scale};
        if (boss.clipFile) {
            const auto record = enemyRecord(boss.enemyNumber);
            for (unsigned i = 0; i < 4; ++i)
                if (const unsigned file = record.half(16 + 2 * i))
                    if (const int number = int16_t(record.half(24 + 8 * unsigned(boss.action) + 2 * i)); number >= 0)
                        addClip(*figure, copy(Console::need(console.common, file)), unsigned(number));
        }
        standing.push_back({figure, boss.model});
    }
    void showBosses() {
        for (size_t i = 0; i < standing.size(); ++i) {
            Figure*& figure = standing[i].figure;
            uint16_t& model = standing[i].model;
            auto& boss = scene.bosses[i].figure;
            const bool falls = model != boss.model;  // it leaves its body behind
            if (falls) {
                const auto old = std::find_if(models.begin(), models.end(), [&](const auto& m) { return m.get() == figure; });
                models.erase(old);
                figure = stand(model = boss.model, boss.texture);
                figure->scale = {map::BossFigure::scale, map::BossFigure::scale, map::BossFigure::scale};
            }
            // The original places the body one frame late, so that the boss blinks.
            if (!falls || BillboardWorld::steady) figure->at = {boss.displayed.x, boss.displayed.y, boss.displayed.z};
            figure->visible = boss.drawn;
            for (auto& c : figure->clips) c.track.playing = boss.clip.playing, c.track.loop = boss.clip.loop, c.track.speed = boss.clip.speed;
            if (!figure->clips.empty()) figure->clips[0].track.frame = boss.clip.frame;
            for (unsigned k = 0; k < figure->actor->model->materials.count(); ++k) {
                if (!falls && (!scene.field.bossEvent || !boss.diffuse)) setAlpha(*figure->actor, k, boss.alpha);
                if (scene.field.bossEvent && boss.action == map::BossFigure::Action::wait) setDiffuse(*figure->actor, k, boss.diffuse);
            }
        }
    }
    static void setDiffuse(ModelWorld::Actor& a, unsigned material, unsigned color) {  // 0202F3A0
        auto* at = a.file.data() + size_t(a.model->whole().data - a.file.data()) + a.model->materialRecord(material) + 4;
        at[0] = uint8_t(color), at[1] = uint8_t((at[1] & 0x80) | color >> 8);
    }
    void bossFiles() {
        auto& files = scene.bossFiles;
        files.modelRecord = [this](uint16_t enemy) { return enemyRecord(enemy); };
        files.clipLength = [this](uint16_t file, int16_t number) -> std::optional<uint16_t> {
            const auto clip = spectrobes::JointClip::open(Console::need(console.common, file), unsigned(number));
            if (!clip) return {};
            return uint16_t(clip->frames());
        };
        files.diffuse = [this](uint16_t model) {
            const auto file = Console::unpack(Console::need(console.common, model));
            const auto open = spectrobes::Model::open({file.data(), file.size()});
            if (!open) return uint16_t(0);
            const auto* at = open->whole().data + open->materialRecord(0) + 4;
            return uint16_t((at[0] | at[1] << 8) & 0x7FFF);
        };
    }
    // 020ACCA0: the pod that heals, which is drawn last
    void placePod() {
        auto figure = std::make_unique<Figure>();
        const auto file = [&](unsigned number) { return Console::unpack(Console::need(console.common, number)); };
        figure->actor = world.actor(file(0x73));
        dresses.push_back(world.textures(file(0x72)));
        ModelWorld::dress(*figure->actor, *dresses.back());
        figure->at = {0xA000, 0, int32_t(0xFFFE3667)};
        addClip(*figure, file(0x70)), addClip(*figure, file(0x71));
        for (auto& c : figure->clips) c.track.speed = 2048, c.track.playing = false;  // until it heals
        models.push_back(std::move(figure));
    }
};

} // namespace app
