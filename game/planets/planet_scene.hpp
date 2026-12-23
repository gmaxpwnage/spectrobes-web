// Planet selection (overlay 1, Seq_SelPlanet): the set-up at 020B160C and the frame at 020B1D50.
#pragma once

#include "../graphics/material_fields.hpp"
#include "planet_labels.hpp"
#include "planet_selection.hpp"
#include "../title/model_view.hpp"
#include "../graphics/model_world.hpp"
#include "planet_dialogue.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {
namespace planet = spectrobes::planet;
namespace planet_selection = spectrobes::planet_selection;

class PlanetScene : public Screen {
public:
    PlanetScene(Console& c, Storage& s) : console(c), save(s), world((c.begin(1), c), 0x40000, 0x4000), list(64), text{screen, words, {}, {}, 0, 0, 4}, talk(c, s, world.angles) {
        main.control = 0xA11158, main.layers = {2, 0x8700, 0x8901, 0x8603};
        sub.control = 0x811C33, sub.layers = {0x8E01, 0x8C00, 0x100E, 0x4287};
        main.blend = 0x2E41, main.blendAlpha = 0x0800, sub.blend = 0x40;
        console.placeLayers(main, sub);
        world.display.control = 0x1D, world.display.clearColor = 0x3F000000, world.display.edges = {}, world.display.clearDepth = 0xFFFF;
        world.camera.lens.farZ = 0x2710000;
        world.camera.lens.sine = int16_t(c.memory.half(0x0206F9D0)), world.camera.lens.cosine = int16_t(c.memory.half(0x0206F9D2));

        c.memory.copyOut(0x02073580, turns.data(), unsigned(sizeof turns));
        world.angles.arctangent = turns.data();

        // 020B1760 and the choice of the first state at the end of 020B160C
        planet_selection::Selection from;
        spectrobes::Location location;
        location.scene = save.half(0x7A), location.previous = save.half(0x7C);
        planet_selection::enter(from, visit, location, save.half(0x874));
        planet_selection::begin(from, save.half(4));
        save.setHalf(0x7A, location.scene), save.setHalf(0x7C, location.previous);
        screen.target = from.planet, screen.current = from.column, screen.previousRowAtShip = from.row;
        screen.focused = from.mode, screen.row = from.cursor, screen.state = from.state;
        screen.story = 0xFFFF, screen.slide = 32, screen.fade = 31;
        screen.panelTop = screen.panelBottom = -0xFF000;
        screen.innerView = screen.target < 6;

        loadBodies(), loadShips(), loadPictures(), connect();
        if (screen.state == 17) {  // 020B2B14 and 020B2A28
            screen.models[3].mode = 4, screen.slide = 0;
            screen.sprites[planet::Screen::title].x = planet::Sprite::hidden;
        }
        for (unsigned i = 0; i < 3; ++i) world.view.view[i][i] = 4096;  // no camera yet
        console.sound(0, 3);  // 020B174C
        finish();
    }

