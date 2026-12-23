// The list of cubes in the ship's lab (Seq_CubeList, overlay 6, 020BCA4C and 020BCE8C). What happens is in
// game/lab/cube_list.hpp, the pictures and the files of the models are in game/lab/cube_pictures.hpp.
#pragma once

#include "../graphics/brightness.hpp"
#include "cube_list.hpp"
#include "cube_pictures.hpp"
#include "../map/field_save.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"

namespace app {

class CubeScreen : public Screen {
public:
    CubeScreen(Console& c, Storage& s) : console(c), save(s), world((c.begin(6), c), 0x20000, 0x8000), sprites(64), host(c.spriteHost()) {
        for (unsigned i = 0; i < flags.size(); ++i) found |= uint32_t(save.flag(flags[i])) << i;  // 020C0F30
        list.emplace(found, save.word(unreadAt));
        // 020BCD60
        above.control = 0x10F18, above.layers = {2, 0x2013, 0x2412, 0x2810};
        below.control = 0x11710, below.layers = {0x2010, 0x2412, 0x2813, 0x2C11};
        above.blend = 0x1F44, above.blendAlpha = 0x1000;
        above.brightness = below.brightness = 0x401F;
        c.placeLayers(above, below);
        for (unsigned slot : {2u, 0u}) c.memory.copy(0x020DAAFC, c.slot(slot), 2);
        world.display.control = 0x19, world.display.clearColor = 0x2100 | 63u << 24;
        c.sound(0, 2);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        const bool browsing = list->current() == CubeList::State::browsing;
        const auto was = list->current();
        const bool titled = list->titleReady();
        list->update({in.x, in.y, in.touching, bool(in.newKeys & Input::b)}, *this);
        above.brightness = below.brightness = uint16_t(0x4000 | list->whiteness());
        const bool first = !started;
        if (first) loadPictures(), loadSprites(), loadStand(), started = true;
        const bool over = list->current() == CubeList::State::closed;
        if (list->titleReady() && !titled) {  // 020C00F0
            above.layers[1] = uint16_t((above.layers[1] & 0xFFFC) | 1), above.layers[2] = uint16_t((above.layers[2] & 0xFFFC) | 3);
            stream(0x56F, 15), stream(0x571, 17);
        }
        if (was != CubeList::State::reading && list->current() == CubeList::State::reading) stream(0x570, 15), stream(0x572, 17);
        if (was == CubeList::State::reading && list->current() != CubeList::State::reading) save.setWord(unreadAt, save.word(unreadAt) & ~(1u << list->cube()));
        above.blendAlpha = uint16_t((16 - list->textStrength()) << 8 | list->textStrength());

        if (!first) placeSprites(in, browsing);
        placeMarks();
        const auto scrolled = uint16_t(218 + list->scrolled());
        below.offsets[3] = scrolled, below.offsets[5] = uint16_t(scrolled < 256 ? scrolled + 48 : scrolled);
        if (list->models().ringLoads != loads) loadRing();
        drawModels(!over);
        console.runSprites(sprites, host);
        world.clear(), world.clearMatrices();
        world.send(0x50, {1});
        console.blank();
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? below : above; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }

