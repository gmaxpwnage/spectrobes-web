// The room with the four chambers of the incubator (Seq_VR_room, overlay 2, 020AC798 and 020ABA80), where the lab's menu
// leads. The ring turns as in game/incubator/ring_menu.hpp, the models are those of ring_pictures.hpp.
#pragma once

#include "../graphics/brightness.hpp"
#include "ring_menu.hpp"
#include "ring_pictures.hpp"
#include "../title/model_view.hpp"
#include "../graphics/model_world.hpp"
#include "../storage/partner_view.hpp"
#include "../console/screen.hpp"

namespace app {

class ChambersScreen : public Screen {
public:
    ChambersScreen(Console& c, Storage& s)
        : console((c.begin(2), c)), world(c, 0x40000, 0x10000), sprites(32), spriteHost(c.spriteHost()) {
        // 020AD2BC
        lower.control = 0x11F08, lower.layers = {0xF02, 0x1000, 0x1201, 0x1403};
        c.placeLayers(lower, {});
        // 020AD08C
        lower.blend = 0x841, lower.blendAlpha = 0x10C;
        for (unsigned i = 0; i < Pictures::slots.size(); ++i)
            c.put(Console::need(c.localized, unsigned(Pictures::chamberFiles[i])), c.slot(unsigned(Pictures::slots[i])));
        world.display.control = 0x1D, world.display.clearColor = 63u << 24;
        panel.emplace(c, s, PartnerView::chambers);
        lower.brightness = panel->registers.brightness = 0x401F;

        // 020AD00C and 020ACF90
        world.camera.orbit = {0, 0, 0, 0x3000}, world.camera.eye = {0, -36864, 40960}, world.camera.target = {0, 9216, 0};
        world.aim();
        auto& lights = world.surroundings.lights;
        lights[0].direction = {0, 0, -4096}, lights[1].direction = {0, 4096, 4096}, lights[2].direction = {4096, 0, 0}, lights[3].direction = {-4096, 0, 0};

        for (unsigned i = 0; i < 4; ++i) {  // 020ACCB4
            auto &room = rooms[i], &lamp = lamps[i];
            load(room, Pictures::chamberModel), load(lamp, Pictures::lampModel);
            for (auto& t : room.tracks) t.playing = t.loop = false, t.speed = Pictures::Lamps::step;
            lamp.tracks[0].speed = 2048;
            lamp.tracks[1].playing = lamp.tracks[1].loop = false, lamp.tracks[1].speed = 0;
            lamp.tracks[1].frame = Pictures::firstNumber + int(i << 12);
        }
        doors.waiting = true;
        state.picture = int16_t(panel->number), state.kind = panel->chamber.light;
        state.leaving = state.closed = 1;
        host.screen.half = [&c](uint32_t at) { return c.memory.half(at); };
        host.screen.word = [&c](uint32_t at) { return c.memory.word(at); };
        host.screen.sound = [this](unsigned handle, unsigned number) { console.sound(handle, number); };
        ring.sound = [this](int number) { console.sound(1, unsigned(number)); };
        host.fadeOut = [this] { task = Task::fadeOut; };
        spriteHost.callback = [this](uint32_t callback, sprites::Sprite& s) {
            if (callback == 0x0201D2F4 || callback == 0x0201D2F8) return;
            state.choice = s.data;
            if (!incubator::runPanelSprite(callback, s, state, host)) throw std::runtime_error("The incubator has a sprite with an unknown callback: " + std::to_string(callback));
        };
        for (const auto& p : Pictures::chamberSprites())
            if (!spectrobes::sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, p.data, spriteHost)) throw std::runtime_error("The incubator has too many sprites.");
        c.memory.writeHalf(c.slot(0), 0xFFFF);
        c.sound(1, 148);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        host.input = {};
        host.input.pen = uint16_t((in.touching ? 1 : 0) | (in.pressed ? 4 : 0) | (in.released ? 8 : 0));
        host.input.x = int16_t(in.x), host.input.y = int16_t(in.y), host.input.keys = in.newKeys;
        const bool over = !runTask(in);
        console.runSprites(sprites, spriteHost);
        panel->frame();

