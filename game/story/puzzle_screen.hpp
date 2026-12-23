// The machine with the ball and the ring (Seq_P6_Evt, overlay 0, 02095820 and 02096CDC). The machine is on the upper screen, the
// ball and the ring on the lower one. The display's main part draws them in turn, each with its own colors, layers and camera.
// The rules are in game/story/alignment_puzzle.hpp, the pictures in alignment_pictures.hpp.
#pragma once

#include "alignment_pictures.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class PuzzleScreen : public Screen {
public:
    PuzzleScreen(Console& c, Storage& s) : console(c), save(s), world((c.begin(0), c), 0x20000, 0x8000), rules(clipFrames(0), clipFrames(3), angles()) {
        // 02096BD4
        main.control = 0xA11F58, main.layers = {0x2002, 0x2D00, 0x2E01, 0x6F03}, main.blend = 0x2000;
        other.control = 0xA11833, other.layers = {0, 0, 0, 0x4087};
        main.brightness = other.brightness = 0x401F;
        c.placeLayers(main, other);
        load();
        world.display.control = 0x19, world.display.clearColor = 63u << 24;
        auto& l = world.surroundings.lights;  // 02096B24
        l[0].direction = l[2].direction = l[3].direction = {0, -0x333, 4096}, l[1].direction = {4096, 0, 0};
        world.surroundings.lightMask = 0, world.surroundings.emission = 0x7FFF;  // but none of them counts
        c.memory.copyOut(0x0209B270, wave.shift.data(), 192), c.memory.copyOut(0x0209AB40, curve.data(), 54);
        spriteHost = c.spriteHost();
        dress(rules.look());
        load(ball, Pictures::ball, false), load(ring, Pictures::ring, false);
        // The original loads the upper models again, on top of what is there. From here on it draws the machine twice, and its
        // clips go on twice in each frame.
        for (auto* f : {&machine, &base}) f->dress = nullptr;
        const auto early = std::exchange(order, {});
        doubling = true, dress(rules.look()), doubling = false;
        order.insert(order.end(), early.begin(), early.end());
        c.sounds().stop(0), c.sound(1, 49);
        blank();
    }

    bool frame(const Input& in) override {
        const Point now{in.x, in.y};
        const auto before = rules.current();
        const auto look = rules.look();
        const bool lit = rules.buttonLit();
        if (in.newKeys & Input::l && (before == Rules::State::turning || before == Rules::State::open)) bare = true;
        rules.update({now, last, in.pressed, in.released, !in.touching && !in.released, false, bool(in.newKeys & Input::b), bool(in.newKeys & Input::select)}, *this);
        last = now;
        if (rules.gaveUp() && before != Rules::State::giveUp && rules.current() == Rules::State::giveUp) save.setHalf(4, 0xFFFE);  // no event
        if (rules.look() != look) dress(rules.look());
        if (rules.buttonLit() != lit || rules.current() == Rules::State::giveUp)
            sprites::configureSprite(lists[0][0], upperSprites, 208, 0, rules.buttonLit() ? 0x0209E3BC : 0x0209E3C8, spriteHost);
        if (before != Rules::State::fadingIn && rules.look() == Rules::Look::closed && machine.model) machine.tracks[0].frame = rules.machineClip(), machine.tracks[3].frame = rules.ballClip();
        main.brightness = other.brightness = uint16_t(0x4000 | rules.whiteness());

        const bool above = picture & 1;  // this one is for the upper screen
        main.control = 0x11F58 & ~0x1F00u;
        if (above) {
            main.control |= 0x09A00000 | (rules.look() == Rules::Look::solved && bare ? 0x1100 : 0x1900);
            main.blend = 0x940, main.blendAlpha = 0x1010;
        } else {
            main.control |= 0xA01F00;
            main.blend = 0x946, main.blendAlpha = 0xE05;
        }
        drawSprites(above);
        drawModels(above);
        blank();
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? other : main; }
    bool halves() const override { return true; }
    bool mainBelow() const override { return !upper; }
    const uint8_t* sway() const override { return upper && swaying ? wave.shift.data() : nullptr; }
    ModelWorld* models3d() override { return &world; }
    Space space() const override { return {&world.engine, &world.display}; }

    // --- What the rules ask for.
    void sound(int number) { console.sound(1, unsigned(number)); }
    void stopSound(int number) { console.sounds().stopEffect(0, number); }
    bool playing(int number) { return console.sounds().effectOf(1) == number; }
    void setFlag(int number) { save.setFlag(unsigned(number)); }
    void leave() { over = true; }