    // --- What the list asks for
    void sound(int number) { console.sound(1, unsigned(number)); }
    int pick(int cube) {  // 020BDA90 and 020231E4
        wanted = cube;
        const uint16_t item = Pictures::item(cube);
        const bool mineral = cube < Pictures::minerals;
        row = mineral ? Console::need(console.localized, 0x7CE, 80 * (item - 1u), 80) : Console::need(console.localized, 0x7CB, 80 * (item - 1u), 80);
        about = Console::need(console.localized, 0x7C3, 68 * uint32_t(cube), 68);
        // Its picture, and its name in the bubble
        auto& memory = console.memory;
        const unsigned kind = memory.half((mineral ? 0x0206EF74 : 0x0206F080) + 2 * item);
        console.put(Console::need(console.common, mineral ? 0x7A3 : 0x7A0, 32 * kind, 32), console.slot(3) + 32 * 15);
        const unsigned picture = mineral ? item - 1u : memory.half(0x0206F11C + 2 * item);
        console.put(Console::need(console.common, mineral ? 0x79D : 0x79A, 512 * picture, 512), console.slot(13) + 32 * (memory.half(0x020D4216) & 0x3FF));
        std::array<uint8_t, 256> tiles{};
        console.text.ink = 2;
        const auto name = Console::textOf(row, 2);
        console.text.draw({tiles.data(), 8, 1, 64, 8}, name.data(), 2, 0, 0);
        console.send(tiles.data(), console.slot(13) + 32 * (memory.half(0x020D4312) & 0x3FF), 256);
        return about.half(62);
    }
    void showTitle(int) {  // 020C03A4
        clearLines();
        write(0, Console::textOf(row, 24)), write(1, Console::textOf(about));
    }
    void showPage(int, int line) {  // 020C0240
        const auto text = Console::textOf(Console::need(console.localized, 0x7C4, about.half(64), about.half(66)));
        const unsigned start = Pictures::pageStart(text.data(), unsigned(line / CubeList::linesPerPage));
        write(2, text, start);
    }
    void clearText() {  // 020C01CC
        clearLines();
        above.layers[1] |= 3, above.layers[2] = uint16_t((above.layers[2] & 0xFFFC) | 2);
        stream(0x56D, 15);
    }
    void tint(CubeList::Glow colors, int level) {  // 020C06F8
        const auto file = [&](unsigned number) { return Console::need(console.common, number); };
        const auto from = file(colors == CubeList::Glow::boxToBright ? 0x569 : 0x568), to = file(colors == CubeList::Glow::pageToBox ? 0x569 : 0x56A);
        std::array<uint8_t, 256> out;
        for (uint32_t i = 0; i < 128; ++i) {
            const uint16_t mixed = CubeList::blend(from.half(192 + 2 * i), to.half(192 + 2 * i), level);
            out[2 * i] = uint8_t(mixed), out[2 * i + 1] = uint8_t(mixed >> 8);
        }
        console.send(out.data(), console.slot(0) + 192, 256);
    }

private:
    using Pictures = CubePictures;
    static constexpr uint32_t unreadAt = 0x1600;
    static constexpr std::array<uint16_t, 22> flags{313, 314, 315, 316, 317, 318, 319, 320, 321, 322, 323,
                                                    324, 325, 326, 327, 328, 329, 330, 331, 332, 238, 333};
    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<sprites::Sprite> sprites;
    sprites::Host host;
    ScreenRegisters above, below;
    uint32_t found = 0;
    std::optional<CubeList> list;
    bool started = false;
    Bytes row, about;  // the item of the cube in hand, and the record of the cube

    // --- Files and texts
    void put(unsigned file, unsigned slot) { console.put(Console::need(console.common, file), console.slot(slot)); }
    void stream(unsigned file, unsigned slot) {
        const auto data = Console::need(console.common, file);
        console.send(data.data, console.slot(slot), uint32_t(data.size));
    }
    void loadPictures() {  // 020C0A38
        put(0x569, 0), console.loadPacked(0x56C, 2);
        console.textPalette(0, 0, 15);
        console.text.names = {}, console.text.ink = console.text.previous = 2, console.text.spacing = {2, 0, 0, 0};
        stream(0x566, 5), stream(0x56D, 15), put(0x56E, 16), stream(0x571, 17);
        console.loadPacked(0x567, 9), console.loadPacked(0x575, 18), console.loadPacked(0x573, 20), console.loadPacked(0x574, 19);
        std::array<uint16_t, 1024> map;
        const uint32_t at = console.slot(19);
        console.memory.copyOut(at, map.data(), unsigned(sizeof map));
        Pictures::cover(map.data(), found);
        for (uint32_t i = 0; i < map.size(); ++i) console.memory.writeHalf(at + 2 * i, map[i]);
    }
    void clearLines() {  // 020C05B4
        const std::vector<uint8_t> none(32 * 28);
        for (const auto& t : Pictures::texts)
            for (uint32_t i = 0; i < t.rows; ++i) console.send(none.data(), console.slot(7) + t.offset + 1024 * i, 32u * t.columns);
    }
    void write(unsigned which, const std::vector<uint16_t>& text, unsigned start = 0) {  // 020C0454
        const auto& t = Pictures::texts[which];
        std::vector<uint8_t> tiles(32u * t.columns * t.rows);
        const auto width = console.text.measure(text.data(), 0);
        console.text.ink = 4;
        console.text.draw({tiles.data(), t.columns, t.rows, 8u * t.columns, unsigned(Pictures::height(t))}, text.data() + start, 0, Pictures::left(t, width), Pictures::top);
        for (uint32_t i = 0; i < t.rows; ++i) console.send(&tiles[32u * t.columns * i], console.slot(7) + t.offset + 1024 * i, 32u * t.columns);
    }

