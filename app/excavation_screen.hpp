// The excavation in the app (Seq_Fossil, overlay 5, 020958E8 to 020A1AE0): what the scene loads and shows, on top of the
// rules in game/excavation. The find lies behind the soil. Digging changes the soil's texture itself.
#pragma once

#include <algorithm>
#include <memory>

#include "../game/excavation/cleaning_effects.hpp"
#include "../game/excavation/cleaning_pictures.hpp"
#include "../game/excavation/scene_update.hpp"
#include "../game/excavation/transition.hpp"
#include "field_save.hpp"
#include "model_world.hpp"
#include "screen.hpp"
#include "storage.hpp"

namespace app {
namespace dig = excavation;

class ExcavationScreen : public Screen {
public:
    ExcavationScreen(Console& c, Storage& s)
        : console(c), save(s), world((c.begin(5), c), 0x40000, 0x14000), sprites(0x80), host(c.spriteHost()), uploads(dig::width * dig::height) {
        random = {c.memory.half(0x02075070), c.memory.half(0x02075074)};
        c.memory.copyOut(0x02073580, arctangents.data(), unsigned(sizeof arctangents));
        world.angles.arctangent = arctangents.data();
        const auto usual = host.callback;
        host.callback = [usual](uint32_t callback, sprites::Sprite& sprite) {
            if (callback != 0x020A1AE0) return usual(callback, sprite);
            sprite.x -= 65536;  // the curtain that runs to the left without end
            if (sprite.x < -8 * 65536) sprite.x = 256 * 65536;
        };
        // 02096958
        main.control = 0x11B18, main.layers = {0x0003, 0x0401, 0x0502, 0x0600}, main.blend = 0x0544, main.blendAlpha = 0x0808;
        sub.control = 0x11F11, sub.layers = {0x1403, 0x1501, 0x1600, 0x178A}, sub.blend = 0x134C, sub.blendAlpha = 0x0C06;
        main.brightness = sub.brightness = 0x401F;
        console.placeLayers(main, sub);
        state.ui.displayControl = main.control;
        toolkit();
        files();
        transition.begin(dig::Scene::scratch);
        for (const auto& s : dig::CleaningPictures::upper(state.ui.tools, state.ui.panel.remaining)) add(true, s.x, s.y, s.look);
        for (const auto& s : dig::CleaningPictures::lower(state.activeTool, int(state.result.level), state.rock.count)) add(false, s.x, s.y, s.look);
        showFind();
        space();
        startTool();
        console.memory.writeHalf(0x02075070, random.seed), console.memory.writeHalf(0x02075074, random.mix);
        finish();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        random = {console.memory.half(0x02075070), console.memory.half(0x02075074)};
        input = in;
        touch.held = in.touching, touch.tapped = in.pressed, touch.previous = touch.at;
        if (in.touching || in.pressed) touch.at = {in.x, in.y};
        auto& i = state.ui.input;
        i.pressedA = in.newKeys & Input::a, i.pressedB = in.newKeys & Input::b, i.horizontal = in.newKeys & (Input::left | Input::right);
        i.tapped = in.pressed, i.x = uint16_t(in.x), i.y = uint16_t(in.y);
        i.released = in.released, i.releaseX = uint16_t(touch.previous.x), i.releaseY = uint16_t(touch.previous.y);
        over = false;
        state.ui.notificationPending = state.scanner.ticksUsed != 0;
        const auto before = state.ui;
        update.tick(dig::Handler(uint32_t(dig::Handler::startScratch) + state.step), [&](dig::Operation op) { return run(op); });
        follow(before);
        console.runSprites(sprites, host);
        console.memory.writeHalf(0x02075070, random.seed), console.memory.writeHalf(0x02075074, random.mix);
        finish();
        if (over) leave();
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? sub : main; }
    bool mainBelow() const override { return true; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    const dig::ScratchState& rules() const { return state; }

private:
    using Op = dig::Operation;
    using Effects = dig::CleaningEffects;
    using Shapes = Effects::Shapes;
    using Dress = std::unique_ptr<ModelWorld::Dress>;
    using Sprite = sprites::Sprite;
    // The sprites in the order of making; the tables in cleaning_pictures.hpp have them the same way.
    enum Slot : unsigned {
        dragged = 0, panelButton = 1, finishButton = 2, exitButton = 3, hands = 4, frames = 5, kit = 10,  // hands and frames take turns
        toolPicture = 19, usesLeft = 20, damageCells = 22, pressureParts = 33, notice = 49, cleaningRank = 50, percentDigits = 51,
        face = 54, clockDigits = 55, rankPicture = 61, scanPictures = 65,
    };
    struct Sounds {
        Console& console;
        void play(int handle, int number) { console.sound(unsigned(handle), unsigned(number)); }
        void stop(int handle) { console.sounds().stop(handle); }
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<Sprite> sprites;
    sprites::Host host;
    ScreenRegisters main, sub;
    std::array<int16_t, 129> arctangents{};
    Random random{};
    Input input{};
    dig::BreathDetector blowerEar, gustEar;
    dig::ToolTouch touch{};
    Sounds sounds{console};
    bool over = false;

    dig::SceneUpdate update;
    dig::ScratchState& state = update.scratch;
    dig::Transition transition;
    dig::Find find;
    bool sturdy = false, known = false;
    std::vector<uint8_t> record;  // of the fossil or the mineral, with its name

    std::vector<uint8_t> mask;
    std::vector<uint8_t> soil = std::vector<uint8_t>(dig::width * dig::height);
    std::vector<uint16_t> soilColors;
    std::vector<dig::TextureWrite> uploads;
    std::array<dig::Tool, 3> brushes{};
    std::unique_ptr<dig::Excavation> ground;
    bool liquid = false;  // tool 4 changed the haze

    std::unique_ptr<ModelWorld::Actor> findModel, light;
    Dress findDress, lightDress;
    std::array<Dress, Effects::count> pictures;
    int lightColumn = 0;
    bool findLast = false;  // the broken find came after the light

    std::array<Sprite*, 3> dialog{};
    std::array<Sprite*, 2> prompt{};
    Sprite* title = nullptr;
    std::array<std::vector<Sprite*>, 4> rows;  // what slides in with each page of the result: the title and three rows
    Sprite* levelDigit = nullptr;
    std::vector<Sprite*> findSprites;

    // -- Set-up

    // 02095A00
    void toolkit() {
        const auto code = FindCode::unpack(save.half(0x10EC));
        find = dig::Find::from(code), sturdy = code.sturdy;
        state.mineral = find.mineral;
        const unsigned row = find.mineral ? find.item - 1u : find.item - 501u, bytes = find.mineral ? 80 : 32;
        const auto data = Console::need(console.localized, find.mineral ? 0x7CE : 0x7CD, row * bytes, bytes);
        record.assign(data.data, data.data + data.size);
        find.cube = find.mineral && record[0x4C] & 4;
        known = sturdy;
        name = Console::textOf({record.data(), record.size()}, 2);
        const auto left = dig::CleaningPictures::toolkit(&save.state[0x1554]);
        state.ui.panel.hide();
        std::copy(left.begin(), left.end(), state.ui.panel.remaining.begin());
        for (unsigned i = 0; i < 3; ++i) state.ui.tools[i] = save.state[0x10F4 + i];
        state.activeTool = state.ui.tools[0];
        state.result.experience = save.half(0x10EE);
        state.result.level = uint16_t(dig::excavationLevel(state.result.experience));
        state.step = 1;
        rocks = dig::RockSlabs::randomCount(random);
        state.rock.count = uint16_t(rocks);
    }
    unsigned rocks = 0;

    // 0209E300
    void files() {
        using Slot = dig::DisplaySlot;
        for (const auto& f : dig::CleaningPictures::files()) {
            if (f.id == 0x67E)
                for (uint32_t row = 18; row < 24; ++row)
                    for (uint32_t x = 0; x < 28; ++x) console.memory.writeHalf(console.slot(unsigned(Slot::mainMap) + 1) + 64 * row + 2 * x, 0);
            console.put(Console::need(console.localized, f.id), console.slot(unsigned(f.slot)));
        }
        turn();
        if (!find.mineral) return;
        const auto data = Console::need(console.localized, dig::CleaningPictures::minerals);
        for (int i = 0; i < 6; ++i)
            console.memory.write(console.slot(unsigned(Slot::subSpriteTiles)) + 32u * dig::CleaningPictures::mineralTiles[unsigned(i)],
                                 data.data + dig::CleaningPictures::mineralPart(record[0x4C], i), 512);
    }

    // 020971A4
    void space() {
        const auto number = [&](uint32_t table) { return console.memory.word(table + 4 * ((find.item % 100u) - 1)); };
        world.display.control = 0x19;
        world.display.clearColor = 0x3F1F0C63, world.display.clearDepth = 0x7FFF;
        world.display.fogColor = 0x67F6, world.display.fogOffset = 0, world.display.edges = {};
        for (unsigned i = 0; i < 32; ++i) world.display.fog[i] = *console.memory.at(0x020AFBC4 + i, 1);
        auto& around = world.surroundings;
        around.lights = {{{{0, 0, -4096}, 0x7FFF}, {{0, -4096, 0}, 0x7FFF}, {{-4096, 0, 0}, 0x7FFF}, {{-4096, -4096, 0}, 0x7FFF}}};
        around.diffuse = 0x5294, around.ambient = 0x2108, around.specular = 0x7FFF, around.emission = 0;
        world.camera.type = SceneCamera::Type::orthographic;
        world.camera.box.top = 0x9B33, world.camera.box.bottom = -0x9CCC, world.camera.box.left = -0xCCCC, world.camera.box.right = 0xCB33;
        world.camera.box.nearZ = 0x199, world.camera.box.farZ = 0x800000;
        world.camera.eye = {0, 0, 0x400000}, world.camera.target = {}, world.camera.up = {0, 4096, 0};
        world.aim();

        findModel = world.actor(file(number(find.mineral ? 0x020B2E28 : 0x020B2C78)));
        findDress = world.textures(file(number(find.mineral ? 0x020B2F28 : 0x020B2C20)));
        world.dress(*findModel, *findDress);
        if (const auto clip = find.mineral ? number(0x020B2D28) : 0) world.play(*findModel, file(clip)), findModel->track.speed = 2048;
        const auto shape = Console::need(console.common, number(find.mineral ? 0x020B3028 : 0x020B2CD0));
        mask.assign(shape.data, shape.data + shape.size);
        mask.resize(std::max<size_t>(mask.size(), dig::textureStride * dig::height));

        const unsigned place = save.half(0x78) >> 12, other = place == 6;
        for (unsigned i = 0; i < 2; ++i) load(Effects::Texture(Effects::rock + i), console.memory.word(0x020AFB70 + 4 * (2 * other + i)));
        load(Effects::soil, console.memory.word(0x020AFB28 + 4 * other));
        for (unsigned i = 0; i < 2; ++i) load(Effects::Texture(Effects::breath + i), console.memory.word(0x020AFB30 + 4 * i));
        load(Effects::frame, 0x421);

        state.rock.build(rocks, random);
        const auto& block = pictures[Effects::soil]->set.block;
        const auto start = block.word(0x14);
        soilColors.resize(dig::textureStride * dig::height);
        for (unsigned i = 0; i < soilColors.size(); ++i) soilColors[i] = block.half(start + 2 * i);
        for (unsigned i = 0; i < 3; ++i)
            brushes[i] = {console.memory.at(0x020B0084 + 225 * i, 225), console.memory.half(0x020AFB20 + 2 * i), console.memory.half(0x020AFB18 + 2 * i)};
        ground = std::make_unique<dig::Excavation>(dig::Excavation{
            {mask.data(), soil.data(), soilColors.data(), pictures[Effects::soil]->set.texels.start >> 3, place}, {uploads.data(), 0}, world.angles});
        dig::initialize(mask.data(), soil.data(), [&](unsigned at) { ground->uploads.entries[ground->uploads.count++] = dig::clearPixel(ground->field.handle, at); });
        dig::initialize(ground->debris, random);
    }
    // Some are packed (0201DB2C), others are as they are (0201E184) and begin with the letter of their format.
    std::vector<uint8_t> file(unsigned number) const {
        const auto data = Console::need(console.common, number);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    void load(Effects::Texture t, unsigned number) { pictures[t] = world.textures(file(number)); }
    void unload(Effects::Texture t) {
        if (pictures[t]) world.release(*pictures[t]), pictures[t].reset();
    }
    // 02097124 and the second half of 020A09C8; 020A0A28 for the way back
    void startTool() {
        switch (state.activeTool) {
            case 4: load(Effects::sparks, 0x42B), load(Effects::haze, 0x428); break;
            case 5: load(Effects::charge, 0x432), load(Effects::sparks, 0x42B); break;
            case 6: load(Effects::ray, 0x42F); break;
            case 7: load(Effects::rings, 0x431); break;
            case 8: load(Effects::blast, 0x42D); break;
        }
    }
    void stopTool() {
        switch (state.activeTool) {
            case 4: unload(Effects::haze), unload(Effects::sparks); break;
            case 5: unload(Effects::charge), unload(Effects::sparks); break;
            case 6: unload(Effects::ray); break;
            case 7: unload(Effects::rings); break;
            case 8: unload(Effects::blast); break;
        }
    }
    // 02096F78
    void breakFind() {
        findLast = true;
        findModel->animation = {}, findModel->track = {};
        world.release(*findDress);
        const auto data = file(find.mineral ? 0x41F : 0x420);
        findDress = world.textures(data), findModel = world.actor(data);
        world.dress(*findModel, *findDress);
    }
    // 02097910: the light that tool 3 moves over the field
    void startLight() {
        const auto data = file(0x41E);
        findLast = false;
        lightDress = world.textures(data), light = world.actor(data);
        world.dress(*light, *lightDress);
        world.play(*light, file(0x41C), false), light->track.speed = 2416;
        lightClip = file(0x41D);
        const Bytes clip{lightClip.data(), lightClip.size()};
        switch (clip.word(0)) {
            case 0x30414D42: light->animation.colors = MaterialClip::open(clip, 0); break;
            case 0x30415442: light->animation.textures = TextureClip::open(clip, 0); break;
            case 0x30505442: light->animation.patterns = PatternClip::open(clip, 0); break;
            case 0x30415642: light->animation.visibility = VisibilityClip::open(clip, 0); break;
            case 0x30414342: light->animation.joints = JointClip::open(clip, 0); break;
        }
        const auto whole = light->model->whole();
        const auto joint = NameTable{whole.slice(64, whole.size - 64)}.find("LightMeshLoc");
        // 02098268: the column under the middle of the light
        light->animation.adjust = [this, joint](unsigned index, JointPose& pose, const std::array<int32_t, 12>& parent) {
            if (!joint || index != *joint) return;
            int64_t x = int64_t(parent[9]) << 12;
            const auto& t = pose.translation;
            if (!pose.zeroTranslation) x += int64_t(t.x) * parent[0] + int64_t(t.y) * parent[3] + int64_t(t.z) * parent[6];
            lightColumn = world.view.project({int32_t(x >> 12), 0, 0}).pixel.x;
        };
    }
    std::vector<uint8_t> lightClip;

    // -- Sprites

    // 0201D068. Language 0 has no pictures for some words: their place in the list goes to the next sprite.
    Sprite* add(bool onMain, int x, int y, uint32_t look) {
        if (!look) return sprites::freeSprite(sprites);
        return sprites::addSprite(sprites, onMain ? 0x07000000 : 0x07000400, x, int16_t(y), look, 0, host);
    }
    void show(Sprite& s, uint32_t script) { s.script = script, s.wait = 1; }
    void show(unsigned slot, uint32_t script) { show(sprites[slot], script); }
    void showFrom(unsigned slot, uint32_t table, unsigned index) { show(slot, console.memory.word(table + 4 * index)); }
    static void hide(Sprite*& s) {
        if (s) s->flags |= 2;
        s = nullptr;
    }

    // 020A0E00
    void showUses() {
        const dig::RemainingUses left(state.ui.panel.remaining[state.activeTool]);
        if (left.unlimited) {
            show(usesLeft, 0x020B0E04), sprites[usesLeft + 1].x = -64 * 65536;
            return;
        }
        showFrom(usesLeft, 0x020BB514, unsigned(left.tens)), sprites[usesLeft].x = 56 * 65536;
        showFrom(usesLeft + 1, 0x020BB514, unsigned(left.ones)), sprites[usesLeft + 1].x = 64 * 65536;
    }
    // 020A0C60 and 020A0C00
    void showFrames() {
        for (unsigned i = 0; i < 3; ++i) show(frames + 2 * i, 0x020B1604);
        for (unsigned i = 0; i < 3; ++i)
            if (state.ui.tools[i] == state.activeTool) return show(frames + 2 * i, 0x020B249C);
    }
    // 020A0CA4
    void showTools() {
        for (unsigned i = 0; i < 3; ++i) showFrom(hands + 2 * i, 0x020BB3F4, state.ui.tools[i]);
        for (unsigned i = 0; i < 9; ++i)
            if (state.ui.panel.remaining[i]) showFrom(kit + i, 0x020BB460, i);
    }
    // 020A0D4C
    void showName() {
        const uint32_t names = console.memory.word(0x020BB364 + 4 * language()), text = console.memory.word(names + 4 * state.activeTool);
        const auto tiles = shortText(Console::line([&](unsigned i) { return console.memory.half(text + 2 * i); }));
        console.send(tiles.data(), spriteTiles(0x020B0994), 256);
    }
    // 0209E11C: the name of the find, up to 11 letters
    void showFind() {
        auto text = name;
        if (text.size() > 11) text.resize(11), text.push_back(0xFFFF);
        const auto tiles = shortText(text);
        console.put({tiles.data(), tiles.size()}, spriteTiles(0x020B0984));
    }
    std::array<uint8_t, 256> shortText(const std::vector<uint16_t>& text) {
        std::array<uint8_t, 256> tiles{};
        console.text.draw({tiles.data(), 8, 1, 256, 256}, text.data(), 1, 0, 0);
        return tiles;
    }
    // Where the picture of a sprite on the lower screen has its tiles
    uint32_t spriteTiles(uint32_t picture) const { return console.slot(unsigned(dig::DisplaySlot::subSpriteTiles)) + 32 * (console.memory.half(picture + 6) & 0x3FF); }
    unsigned language() const {
        const auto l = save.word(0x1C60);
        return l < dig::CleaningPictures::languages.size() ? dig::CleaningPictures::languages[l] : 0;
    }
    // 020A0970, 020A124C, 020A10F4 and 020A0F40
    void gauges() {
        const auto worried = pressureSegment;
        const bool could = state.cleaning.canFinish;
        state.updateGauges(sturdy, state.result.level, random, sounds);
        const auto parts = state.pressure.segments();
        for (unsigned i = 0; i < 9; ++i) showFrom(pressureParts + i, i < 3 ? 0x020BB078 : i < 6 ? 0x020BB270 : 0x020BB290, unsigned(parts[i]));
        pressureSegment = state.pressure.segment();
        if (worried != pressureSegment) showFrom(face, 0x020BAF6C, state.pressure.face());
        const auto missing = state.damage.cells();
        for (unsigned i = 0; i < 10; ++i) {
            auto& cell = sprites[damageCells + i];
            cell.x = missing[i] == 8 ? -64 * 65536 : int(148 + 8 * i) * 65536;
            if (!missing[i]) show(cell, 0x020B0DF4);
            else if (missing[i] < 8) show(cell, console.memory.word(0x020BB250 + 4 * unsigned(missing[i])));
        }
        if (!could && state.cleaning.canFinish) show(finishButton, 0x020B20E4), add(false, 128, 128, 0x020BABC0);
        const auto digits = state.cleaning.digits();
        for (unsigned i = 0; i < 3; ++i) showFrom(percentDigits + i, 0x020BB53C, unsigned(digits[i]));
        showFrom(cleaningRank, 0x020BAF4C, state.cleaning.rank());
        if (state.step == 2) showUses();
    }
    unsigned pressureSegment = 0;
    // 020A1738: the name plate of what the scan found
    void showNotice() {
        show(notice, 0x020B0F84);
        const auto slot = [&](dig::DisplaySlot s) { return console.slot(unsigned(s)); };
        const unsigned row = find.mineral ? console.memory.half(0x0206EF74 + 2 * find.item) : 0;
        console.put(Console::need(console.common, find.mineral ? 0x7A3 : 0x7A2, 32 * row, 32), slot(dig::DisplaySlot::subSpriteColors) + 32 * 7);
        console.put(Console::need(console.common, find.mineral ? 0x79D : 0x79C, 512 * (find.item - (find.mineral ? 1u : 501u)), 512),
                    slot(dig::DisplaySlot::subSpriteTiles) + 32 * (console.memory.half(0x020B05AC + 6) & 0x3FF));
        add(false, 136, 16, 0x020BAE78);
    }
    // 020A185C
    void turn() {
        const auto t = dig::BackgroundTransform::rotate(state.ui.angle, world.angles);
        sub.turns[1] = {t.xx, t.xy, t.yx, t.yy, t.x, t.y};
    }

    // 0209F384 and 0209F478, whose three sprites come one by one
    void openDialog(unsigned part) {
        const bool finish = state.step == 5;
        if (part == 0) dialog[0] = add(true, 112, 64, finish ? 0x020BAAC4 : 0x020BA95C), choice = 0;
        if (part == 1) dialog[1] = add(true, 78, 128, 0x020BAA34);
        if (part == 2) dialog[2] = add(true, 150, 128, 0x020BA9E0), show(finish ? finishButton : exitButton, finish ? 0x020B11D4 : 0x020B15E4);
    }
    unsigned choice = 0;
    // 0209F170, 0209F218, 0209F2C0 and 0209FA70: the headline and the text below it
    void announce(uint32_t look, bool failed) {
        title = add(true, 400, 32, look), rows[0] = {title};
        if (failed) show(finishButton, 0x020B15D4);
        console.send(Console::need(console.localized, 0x67D).data, console.slot(unsigned(dig::DisplaySlot::mainMap) + 1), 2048);
        console.textPalette(0, 0, 6);
        console.text.ink = 8;
        console.text.names[0] = name.data();
        const uint32_t message = console.memory.word((failed ? 0x020B0854 : 0x020B0860) + 4 * (find.mineral ? 1u + find.cube : 0u));
        std::vector<uint8_t> tiles(6144);
        console.text.draw({tiles.data(), 32, 6, 192, 48}, console.message(message).data(), 0, 0, 12);
        console.send(tiles.data(), console.slot(unsigned(dig::DisplaySlot::mainTiles) + 1) + 2048, 5888);
    }
    std::vector<uint16_t> name;

    // 0209ED28
    void findResult() {
        findSprites.clear();
        for (const auto& s : dig::CleaningPictures::result(int(save.word(0x1C60)), find.fossil.quality, find.fossil.hasPart)) findSprites.push_back(add(true, s.x, s.y, s.look));
        const auto& s = findSprites;  // three words, three digits with their sign, the last word, three lines
        rows[1] = {s[8], s[0]}, rows[2] = {s[9], s[1], s[3], s[4], s[5], s[6]}, rows[3] = {s[10], s[2], s[7]};
    }
    // 0209E768
    void summary() {
        constexpr std::array<std::array<uint32_t, 3>, 6> words{{{0, 0, 0}, {0x020BADA0, 0x020BA7AC, 0x020BADAC}, {0x020BAB60, 0x020BA7F4, 0x020BA800},
            {0x020BAC8C, 0x020BAC80, 0x020BAC98}, {0x020BAADC, 0x020BA944, 0x020BA98C}, {0x020BAE54, 0x020BAE0C, 0x020BA980}}};
        const auto& w = words[std::min<uint32_t>(save.word(0x1C60), 5)];
        const auto earned = add(true, 316, 56, w[0]), total = add(true, 316, 80, w[1]), level = add(true, 352, 104, w[2]);
        rows[1] = {earned}, rows[2] = {total}, rows[3] = {level};
        const dig::NumberRow first{uint16_t(state.rating().experience())};
        const auto number = [&](const dig::NumberRow& n, int y, std::vector<Sprite*>& row) {
            for (unsigned i = 0; i < 5; ++i) row.push_back(add(true, n.positions[i], y, console.memory.word(0x020BB5B4 + 4 * n.digits[i])));
        };
        number(first, 56, rows[1]);
        rows[1].push_back(add(true, first.plusSign, 56, 0x020BAAB8));
        save.setHalf(0x10EE, state.result.experience);
        number(dig::NumberRow{state.result.experience}, 80, rows[2]);
        levelDigit = add(true, 440, 104, console.memory.word(0x020BB220 + 4 * state.result.level));
        rows[3].push_back(levelDigit);
        rows[1].push_back(add(true, 316, 64, 0x020BA854)), rows[2].push_back(add(true, 316, 88, 0x020BA854)), rows[3].push_back(add(true, 348, 112, 0x020BA860));
    }
    void slide(const std::array<int, 4>& from) {
        for (unsigned i = 0; i < 4; ++i)
            for (auto* s : rows[i]) s->x -= (state.result.slid[i] - from[i]) * 65536;
    }
    std::array<int, 4> slid{};

    // -- One frame

    int run(Op op) {
        switch (op) {
            case Op::beginFrame: slid = state.result.slid; break;
            case Op::tickTasks:
                transition.tick(main.brightness, sub.brightness);
                state.ui.ready = transition.ready;
                break;
            case Op::popTask: transition.finish(); break;
            case Op::atRoot: return transition.tasks.atRoot();
            case Op::returnToCaller: over = true; break;
            case Op::introDone: return state.rock.cleared();
            case Op::enterDigging:  // 0209D9C0
                sprites[toolPicture].x = 16 * 65536, sprites[usesLeft].x = 56 * 65536;
                add(false, 56, 168, 0x020BAE60);
                showName();
                show(frames, 0x020B249C), show(scanPictures, 0x020B1084), show(scanPictures + 1, 0x020B10A4);
                break;
            case Op::readTool: case Op::readTool7: {
                std::array<uint8_t, 64> samples;
                samples.fill(input.blowing ? 255 : 0);
                const bool blower = op == Op::readTool7;
                return (blower ? blowerEar : gustEar).update(samples, blower ? dig::BreathDetector::blowerLevel : dig::BreathDetector::gustLevel);
            }
            case Op::updateHud:
                gauges();
                break;
            case Op::drawClock: {
                const auto digits = state.ui.clock.digits();
                for (unsigned i = 0; i < 6; ++i) showFrom(clockDigits + i, 0x020BB564, unsigned(digits[i]));
                break;
            }
            case Op::showNotification: showNotice(); break;
            case Op::rotateBackground: turn(); break;
            case Op::updateSprites: updateSprites(); break;
            case Op::drawIntro: drawIntro(); break;
            case Op::drawDigging: drawDigging(); break;
            case Op::drawOverlay: drawOverlay(); break;
            case Op::stage8: gauges(), updateSprites(); break;
            case Op::stopTool: stopTool(); break;
            case Op::startTool: startTool(); break;
            case Op::showRemaining: showFrames(), showFrom(toolPicture, 0x020BB3AC, state.activeTool), showUses(), showName(); break;
            case Op::refreshTools: {
                showTools();
                const int button = state.step == 3 ? state.ui.panel.cursor : state.ui.input.toolbarButton();
                if (button >= 1 && button <= 3) showFrom(hands + 2 * unsigned(button - 1), 0x020BB4CC, state.activeTool);
                if (button >= 6) showFrom(kit + unsigned(button - 6), 0x020BB4CC, state.activeTool);
                break;
            }
            case Op::startDrag: showFrom(dragged, 0x020BB484, state.activeTool); break;
            case Op::createDialog: openDialog(0); break;
            case Op::createLeft: openDialog(1); break;
            case Op::createRight: openDialog(2); break;
            case Op::announcePerfect: announce(0x020BAA4C, false), closing(45); break;
            case Op::announceSuccess: announce(0x020BA920, false), closing(45); break;
            case Op::announceFailure: announce(0x020BAA40, true), closing(46); break;
            case Op::updateResult: breakFind(); break;
            case Op::prepareStage6: find.fossil.grade(state.damage.damage, state.lastTool, state.activeTool); break;
            case Op::setupStage6: findResult(); break;
            case Op::setupStage7:
                for (auto*& s : findSprites) hide(s);
                findSprites.clear(), summary();
                break;
            case Op::levelUp: {  // the picture of the rank below, the digit, and a word over it
                constexpr std::array<uint32_t, 6> words{0, 0x020BADC4, 0x020BA7D0, 0x020BACBC, 0x020BAAE8, 0x020BA77C};
                showFrom(rankPicture, 0x020BB208, state.result.level);
                if (levelDigit) show(*levelDigit, console.memory.word(0x020BB238 + 4 * state.result.level));
                add(true, 196, 110, words[std::min<uint32_t>(save.word(0x1C60), 5)]);
                break;
            }
            case Op::storeFind: {  // 0209F808
                auto all = field_save::read(save);
                dig::storeFind(all, find, state.damage.damage);
                field_save::write(save, all);
                break;
            }
            case Op::slideSound: console.sound(1, 131); break;
            case Op::confirmSound: console.sound(1, 2); break;
            case Op::moveSound: console.sound(1, 1); break;
            case Op::stopSound1: sounds.stop(1); break;
            case Op::stopSound3: sounds.stop(3); break;
            case Op::stopSound4: sounds.stop(4); break;
            default: break;  // what the console's own routines do
        }
        return 0;
    }
    void closing(int song) {
        for (int handle = 1; handle < 5; ++handle) sounds.stop(handle);
        console.sound(0, unsigned(song));
    }
    // 020A0188, after the rows of the result moved
    void updateSprites() {
        slide(slid), slid = state.result.slid;
        auto& s = state.scanner;
        const bool shown = s.promptVisible;
        s.updatePrompt();
        if (s.promptVisible && !shown) prompt = {add(false, 224, 32, 0x020BAC2C), add(true, 24, 178, 0x020BA9B0)};
        if (!s.promptVisible && shown) hide(prompt[0]), hide(prompt[1]);
    }
    // What the rules changed without saying so
    void follow(const dig::FieldUI& before) {
        auto& panel = state.ui.panel;
        for (unsigned i = 0; i < 3; ++i)
            if (before.tools[i] != state.ui.tools[i]) showFrom(hands + 2 * i, 0x020BB3F4, state.ui.tools[i]), showFrames();
        for (unsigned i = 0; i < 9; ++i) sprites[kit + i].x = panel.positions[i];
        using Phase = dig::ToolPanel::Phase;
        if (before.panel.phase == Phase::dragging || (before.panel.phase != Phase::hidden && state.step == 4))
            sprites[dragged].x = panel.dragX * 65536, sprites[dragged].y = panel.dragY * 65536;
        if (before.panel.phase == Phase::hidden && panel.phase == Phase::opening) show(panelButton, 0x020B11B4);
        if (before.panel.phase != Phase::hidden && panel.phase == Phase::hidden) show(panelButton, 0x020B11A4);
        main.control = state.ui.displayControl;
        if (!dialog[0]) return;
        if (state.ui.dialog.choice != choice) {
            choice = state.ui.dialog.choice;
            show(*dialog[1], console.memory.word(0x020BA6FC + 4 * choice)), show(*dialog[2], console.memory.word(0x020BA6EC + 4 * choice));
        }
        if (!(state.ui.dialog.spriteFlags[0] & 2)) return;
        if (choice == 0) show(asked == 5 ? finishButton : exitButton, asked == 5 ? 0x020B20E4 : 0x020B11C4);
        for (auto*& s : dialog) hide(s);
    }
    uint32_t asked = 0;

    // -- The 3D layer

    void beginSpace(bool scene = true) {
        ground->uploads.count = 0, liquid = false;
        if (scene) clearSpace();
    }
    void clearSpace() { world.clear(), world.clearMatrices(), world.aim(), world.placeOrigin(); }
    void drawModels() {
        const bool second = findLast;  // the model that came last is drawn first
        findModel->advance();
        if (light) light->advance();
        for (auto* model : {second ? findModel.get() : light.get(), second ? light.get() : findModel.get()})
            if (model) world.placeUnderCamera({4096, 4096, 4096}, ModelWorld::unit, {}), world.draw(*model);
        world.placeOrigin();
    }
    void image(Effects::Texture t) {
        constexpr std::array<uint32_t, Effects::count> looks{0x0ED00000, 0x0ED00000, 0, 0, 0, 0, 0, 0, 0x1ED00000, 0x26500000, 0x2AD00000, 0x2E400000,
                                                             0x26400000, 0x26400000, 0x2DB30000, 0x2DB30000, 0x2E400000, 0x2D230000};
        const auto& set = pictures[t]->set;
        world.send(0x2B, {(set.colors.start >> 3 & 0xFFFF) >> (t == Effects::haze ? 0 : 1)});
        world.send(0x2A, {looks[t] | (set.texels.start >> 3 & 0xFFFF)});
    }
    void rotation(unsigned axis, uint16_t angle) {
        const uint32_t s = uint32_t(int32_t(world.angles.sinCos[(angle >> 4) * 2])), c = uint32_t(int32_t(world.angles.sinCos[(angle >> 4) * 2 + 1])), n = 0u - s;
        if (axis == 0) world.send(0x1A, {4096, 0, 0, 0, c, s, 0, n, c});
        if (axis == 1) world.send(0x1A, {c, 0, n, 0, 4096, 0, s, 0, c});
        if (axis == 2) world.send(0x1A, {c, s, 0, n, c, 0, 0, 0, 4096});
    }
    void view() {
        world.send(0x15, {});
        uint32_t values[12];
        for (unsigned i = 0; i < 12; ++i) values[i] = uint32_t(world.view.view[i / 3][i % 3]);
        world.send(0x17, values, 12);
    }
    void move(const Effects::Shape& s, bool sized = true) {
        world.send(0x1C, {uint32_t(s.at.x), uint32_t(s.at.y), uint32_t(s.at.z)});
        rotation(2, s.turn.z), rotation(1, s.turn.y), rotation(0, s.turn.x);
        if (sized) world.send(0x1B, {uint32_t(s.scale.x), uint32_t(s.scale.y), uint32_t(s.scale.z)});
    }
    void corners(const Effects::Shape& s) {
        world.send(0x40, {s.corners.size() == 3 ? 0u : 1u});
        for (const auto& c : s.corners)
            world.send(0x22, {uint16_t(c.u) | uint32_t(uint16_t(c.v)) << 16}), world.send(0x23, {uint16_t(c.x) | uint32_t(uint16_t(c.y)) << 16, uint16_t(c.z)});
    }
    void single(const Effects::Shape& s, bool early = false) {
        image(s.texture);
        if (early) world.send(0x29, {s.attributes});
        world.send(0x11, {}), view(), move(s);
        if (!early) world.send(0x29, {s.attributes});
        corners(s), world.send(0x41, {}), world.send(0x12, {1});
    }
    // Many with one texture. `each`: they have attributes of their own.
    void many(const Shapes& all, bool each) {
        for (const auto& s : all) {
            world.send(0x11, {}), view(), move(s, !s.corners.empty());
            if (s.corners.empty()) continue;
            if (each) world.send(0x29, {s.attributes});
            corners(s), world.send(0x41, {}), world.send(0x12, {1});
        }
    }
    void drawRocks() {
        for (unsigned i = 0; i < state.rock.slabs.size(); ++i) {
            const auto shapes = Effects::layer(state.rock, i);
            if (shapes.empty()) continue;
            image(shapes[0].texture);
            world.send(0x11, {}), world.send(0x29, {shapes[0].attributes});
            many(shapes, false);
            world.send(0x12, {1});
        }
    }
    void drawSoil(unsigned opacity) {
        if (state.tools.charge.rockVisible) single(Effects::ground(32768, int(opacity)));
    }
    void drawCrumbs() {
        image(Effects::soil);
        for (uint32_t at : {0xC800E60u, 0xCC00E60u, 0xCC00EA0u, 0xC800EA0u}) world.send(0x22, {at});  // the last one stays for all
        world.send(0x11, {});
        const auto crumbs = Effects::crumbs(ground->debris);
        auto next = crumbs.begin();
        for (unsigned i = 0; i < ground->debris.size(); ++i) {
            world.send(0x29, {0x1F00C1 | (i & 31) << 24});
            if (ground->debris[i].phase == dig::Phase::free) continue;
            world.send(0x11, {}), view(), move(*next), world.send(0x40, {0});
            for (const auto& c : next->corners) world.send(0x23, {uint16_t(c.x) | uint32_t(uint16_t(c.y)) << 16, uint16_t(c.z)});
            world.send(0x41, {}), world.send(0x12, {1}), ++next;
        }
        world.send(0x12, {1});
    }

    // 02096EB4
    void drawIntro() {
        beginSpace(false);
        dig::DigSite site = digSite();
        if (state.ui.panel.phase == dig::ToolPanel::Phase::hidden && state.step != 4 && state.ui.ready) state.breakRock(touch, site, sounds);
        clearSpace();
        drawRocks(), drawSoil(31), drawModels();
        world.send(0x50, {1});
    }
    // 02096B34
    void drawOverlay() {
        beginSpace();
        drawModels(), world.placeOrigin();
        drawRocks();
        state.scanner.update(false, sounds);
        drawSoil(31);
        if (!state.resultActive) drawCrumbs();
        single(Effects::border());
        world.send(0x50, {1});
    }
    dig::DigSite digSite() {
        dig::DigSite site{*ground, random, world.view, brushes, state.pressure, state.damage, state.cleaning, state.ui.panel.remaining[8]};
        site.sturdy = sturdy, site.blowing = state.breath != 0;
        site.sweepColumn = int16_t(lightColumn), site.sweepDone = light && light->track.finished;
        return site;
    }
    // 02096C24
    void drawDigging() {
        beginSpace();
        const auto step = state.step;
        drawModels(), world.placeOrigin();
        if (step == 2) useTool();
        const bool scanning = (input.keys & (Input::l | Input::r)) && state.ui.panel.phase == dig::ToolPanel::Phase::hidden && (step == 1 || step == 2);
        const auto fade = state.scanner.fade;
        const auto looked = state.scanner.ticksUsed;
        const auto opacity = state.scanner.update(scanning, sounds);
        if (scanning && !fade) show(scanPictures, 0x020B1B1C), show(scanPictures + 1, 0x020B1B34);
        if (!scanning && fade) show(scanPictures, 0x020B1084), show(scanPictures + 1, 0x020B10A4);
        drawSoil(opacity);
        if (scanning) single(Effects::breathing(fade, looked));
        const auto tool = state.activeTool;
        if (!state.resultActive) {
            if (state.breath && tool != 7) dig::gust(ground->debris);
            ground->updateDebris(world.view);
            drawCrumbs();
            if (tool == 4) single(Effects::mist());
            if (tool == 6 && state.tools.vacuum.heldTicks) {
                const auto& v = state.tools.vacuum;
                single(Effects::beam(v.heldTicks, {v.center.x, v.center.y}, v.angle), true);
            }
        }
        if (tool == 4) {
            auto& pool = state.tools.bubbles.pool;
            std::array<Effects::Spark, 20> sparks;
            for (unsigned i = 0; i < 20; ++i) sparks[i] = {pool[i].frame, pool[i].x, pool[i].y};
            world.send(0x11, {}), image(Effects::sparks);
            many(Effects::sparkle(sparks), true);
            world.send(0x12, {1});
            for (unsigned i = 0; i < 20; ++i) pool[i].frame = sparks[i].age;
        }
        if (tool == 7) {
            world.send(0x11, {}), image(Effects::rings), world.send(0x29, {0x211F00C1});
            many(Effects::waves(state.tools.blower.radius), false);
            world.send(0x12, {1});
        }
        if (tool == 8 && state.tools.repair.shine) single(Effects::explosion(state.tools.repair.shine), true);
        single(Effects::border());
        world.send(0x50, {1});
    }
    // 02097FD8 with what the tools draw and load themselves
    void useTool() {
        const auto tool = state.activeTool;
        const auto charge = state.tools.charge;
        const auto sweep = state.tools.sweeper.phase;
        using Phase = dig::Charge::Phase;
        auto site = digSite();
        if (tool == 5 && (charge.phase == Phase::spinning || charge.phase == Phase::whitening)) {
            const auto shapes = Effects::charging(charge.ticks, charge.angle);
            image(Effects::charge);
            world.send(0x29, {shapes[0].attributes}), world.send(0x11, {}), view(), world.send(0x11, {});
            move(shapes[0]), corners(shapes[0]), world.send(0x12, {1});
            move(shapes[1]), corners(shapes[1]), world.send(0x41, {}), world.send(0x12, {1});
        }
        if (tool == 5 && (charge.phase == Phase::clearing || charge.phase == Phase::settling)) {
            world.send(0x11, {}), image(Effects::sparks);
            many(Effects::pieces(charge.fragments), true);
            world.send(0x12, {1});
        }
        const auto result = state.dig(touch, site, sounds);
        if (tool == 4) liquid = true;
        if (tool == 3) {
            const auto now = state.tools.sweeper.phase;
            if (sweep == dig::Sweeper::Phase::waiting && now != sweep) main.brightness = uint16_t(0x4000 | (main.brightness & 31)), startLight();
            if (sweep == dig::Sweeper::Phase::sweeping && now != sweep) world.release(*lightDress), lightDress.reset(), light.reset();
        }
        if (tool == 5 && charge.phase != Phase::waiting && charge.phase != Phase::finished && state.tools.charge.phase >= Phase::whitening)
            main.brightness = uint16_t(0x4000 | state.tools.charge.brightness);
        if (result.findBroke) breakFind();
    }

    void finish() {
        auto& memory = console.memory;  // 02096A88
        for (unsigned i = 0; i < ground->uploads.count; ++i)
            if (uploads[i].offset < 0x20000)  // the light of tool 3 begins left of the field
                memory.writeHalf(Memory::textureBase + uploads[i].offset, uploads[i].color);
        if (ground->uploads.count) ++memory.textureChanges;
        if (liquid && pictures[Effects::haze]) {
            std::vector<uint8_t> drops(dig::textureStride * dig::height / 4);
            for (unsigned y = 0; y < dig::height; ++y)
                for (unsigned x = 0; x < dig::width; ++x)
                    drops[(y * dig::textureStride + x) / 4] |= uint8_t(state.tools.solvent.drops[y * dig::width + x] << 2 * (x & 3));
            memory.uploadTexture(pictures[Effects::haze]->set.texels.start, drops.data(), uint32_t(drops.size()));
        }
        ground->uploads.count = 0;
        asked = state.step;
        console.blank();
    }
    // 020964B8
    void leave() {
        save.state[0x1554 + 15] = uint8_t(state.ui.panel.remaining[8]);
        for (unsigned i = 0; i < 3; ++i) save.state[0x10F4 + i] = uint8_t(state.ui.tools[i]);
    }
};

} // namespace app