private:
    using Rules = AlignmentPuzzle;
    using Pictures = AlignmentPictures;
    using File = std::vector<uint8_t>;
    static constexpr uint32_t upperSprites = 0x07000000;

    struct Figure {
        std::unique_ptr<ModelWorld::Actor> model;
        std::shared_ptr<ModelWorld::Dress> dress;
        std::array<File, 4> clips;
        std::array<AnimationTrack, 4> tracks;
        std::array<unsigned, 4> entries{};  // how often each clip is in the original's list, so how often it goes on
        bool above = false;
        title::Rotation turn = ModelWorld::unit;
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    std::array<int16_t, 129> arctangents{};
    Rules rules;
    ScreenRegisters main, other;
    Figure machine, base, opening, ball, ring;
    std::vector<Figure*> order;  // of drawing: a new one comes first
    std::array<std::vector<sprites::Sprite>, 2> lists;  // for the lower and the upper screen
    sprites::Host spriteHost;
    Pictures::Wave wave;
    std::array<uint8_t, Pictures::Wave::steps> curve{};
    std::array<File, 3> palettes;  // for the two kinds of pictures, and the sprites
    unsigned picture = 0;
    Point last{};
    bool doubling = false;  // only at the start
    bool upper = false, swaying = true, bare = false, over = false;

    RadianTable angles() {
        console.memory.copyOut(0x0207347C, arctangents.data(), unsigned(sizeof arctangents));
        return {arctangents.data()};
    }
    static File copy(Bytes b) { return {b.data, b.data + b.size}; }
    File file(int number) const {
        const auto data = Console::need(console.common, unsigned(number));
        return data.data[0] == 'B' ? copy(data) : Console::unpack(data);
    }
    int clipFrames(unsigned which) const {
        const auto data = file(Pictures::machine[0].clips[which]);
        return int(ClipBank{{data.data(), data.size()}}.length(0).value_or(1));
    }

    void load() {  // 02095AF0
        for (const auto& f : Pictures::files) {
            // Those of the upper screen lie in another part of the memory, which bits 24 and 27 of its settings choose.
            const bool above = f.number == 75 || f.number == 80;
            const auto data = f.texts ? Console::need(console.localized, unsigned(f.number)) : Console::need(console.common, unsigned(f.number));
            if (f.slot) console.put(data, console.slot(unsigned(f.slot)) + (above ? 0x10000 : 0));
        }
        for (unsigned i = 0; i < 3; ++i) palettes[i] = copy(Console::need(console.common, unsigned(Pictures::palettes[i]))), palettes[i].resize(512);
        palettes[1][0] = palettes[1][1] = 0;  // black behind the upper screen
        for (auto& l : lists) l.resize(24);
    }

    void load(Figure& f, const Pictures::Model& files, bool above) {
        if (const auto at = std::find(order.begin(), order.end(), &f); at != order.end()) order.erase(at);
        auto entries = f.entries;
        for (auto& n : entries) n -= n && !doubling;
        const auto turn = f.turn;
        f = {};
        f.above = above, f.turn = turn, f.entries = entries;
        if (!files.visible()) return;
        f.model = world.actor(file(files.model));
        order.insert(order.begin(), &f);
        f.dress = world.textures(file(files.texture)), ModelWorld::dress(*f.model, *f.dress);
        for (unsigned i = 0; i < 4; ++i) {
            if (files.clips[i] == Pictures::none) continue;
            f.clips[i] = file(files.clips[i]);
            auto& t = f.tracks[i];
            t.present = t.playing = t.loop = true, t.speed = Pictures::clipSpeed;
            t.start(ModelWorld::bind(*f.model, f.clips[i])), ++f.entries[i];
        }
    }
    // 02098738 and 020988CC
    void dress(Rules::Look look) {
        const auto which = unsigned(look);
        for (auto* f : {&machine, &base, &opening})
            if (f->dress) world.release(*f->dress);
        load(machine, Pictures::machine[which], true), load(opening, Pictures::opening[which], true), load(base, Pictures::base[which], true);
        machine.tracks[0].playing = machine.tracks[3].playing = look != Rules::Look::closed;
        base.turn = opening.turn = title::Rotation::axis(world.angles, 1, 0x7FF0);
        for (auto& l : lists) sprites::hideAll(l), sprites::settle(l);
        for (const auto& s : Pictures::sprites(look)) sprites::addSprite(lists[s.other], upperSprites, s.x, s.y, s.look, 0, spriteHost);
    }

    void drawSprites(bool above) {
        console.clearSprites();
        for (auto& l : lists) sprites::settle(l);
        for (auto& l : lists) sprites::runList(l, spriteHost);
        uint32_t own = Console::shadowSprites;
        if (!above) {  // The last picture of the upper screen comes back as sprites of the other part of the display.
            const auto pictures = Pictures::captured();
            for (unsigned i = 0; i < pictures.size(); ++i)
                for (unsigned k = 0; k < 3; ++k) console.memory.writeHalf(own + 0x400 + 8 * i + 2 * k, pictures[i][k]);
        }
        if (!above || rules.look() != Rules::Look::solved) console.drawSprites(lists[above], 0, 0, own);
    }

    static title::Rotation rotation(const Quaternion& q) {
        const auto m = q.matrix();
        title::Rotation r;
        for (unsigned i = 0; i < 3; ++i) r.rows[i] = {m[i].x, m[i].y, m[i].z};
        return r;
    }
    void drawModels(bool above) {
        ball.turn = rotation(rules.ball()), machine.turn = rotation(rules.machine());  // 02097A6C
        const auto tilt = title::Rotation::axis(world.angles, 0, 0xBFF0), turn = rotation(rules.ring());
        for (unsigned i = 0; i < 3; ++i) ring.turn.rows[i] = turn.apply(tilt.rows[i]);
        world.clear(), world.clearMatrices();
        world.camera.eye = above ? rules.camera().eye : Vector3{0, 0, -4096};
        world.camera.target = above ? rules.camera().target : Vector3{};
        world.aim();
        for (auto* f : {&machine, &opening, &base, &ball, &ring})
            for (unsigned i = 0; i < 4; ++i)
                // An entry whose clip is gone moves the one on that took its place in the memory: the machine's last.
                for (unsigned k = 0; k < f->entries[i]; ++k) f->tracks[f->clips[i].empty() ? 3 : i].advance();
        for (auto* f : order) {
            if (f->above != above) continue;
            for (unsigned i = 0; i < 4; ++i)
                if (!f->clips[i].empty()) f->model->animation.*ModelWorld::timeOf(f->clips[i]) = f->tracks[i].frame;
            world.placeUnderCamera({Pictures::size, Pictures::size, Pictures::size}, f->turn, {});
            world.drawPosed(*f->model);
        }
        world.placeOrigin();
        world.send(0x50, {1});
    }

    // 02098210
    void blank() {
        wave.update(curve);
        upper = picture & 1;
        ++picture;
        swaying = rules.current() < Rules::State::ending;
        if (!swaying) main.offsets[6] = upper ? uint16_t(rules.scroll()) : 0;
        auto& m = console.memory;
        console.blank();
        // The lit ring of the machine: one of eight palettes takes the place of the second.
        auto colors = palettes[upper];
        if (upper && rules.current() != Rules::State::fadingIn) std::copy_n(&palettes[1][32 * (rules.palette() + 2)], 32, &colors[32]);
        m.write(0x05000000, colors.data(), 512), m.write(0x05000200, palettes[2].data(), 512);
    }
};

} // namespace app