    // --- Sprites
    std::array<sprites::Sprite*, Pictures::spriteCount> shown{};
    std::array<sprites::Sprite*, Pictures::marks> unread{};
    Pictures::Bob bob;
    int bobbing = 0, blinks = 0, picked = -1;
    static void move(sprites::Sprite& s, int x, int y) { s.x = x * 65536, s.y = y * 65536; }
    static void play(sprites::Sprite& s, uint32_t script) { s.script = script, s.wait = 1; }

    void loadSprites() {  // 020BFA00
        console.loadPacked(0x56B, 3);
        const auto sheet = Console::need(console.localized, 0x68C);
        console.send(sheet.data, console.slot(13), uint32_t(sheet.size));
        const auto add = [&](uint32_t look, int x, int y) { return sprites::addSprite(sprites, 0x07000400, x, int16_t(y), look, 0, host); };
        using P = Pictures;
        for (auto which : {P::icon, P::close, P::thumb, P::scrollUp, P::scrollDown, P::slotLit, P::box, P::slot, P::nextPage, P::lastPage, P::sign,
                           P::title, P::arrow, P::bubble})
            shown[which] = add(P::places[which].look, P::places[which].x, P::places[which].y);
        for (auto& mark : unread) mark = add(P::markLook, P::hidden, P::hidden);
    }
    void placeSprites(const Input& in, bool browsing) {
        using P = Pictures;
        const auto inside = [&](int x, int y, int w, int h) { return in.x >= x - w && in.x < x + w && in.y >= y - h && in.y < y + h; };
        if (browsing) {  // 020BDF34, 020BDEC4 and 020BDE20
            if (in.pressed && inside(251, 42, 6, 4)) play(*shown[P::scrollUp], 0x020D438C);
            if (in.pressed && inside(249, 184, 4, 4)) play(*shown[P::scrollDown], 0x020D439C);
            if (in.pressed && inside(251, 113, 6, 66)) play(*shown[P::thumb], 0x020D437C);
            if (!in.touching) play(*shown[P::thumb], 0x020D433C);
        }
        const int x = list->bubbleX(), y = list->bubbleY();
        if (wanted >= 0) {
            picked = wanted;
            const bool fresh = found & save.word(unreadAt) & 1u << picked;
            const auto at = [&](P::Sprite which, const P::Offset& o) { move(*shown[which], x + o.x, y + o.y); };
            for (unsigned i = 0; i < P::around.size(); ++i) at(P::Sprite(P::bubble + i), P::around[i]);
            if (!fresh) move(*shown[P::sign], P::hidden, P::hidden);
            play(*shown[P::bubble], P::bubbleAnimations[fresh]);
        }
        if (picked >= 0) move(*shown[P::icon], list->cubeX(), list->cubeY());
        move(*shown[P::close], list->buttonX(), P::places[P::close].y);
        move(*shown[P::thumb], P::places[P::thumb].x, list->thumbY());
        if (list->buttonBlinks() && blinks <= 11) {  // 020BF868
            auto& s = *shown[P::close];
            if (blinks > 10) play(s, 0x020D434C), blinks = 12;
            else if (s.wait == 1) play(s, blinks++ % 2 ? 0x020D43BC : 0x020D434C);
        }
        const auto& now = list->shown();
        const auto out = P::leftOut({now.over, now.browsing, now.page, now.last, now.held});
        for (unsigned i = 0; i < out.size(); ++i)
            if (out[i]) shown[i]->flags |= 1;
        if ((!now.browsing || now.held) && bob.update(bobbing)) move(*shown[P::arrow], shown[P::arrow]->x >> 16, y - 28 + bobbing);
    }
    void placeMarks() {  // 020BFD04
        const int top = list->scrolled() / CubeList::cell, off = list->scrolled() % CubeList::cell;
        for (int i = 0; i < Pictures::marks; ++i) {
            const int cube = 5 * top + i;
            const bool on = cube < CubeList::cubes && list->marked(cube);
            move(*unread[unsigned(i)], on ? 16 + 48 * (i % 5) : Pictures::hidden, on ? 49 - off + 48 * (i / 5) : Pictures::hidden);
        }
    }