    bool frame(const Input& in) override {
        if (captured) capture();
        console.clearSprites();
        runTask();
        talk.tick(in, brightness[0], brightness[1]);
        const auto layers = [](std::initializer_list<unsigned> which, int32_t y) {
            planet::Layers out;
            for (unsigned i : which) out.mode[i] = 2, out.scroll[i] = {0, y};
            return out;
        };
        auto top = layers({1, 2}, screen.panelTop), bottom = layers({0, 1}, screen.panelBottom);
        planet::Screen::Input input{in.pressed, in.x, in.y, in.newKeys, in.touching};
        update(input, top, bottom);
        screen.models[1].position = screen.ship.position;  // the end of 020B5EF4

        world.clear(), world.clearMatrices();
        world.camera.eye = screen.eye, world.camera.target = screen.look;
        world.aim();
        if (!models[2]->layers.empty()) {  // the two clips of the late ship take turns
            models[2]->track.playing = screen.glowA & 1;
            models[2]->layers[0].track.playing = screen.glowB & 1;
        }
        for (auto& m : models)
            if (m && m->track.present) m->advance();
        models[3]->track.advance();  // the clock of two models: in the list twice, but only the last one shows it
        for (unsigned i = unsigned(models.size()); i--;) drawModel(order[i]);
        world.placeOrigin(), world.send(0x50, {3});

        for (unsigned i = 0; i < slots.size(); ++i) {
            auto& r = text.records[slots[i]];
            const auto& s = screen.sprites[slots[i]];
            r.x = s.x, r.y = s.y, r.flags = uint8_t(s.attributes), list[i] = r;
        }
        console.runSprites(list, spriteHost, 0, 0, talk.nextSprite());
        for (unsigned i = 0; i < slots.size(); ++i) {
            text.records[slots[i]] = list[i];
            screen.sprites[slots[i]] = {list[i].x, list[i].y, uint8_t(list[i].flags)};
        }
        finish();
        if (!over) return true;
        console.sounds().stop(0, 15), leave();
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? sub : main; }
    bool mainBelow() const override { return true; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    const planet::Screen& rules() const { return screen; }

private:
    using Actor = std::unique_ptr<ModelWorld::Actor>;
    using Dress = std::unique_ptr<ModelWorld::Dress>;
    // The sprites in the order in which the game makes them, by their slot (020B4F5C, 020B4D04, 020B41B4, 020B31A4, 020B3068)
    struct Start { uint8_t slot; bool lower; int16_t x, y; uint32_t picture; };
    static constexpr Start starts[]{
        {0, false, -255, -255, 0x020D4B90}, {1, false, -255, -255, 0x020D4B90}, {2, false, -255, -255, 0x020D4B90},
        {11, false, -255, -255, 0x020D4B78}, {12, false, -255, -255, 0x020D4AF4}, {13, false, -255, -255, 0x020D4BE4},
        {30, false, 0, 0, 0x020D4CC8}, {3, false, -255, 0x60, 0x020D4CD4}, {4, false, -255, 0x68, 0x020D4BA8},
        {5, false, -255, 0x70, 0x020D4AC4}, {6, false, -255, 0x78, 0x020D4ADC}, {7, false, -255, 0x80, 0x020D4AE8},
        {8, false, -255, 0x88, 0x020D4B00}, {9, false, -255, 0x90, 0x020D4B48}, {10, false, -255, -255, 0x020D4BF0},
        {14, true, 24, 10, 0x020D4C20}, {15, true, 8, 10, 0x020D4BFC}, {16, true, 32, 28, 0x020D4AAC}, {17, true, 16, 28, 0x020D4BB4},
        {18, true, 0, 8, 0x020D4B60}, {19, true, 447, 24, 0x020D4C8C}, {20, true, 441, 16, 0x020D4B6C}, {23, true, -247, 90, 0x020D4B54},
        {24, true, -227, 90, 0x020D4A7C}, {25, true, -207, 90, 0x020D4AD0}, {26, true, -187, 90, 0x020D4AA0},
        {27, true, -235, 74, 0x020D4B30}, {28, true, -255, 72, 0x020D4C74}, {29, true, 435, 56, 0x020D4B9C},
        {31, false, 218, 4, 0x020D4C14}, {32, false, 6, 154, 0x020D4CBC}, {33, false, 208, 112, 0x020D4CA4}, {34, false, 208, 112, 0x020D4B18},
        {35, false, 208, 160, 0x020D4A4C}, {36, false, 208, 160, 0x020D4A94}, {37, false, -255, -255, 0x020D4A70}};

    Console& console;
    Storage& save;
    ModelWorld world;
    std::array<int16_t, 129> turns{};  // of the arctangent, in parts of 65536
    sprites::Host spriteHost;
    std::vector<sprites::Sprite> list;
    ScreenRegisters main, sub;
    planet_selection::Visit visit;
    planet::Screen screen;
    planet::Screen::Host host;
    planet::PlanetText::Host words;
    planet::PlanetText text;
    std::optional<planet::Labels> labels;
    PlanetDialogue talk;
    std::array<Actor, 17> models;
    std::vector<Dress> dresses;
    std::array<uint8_t, std::size(starts)> slots{};
    // The game puts each new model before the others.
    static constexpr uint8_t order[17]{0, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 1, 3, 2, 14, 15, 16};
    enum class Task { brighten, choose, darken } task = Task::brighten;
    bool captured = false;
    int32_t brightness[2]{16, 16};  // 020847C8 and 020847F8
    bool over = false;

    std::vector<uint8_t> file(unsigned id) { return Console::unpack(Console::need(console.common, id)); }
    void loadLocalized(unsigned id, unsigned to) {
        const auto data = Console::unpack(Console::need(console.localized, id));
        console.memory.write(console.slot(to), data.data(), uint32_t(data.size()));
    }
    // 020B5068
    void loadBodies() {
        const auto make = [&](unsigned at, unsigned model, unsigned textures) {
            dresses.push_back(world.textures(file(textures)));
            models[at] = world.actor(file(model));
            ModelWorld::dress(*models[at], *dresses.back());
        };
        for (auto& m : screen.models) m.scale = {4096, 4096, 4096};
        make(0, 0x9F, 0x92);
        screen.models[0].scale = {40 * 4096, 40 * 4096, 40 * 4096};
        constexpr uint8_t bodies[]{0x96, 0x98, 0x97, 0x96, 0x99, 0x9A, 0x9B, 0x9C, 0x9E, 0x9D};
        constexpr uint8_t textures[]{0x89, 0x8B, 0x8A, 0x89, 0x8C, 0x8D, 0x8E, 0x8F, 0x91, 0x90};
        constexpr int32_t scales[]{0, 0x2000, 0x3000, 0x2000, 0x2000, 0x4000, 0x4000, 0x4000, 0x2000, 0x2000};
        for (unsigned i = 0; i < 10; ++i) {
            make(4 + i, bodies[i], textures[i]);
            if (i == 2) world.play(*models[4 + i], file(0x86));
            if (i == 8) world.play(*models[4 + i], file(0x87));
            screen.models[4 + i].scale = {scales[i], scales[i], scales[i]};
            screen.bodies[i].size = 0x7540;  // the height of the last model for all but two
        }
        screen.bodies[2].size = 0x6000, screen.bodies[3].size = 0xE000;
        planet::arrangeBodies(screen.bodies, world.angles, save.flag(0x269));
        screen.models[13].tilt = screen.bodies[9].tilt, screen.models[13].roll = screen.bodies[9].roll;
    }
    // 020B46E0 and 020B42F8
    void loadShips() {
        const bool late = save.flag(228);
        dresses.push_back(world.textures(file(late ? 0x93 : 0x94)));
        const auto ship = [&](unsigned at, const Dress& dress) {
            models[at] = world.actor(file(late ? 0xA0 : 0xA1));
            ModelWorld::dress(*models[at], *dress);
            world.play(*models[at], file(late ? 0x85 : 0x88));
            models[at]->track.playing = at != 1;
        };
        ship(1, dresses.back()), ship(3, dresses.back());
        const unsigned at = screen.target == 6 || screen.target == 7 ? 5 : screen.target;
        const auto& body = screen.bodies[at];
        screen.ship.position = body.position, screen.ship.position.z += body.size + 0x2000;
        screen.models[1].position = screen.ship.position, screen.models[1].scale = {1024, 1024, 1024};
        screen.models[3].position = body.position, screen.models[3].position.y += at == 8 ? 0x14000 : 0x10000;
        const auto ring = int32_t(console.memory.word(0x020C9BB4 + 4 * at));
        screen.models[3].scale = {ring, ring, ring};

        dresses.push_back(world.textures(file(late ? 0x93 : 0x94)));
        ship(2, dresses.back());
        if (late) world.playToo(*models[2], file(0x84)), screen.glowA |= 1, screen.glowB &= ~1u;  // the second one waits
        screen.beacon.position = screen.ship.position, screen.beacon.parent = planet::Screen::besideShip;  // 020B5948
        models[2]->animation.adjust = [this](unsigned joint, spectrobes::JointPose&, const auto&) { if (!joint) rollShip(); };
        if (late) return;
        dresses.push_back(world.textures(file(0x95)));
        for (unsigned i = 14; i < 17; ++i) models[i] = world.actor(file(0xA2)), ModelWorld::dress(*models[i], *dresses.back());
        models[14]->animation.adjust = [this](unsigned joint, spectrobes::JointPose& pose, const auto&) { moveGlow(joint, pose); };
    }
    title::Rotation aboutZ(uint16_t angle) const { return title::Rotation::axis(world.angles, 2, angle); }
    // 020B4C9C: the ship rolls about its own length
    void rollShip() {
        uint32_t values[9];
        const auto turned = aboutZ(screen.ship.roll);
        for (unsigned i = 0; i < 9; ++i) values[i] = uint32_t(turned.rows[i / 3][i % 3]);
        world.send(0x1A, values, 9);
    }
    // 020B4A98: the glow around the landing ship
    void moveGlow(unsigned joint, spectrobes::JointPose& pose) {
        if (!joint) return rollShip();
        if (joint > 9) return;
        const int32_t size = screen.field1F4C + 4096;
        pose.scale = {size, size, size};
        if (joint > 6) return;
        const auto turned = aboutZ(screen.field1F8C);
        pose.unitRotation = false;
        for (unsigned i = 0; i < 9; ++i) pose.rotation[i] = turned.rows[i / 3][i % 3];
        if (joint > 3) pose.translation.z = screen.field1F88;
    }

    void loadPictures() {
        constexpr uint16_t pictures[][2]{{0x571, 12}, {0x577, 1}, {0x573, 5}, {0x57C, 15}, {0x57D, 16}, {0x57B, 17}, {0x576, 0},
                                         {0x570, 13}, {0x575, 3}, {0x57A, 18}, {0x579, 19}, {0x572, 10}, {0x578, 20}, {0x574, 2}};
        for (const auto& [id, slot] : pictures) loadLocalized(id, slot);
        const auto first = Console::unpack(Console::need(console.localized, 0x572));  // 020B3ADC
        console.memory.write(0x06200000, first.data(), std::min(0x1800u, unsigned(first.size())));
        textColors();
        console.text.spacing = {2, 0, 2, 0}, console.text.ink = 2;
        sub.control &= ~0x300u, main.control &= ~0x600u;
        spriteHost = console.spriteHost();
        for (unsigned i = 0; i < slots.size(); ++i) {
            const auto& s = starts[i];
            slots[i] = s.slot;
            auto* made = spectrobes::sprites::addSprite(list, s.lower ? 0x07000400 : 0x07000000, s.x, s.y, s.picture, 0, spriteHost);
            if (!made) throw std::runtime_error("The planet screen has too many sprites.");
            text.records[s.slot] = *made;
            screen.sprites[s.slot] = {made->x, made->y, uint8_t(made->flags)};
        }
    }
    // 020B23CC
    void textColors() {
        for (unsigned kind : {0u, 2u})
            console.textPalette(kind, 0, 14), console.textPalette(kind, 2, 14), console.textPalette(kind, 1, 15);
    }
    // 020B243C: the pictures of the main part are back after a conversation
    void restore() {
        screen.field1F60 = 0;
        main.layers = {2, 0x8700, 0x8901, 0x8603}, text.panelFlags |= 6;
        constexpr uint16_t pictures[][2]{{0x573, 5}, {0x57C, 15}, {0x57D, 16}, {0x57B, 17}, {0x576, 0}, {0x577, 1}};
        for (const auto& [id, slot] : pictures) loadLocalized(id, slot);
        console.text.ink = 2;
        console.textPalette(0, 0, 14), console.textPalette(2, 0, 14);
        screen.slide = 32;
    }
    void connect() {
        talk.palettes = [this] { textColors(); };
        talk.restored = [this] { restore(); };
        labels = planet::Labels::load(console.localized);
        if (!labels) throw std::runtime_error("The names of the planets on this cartridge are damaged.");
        labels->bind(text, words, console.text);
        words.sprites = spriteHost;
        words.panel = [this](uint32_t id, bool lower, unsigned bytes) {
            console.memory.write((lower ? 0x06200000 : 0x06000000) + 1024, labels->buffer(id), bytes);
        };
        words.copy = [this](uint32_t id, unsigned to, unsigned bytes) { console.memory.write(0x06400000 + to, labels->buffer(id), bytes); };
        words.resource = [this](unsigned id, unsigned to) { loadLocalized(id, to); };
        text.bind(host);
        const auto send = [this](uint32_t to, uint32_t value) { write(to, value); };
        host.sound = [this](planet::Screen::Sound number) { console.sound(1, number); };
        host.stopSound = [this](unsigned number) { console.sounds().stopEffect(0, int(number)); };
        host.finish = [this] { if (task == Task::choose) task = Task::darken; };
        host.planFlight = [this] { screen.planFlight(world.angles); };
        host.flag = [this](unsigned id) { return save.flag(id); };
        host.drawOrbits = [this, send] { screen.drawOrbits(cameraRows(), world.angles, send); };
        host.project = [this](Vector3 at) { return world.view.project(at).pixel; };
        host.fadeModel = [this](unsigned at, unsigned alpha) { fade(*models[4 + at], alpha); };
        host.random = [this](uint16_t limit) { return uint16_t(console.random(limit)); };
        host.alignBeacon = [this] { screen.alignBeacon(world.angles); };
        host.event = [this] { return save.half(4); };
        host.materialAlpha = [](unsigned, unsigned) {};
        if (models[14]) {
            // The game has the file of these three models once
            std::vector<std::function<void(unsigned, unsigned)>> each;
            for (unsigned i = 14; i < 17; ++i) {
                auto& data = models[i]->file;
                const uint32_t block = data[16] | data[17] << 8;  // the models in the file
                if (planet::bindLandingMaterials(host, data.data() + block, data.size() - block)) each.push_back(host.materialAlpha);
            }
            host.materialAlpha = [each](unsigned material, unsigned alpha) { for (const auto& set : each) set(material, alpha); };
            for (unsigned i = 0; i < 5; ++i) host.materialAlpha(i, 0);
        }
    }
    void fade(ModelWorld::Actor& a, unsigned alpha) {
        const auto whole = a.model->whole();
        for (unsigned i = 0; i < a.model->materials.count(); ++i) {
            auto* at = a.file.data() + (whole.data - a.file.data()) + a.model->materialRecord(i) + 12;
            at[2] = uint8_t((at[2] & ~31) | alpha);
        }
    }

    // The rules write to the registers of the 3D, some of them through the port for packed commands.
    unsigned packed = 0, wanted = 0;
    std::array<uint32_t, 32> values{};
    unsigned count = 0;
    void write(uint32_t to, uint32_t value) {
        const auto op = to == 0x04000400 ? packed : (to - 0x04000400) >> 2;
        if (to == 0x04000400 && !wanted) {
            packed = value & 255, wanted = GeometryEngine::parameters(uint8_t(packed)), count = 0;
            if (!wanted) world.send(uint8_t(packed), {});
            return;
        }
        if (to != 0x04000400) wanted = wanted ? wanted : std::max(1u, GeometryEngine::parameters(uint8_t(op)));
        values[count++] = value;
        if (--wanted) return;
        world.send(uint8_t(op), values.data(), GeometryEngine::parameters(uint8_t(op)));
        count = 0;
    }
    std::array<int32_t, 12> cameraRows() const {
        std::array<int32_t, 12> rows;
        for (unsigned i = 0; i < 12; ++i) rows[i] = world.view.view[i / 3][i % 3];
        return rows;
    }

    void drawModel(unsigned at) {
        if (!models[at]) return;
        const planet::Model still{0, 0, 0, 0, {4096, 4096, 4096}, {}};
        const auto& m = at < screen.models.size() ? screen.models[at] : still;
        if (m.mode > 3) return;
        using title::Rotation;
        const auto turned = Rotation::axis(world.angles, 0, m.tilt)
                                .then(Rotation::axis(world.angles, 1, m.spin))
                                .then(Rotation::axis(world.angles, 2, m.roll));
        world.placeUnderCamera({m.scale[0], m.scale[1], m.scale[2]}, turned, {m.position.x, m.position.y, m.position.z});
        world.draw(*models[at]);
    }

    // The capture unit with 81360808: only the 3D layer, to 8000 bytes into bank C
    void capture() {
        std::vector<uint8_t> pixels(256 * 192 * 2);
        const auto control = main.control;
        main.control = (control & ~0x1E00u) | 0x100;
        if (photograph) photograph(pixels.data());
        main.control = control;
        console.memory.write(0x06208000, pixels.data(), unsigned(pixels.size()));
        captured = false;
    }

    // 020B2228, 020B20D8 and 020B212C, one after the other
    void runTask() {
        if (task == Task::brighten) {
            const bool lit = !brightness[0];  // as the frame before left it
            for (auto& v : brightness) v -= (v > 0) - (v < 0);
            if (!lit) return;
            task = Task::choose;
            if (save.flag(183) && !save.flag(184)) screen.requestStory(184);
        } else if (task == Task::choose) {  // 020B20D8
            if (screen.story != 0xFFFF) talk.begin(screen.story), screen.story = 0xFFFF;
        } else if (task == Task::darken) {
            over = std::abs(brightness[0]) >= 16;
            for (auto& b : brightness) b = std::clamp(b + (b < 0 ? -1 : 1), -16, 16);
        }
    }

    // The handlers at 020D4D48
    void update(const planet::Screen::Input& in, planet::Layers& top, planet::Layers& bottom) {
        const auto& angles = world.angles;
        auto &here = brightness[1], &other = brightness[0];
        auto& s = screen;
        const auto trail = [&](bool behind) {
            const auto frame = s.flightFrame;
            const auto progress = s.progress;
            s.drawTrail(behind, cameraRows(), angles, [this](uint32_t to, uint32_t v) { write(to, v); });
            s.flightFrame = frame, s.progress = progress;  // the handlers move on by themselves
        };
        switch (s.state) {
            case 0: s.choosePlanet(in, here, angles, host); break;
            case 1: s.enterPlanet(host); break;
            case 2: s.choosePlace(in, here, top, bottom, angles, host); break;
            case 3: s.leavePlaces(top, bottom, angles, host); break;
            case 4: s.leaveScreen(host); break;
            case 5: s.placeChosen(here, top, bottom, angles, host); break;
            case 6: s.askDeparture(in, angles, host); break;
            case 7: s.depart(here, top, bottom, angles, host); break;
            case 8: if (!s.timer) trail(true);
                s.flyOut(here, host); break;
            case 9: trail(false), s.flyOn(host); break;
            case 10: s.arrive(angles, host); break;
            case 11: s.settle(angles, host); break;
            case 12: s.land(host); break;
            case 13: s.afterLanding(host); break;
            case 14: s.runIn(angles, host); break;
            case 15: s.closeUp(angles, host); break;
            case 16: s.leaveForPlace(angles, host); break;
            case 17: s.storyStart(angles, host); break;
            case 18: s.storyRun(angles, host); break;
            case 19: s.storyArrive(angles, host); break;
            case 20: s.storyWait(); break;
            case 21: s.storyOver(host); break;
            case 22: s.storyLeave(angles, host); break;
            case 23: s.storyEnd(host); break;
            case 24: s.turnAtPlanet8(angles, host); break;
            case 25: s.watchPlanet8(host); break;
            case 26: s.afterPlanet8(host); break;
            case 27: s.glowUp(host); break;
            case 28: s.planet8Away(angles, host); break;
            case 29: s.planet8Gone(angles, host); break;
            case 30: s.toPlanet9(angles, host); break;
            case 31: s.darkenOther(other, host); break;
            case 32: s.besidePlanet9(other, host); break;
            case 33: s.flyFromPlanet9(angles, host); break;
            case 34: s.darkenForPlanet9(other, angles, host); break;
            case 35: s.besidePlanet5(other, host); break;
            case 36: s.besidePlanet5Centre(other, host); break;
            case 37: s.besidePlanet5(other, host, 42); break;
            case 38: s.flyFromPlanet5(angles, host); break;
            case 39: s.leavePlanet5(angles, host); break;
            case 40: s.flyFromCentre(angles, host); break;
            case 41: s.leaveFromCentre(angles, host); break;
            case 42: s.flyFromPlanet5(angles, host, 43); break;
            case 43: s.leavePlanet5(angles, host, 364); break;
            default: break;
        }
    }
    void finish() {
        main.control = (main.control & ~0xE00u) | (text.panelFlags & 6) << 8;
        if (talk.onShow()) {
            main.control |= 0x1F00, main.layers = {2, 0x8703, 0x0310, 0x0519};
            if (const auto at = talk.scroll())
                for (unsigned i : {2u, 3u}) main.offsets[2 * i] = (*at)[0], main.offsets[2 * i + 1] = (*at)[1];
        }
        sub.control = (sub.control & ~0x700u) | (text.mapFlags & 7) << 8;
        // a layer that is off keeps its place
        for (unsigned i : {1u, 2u}) if (!(talk.onShow() && talk.scroll() && i == 2) && main.control >> (8 + i) & 1) main.offsets[2 * i + 1] = uint16_t(screen.panelTop >> 12 & 511);
        for (unsigned i : {0u, 1u}) if (sub.control >> (8 + i) & 1) sub.offsets[2 * i + 1] = uint16_t(screen.panelBottom >> 12 & 511);
        const auto level = [](int32_t v) { return uint16_t(v < 0 ? 0x8000 | -v : v ? 0x4000 | v : 0); };
        // 020B2888: one frame of the 3D layer goes to the other screen's picture
        captured = screen.phase == 1;
        if (screen.phase == 1 || screen.phase == 2) ++screen.phase;
        main.brightness = level(brightness[0]), sub.brightness = level(brightness[1]);
        console.blank();
    }
    // 020BE0CC: back in the ship, over the planet it is at. Then 020B1E70.
    void leave() {
        save.setHalf(0x78, 0x100);
        save.setHalf(0x874, planet::placeNumbers[screen.previousRowAtShip][screen.current]);
        planet_selection::Selection s;
        s.mode = screen.focused, s.chosen = screen.chosen, s.planet = screen.target;
        spectrobes::Location location;
        location.flags = save.half(0x78), location.scene = save.half(0x7A), location.previous = save.half(0x7C);
        location.position = {int32_t(save.word(0x84)), int32_t(save.word(0x88)), int32_t(save.word(0x8C))};
        uint16_t event = save.half(4);
        struct Flags {
            Storage& save;
            bool flag(unsigned id) const { return save.flag(id); }
            void setFlag(unsigned id, bool on) {
                const auto at = 8 + id / 32 * 4, bits = save.word(at), bit = 1u << id % 32;
                save.setWord(at, on ? bits | bit : bits & ~bit);
            }
        } flags{save};
        planet_selection::leave(s, visit, location, event, flags);
        save.setHalf(4, event), save.setHalf(0x78, location.flags), save.setHalf(0x7A, location.scene), save.setHalf(0x7C, location.previous);
        save.setWord(0x84, location.position.x), save.setWord(0x88, location.position.y), save.setWord(0x8C, location.position.z);
    }
};

} // namespace app