        world.clear(), world.clearMatrices();
        moveRing();
        for (auto* set : {&rooms, &lamps})
            for (auto& m : *set)
                for (auto& t : m.tracks) t.advance();
        for (int i = 3; i >= 0; --i) draw(lamps[unsigned(i)]), draw(rooms[unsigned(i)]);  // the library puts a new model first
        world.placeOrigin();
        world.send(0x50, {3});
        lastX = in.x;
        console.blank();
        if (over) panel->leave(), console.sounds().stopEffect(0, 148);  // 020AD43C
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? panel->registers : lower; }
    bool mainBelow() const override { return true; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    bool entered() const { return chosen; }  // else back to the lab

private:
    using Pictures = incubator::RingPictures;
    using Ring = incubator::RingMenu;
    enum class Task { fadeIn, choose, fadeOut, over };
    struct Model {
        std::unique_ptr<ModelWorld::Actor> actor;
        std::unique_ptr<ModelWorld::Dress> dress;
        std::array<std::vector<uint8_t>, 2> files;
        std::array<AnimationTrack, 2> tracks;
        Vector3 place;
        int32_t size = 0;
    };
    static constexpr int size = 8192;  // of an entry on the ring

    Console& console;
    ModelWorld world;
    std::vector<sprites::Sprite> sprites;
    sprites::Host spriteHost;
    std::optional<PartnerView> panel;
    ScreenRegisters lower;
    Ring ring{4, 8, Ring::lampFrames};
    Pictures::Lamps doors;
    std::array<Model, 4> rooms, lamps;
    incubator::Panel state;
    incubator::PanelHost host;
    Task task = Task::fadeIn;
    bool chosen = false;
    int lastX = 0;

    void load(Model& m, const Pictures::Model& files) {
        const auto file = [this](int number) {
            const auto from = Console::need(console.common, unsigned(number));  // these are not packed
            return std::vector<uint8_t>(from.data, from.data + from.size);
        };
        m.actor = world.actor(file(files.model));
        if (files.texture != Pictures::none) m.dress = world.textures(file(files.texture)), ModelWorld::dress(*m.actor, *m.dress);
        for (unsigned i = 0; i < 2; ++i) {
            m.files[i] = file(files.clips[i]);
            auto& t = m.tracks[i];
            t.present = t.playing = t.loop = true, t.speed = 4096;
            t.start(ModelWorld::bind(*m.actor, m.files[i]));
        }
    }
    Vector3 placeOf(unsigned entry) const { return ring.position(entry, Ring::chambers, world.angles); }

    // The task on top runs. False once both screens are dark (020AC738).
    bool runTask(const Input& in) {
        auto &a = lower.brightness, &b = panel->registers.brightness;
        switch (task) {
            case Task::fadeIn:  // 020ABC50
                if (!(a & 31) && !(b & 31)) {
                    task = Task::choose;
                    state.closed = 0;
                    ring.open(uint8_t(panel->number));
                }
                for (auto* v : {&a, &b}) *v = uint16_t((*v & 0xC000) | std::max((*v & 31) - 1, 0));
                break;
            case Task::choose: choose(in); break;  // 020ABB6C
            case Task::fadeOut: {  // 020ABBB0
                const bool dark = (a & 31) == 31 && (b & 31) == 31;
                for (auto* v : {&a, &b}) *v = uint16_t((*v & 0xC000) | std::min((*v & 31) + 1, 31));
                if (dark) return false;
                break;
            }
            case Task::over: return false;
        }
        return true;
    }
    void choose(const Input& in) {
        if (state.leaving && !ring.turning()) return;
        const bool turned = ring.turning();
        Ring::Input now;
        now.pen = in.released ? Ring::Pen::up : in.pressed ? Ring::Pen::down : in.touching ? Ring::Pen::move : Ring::Pen::none;
        now.x = in.x, now.y = in.y, now.movedX = in.x - lastX;
        now.left = in.keys & Input::left, now.right = in.keys & Input::right, now.accept = in.newKeys & Input::a;
        const auto event = ring.decide(now, [&](int x, int y) -> std::optional<uint8_t> {  // 020AC3D0
            for (unsigned i = 0; i < 4; ++i) {
                auto at = placeOf(i);
                at.y += 0x5000;
                if (title::hitsSlot(world.view, {at.x, at.y, at.z}, {size, size, size}, {x, y})) return uint8_t((i + 4 - ring.front()) % 4);
            }
            return {};
        });
        if (event == Ring::Event::turned) state.leaving = 1;
        if (event == Ring::Event::accepted) console.sound(1, 2), chosen = true, state.closed = 1, task = Task::fadeOut;
        if (turned && !ring.turning()) {  // 020ABF8C
            const auto before = uint8_t(panel->number), after = ring.front();
            panel->enter(after);
            state.picture = after, state.kind = panel->chamber.light;
            doors.choose(after, before);
            doors.decided = true;
            state.leaving = 0;
        }
    }
    void moveRing() {  // 020ABD54
        const auto share = [](auto& clip, AnimationTrack& t, bool back) {
            if (back) t.playing = clip.running, t.frame = clip.frame, t.speed = clip.speed;
            else clip = {t.playing, t.frame, t.speed};
        };
        for (const bool back : {false, true}) {
            for (unsigned i = 0; i < 4; ++i) share(doors.doors[i], rooms[i].tracks[0], back), share(doors.shine[i], rooms[i].tracks[1], back);
            if (!back) doors.update();
        }
        ring.advance();
        for (unsigned i = 0; i < 4; ++i) {
            const auto room = Pictures::chamber(placeOf(i), ring.held() == i, size), lamp = Pictures::lamp(room, size);
            rooms[i].place = room.place, rooms[i].size = room.size, lamps[i].place = lamp.place, lamps[i].size = lamp.size;
        }
    }
    void draw(Model& m) {
        world.placeUnderCamera({m.size, m.size, m.size}, title::Rotation::axis(world.angles, 0, 0x3FFC), {m.place.x, m.place.y, m.place.z});
        auto& a = m.actor->animation;
        a.jointTime = m.tracks[0].frame, a.colorTime = a.textureTime = a.patternTime = a.visibilityTime = m.tracks[1].frame;
        world.drawPosed(*m.actor);
    }
};

} // namespace app