    // --- Models
    struct Part {
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        std::vector<std::pair<std::vector<uint8_t>, int32_t ModelAnimation::*>> clips;
        AnimationTrack track;  // of the cube
    };
    Part stand, cube;
    std::array<Part, 2> ring;
    std::vector<Part*> order;  // the newest first
    int wanted = -1, held = -1, solid = 0, loads = 0;
    unsigned second = 0, secondMost = 0;

    std::vector<uint8_t> file(unsigned number) const {  // 0201DB2C
        const auto data = Console::need(console.common, number);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    void load(Part& p, const Pictures::Ring& files, bool centered) {
        auto model = file(files[0]);
        if (centered) Pictures::center(model, 0);
        p.model = world.actor(std::move(model)), p.dress = world.textures(file(files[1]));
        ModelWorld::dress(*p.model, *p.dress);
        p.clips.clear(), p.clips.reserve(4);
        for (unsigned i = 2; i < files.size(); ++i) {
            if (!files[i]) continue;
            auto& clip = p.clips.emplace_back(file(files[i]), nullptr);
            clip.second = ModelWorld::timeOf(clip.first);
            const auto frames = ModelWorld::bind(*p.model, clip.first);
            p.track = {}, p.track.present = p.track.playing = p.track.loop = true, p.track.speed = 4096, p.track.start(frames);
        }
        order.insert(order.begin(), &p);
    }
    void unload(Part& p) {
        if (!p.model) return;
        world.release(*p.dress), p = {};
        order.erase(std::find(order.begin(), order.end(), &p));
    }
    void loadStand() {  // 020BEB50
        world.camera = SceneCamera::defaults(world.angles);
        world.camera.lens.sine = 1401, world.camera.lens.cosine = 3849;
        world.camera.orbit = {0, 0, 0, 0x3000};
        world.camera.eye = {0, 0, 0x1C000}, world.camera.target = {0, 0, -0x5000};
        load(stand, Pictures::stand, false);
    }
    void loadRing() {  // 020BEDAC
        loads = list->models().ringLoads;
        for (auto& r : ring) unload(r);
        for (unsigned i = 0; i < 2; ++i) load(ring[i], Pictures::rings[unsigned(list->models().pose)][i], true);
    }
    void drawModels(bool any) {  // 020BE0CC
        if (wanted >= 0) {  // 020BE848
            held = wanted, wanted = -1;
            const auto f = Pictures::files(held);
            unload(cube), load(cube, {f.model, f.texture, f.clip, 0, 0, 0}, true);
            solid = list->models().alpha, secondMost = held < Pictures::minerals ? ModelWorld::solidity(*cube.model, 1) : 0;
        }
        if (cube.model && !list->models().cube) unload(cube);
        if (!any) return;
        if (cube.model) {
            const int now = list->models().alpha;
            if (list->models().size == fullSize && now == 31) second = secondMost;
            else if (now > solid) second = std::min(second + 1, secondMost);
            else if (now < solid && second) --second;
            solid = now;
            ModelWorld::solid(*cube.model, unsigned(now), 0);
            if (held < Pictures::minerals) ModelWorld::solid(*cube.model, second, 1);
        }
        world.aim();
        cube.track.advance();
        const auto turned = [&](unsigned axis, int angle) { return title::Rotation::axis(world.angles, axis, uint16_t(angle)); };
        const auto draw = [&](Part& p, int32_t time, int32_t size, const title::Rotation& r) {
            for (const auto& clip : p.clips) p.model->animation.*clip.second = time;
            world.placeUnderCamera({size, size, size}, r, {}), world.drawPosed(*p.model);
        };
        for (auto* p : order) {
            const int side = 0x3FFC + list->models().ringTurn;
            if (p == &cube) draw(cube, cube.track.frame, int32_t(list->models().size * (held < Pictures::minerals ? 1.2 : 0.8)), turned(1, list->models().turn));
            else if (p == &stand) draw(stand, list->models().stand, 4096, turned(0, 0x3FFC));
            else draw(*p, list->models().time, 4096, turned(0, p == &ring[0] ? side : -side));
        }
        world.placeOrigin();
    }
    static constexpr int fullSize = 4096;
};

} // namespace app
