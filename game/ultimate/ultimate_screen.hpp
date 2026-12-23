// The Ultimate attacks (Seq_Ultimate, overlay 9, 02095844 and 02095F04): seven of the leader's equipment and eleven that two
// Spectrobes do together. The models, the camera, the lights and the times are in game/ultimate*.hpp. The display captures
// every picture and mixes it with those before it, so bright things leave a trail.
#pragma once

#include "../battle/field_battle.hpp"
#include "ultimate_cast.hpp"
#include "ultimate_director.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class UltimateScreen : public Screen {
public:
    UltimateScreen(Console& c, Storage& s) : console(c), save(s), world((c.begin(9), c), 0x60000, 0x10000) {
        // 02095D34
        main.control = 0x11148, main.layers = {0x2000, 0x2600, 0, 0};
        other.control = 0x11F00, other.layers = {0x0C00, 0x0D01, 0x0E02, 0x0F03};
        main.brightness = other.brightness = 0x401F;
        c.placeLayers(main, other);
        c.memory.writeHalf(c.slot(2), 0x7FFF);  // 02095C9C: the upper screen is white
        for (const auto& [number, slot] : {std::pair{0x62Eu, 1u}, {0x625u, 12u}}) {
            const auto data = Console::unpack(Console::need(c.localized, number));
            c.memory.write(c.slot(slot), data.data(), uint32_t(data.size()));
        }
        world.display.control = 0x19, world.display.clearColor = 31u << 16 | 63u << 24;  // 020992D8

        const auto selection = ultimate::Selection::decode(0, save.half(0x10DE));
        if (!selection) throw std::runtime_error("There is no such Ultimate attack.");
        scene.current = *selection;
        const Bytes overlay{c.memory.at(ultimate::base, 0x5BA0), 0x5BA0}, program{c.memory.at(0x02000000, 0x90000), 0x90000};
        const Bytes state{save.state.data(), save.state.size()};
        std::array<Bytes, 6> equipment{};
        ultimate::loadEquipment(state, battle::BattleCatalog::usa(program, c.localized.payload).equipment, equipment, *this);
        auto models = ultimate::ModelStream::open(overlay, scene.current.sequence);
        auto cues = ultimate::Timeline::open(overlay, scene.current.sequence);
        director = ultimate::Director::open(overlay, scene.current.sequence, c.common);
        if (!models || !cues || !director) throw std::runtime_error("The Ultimate attack is damaged.");
        stream = *models, timeline = *cues;
        if (!ultimate::prepareModels(overlay, program, state, equipment, scene.current.sequence, records, stream, *this))
            throw std::runtime_error("The Ultimate attack cannot begin.");
        for (auto& m : stream.models)  // 0201A094: what the team moves with begins at once
            for (auto& t : m.tracks)
                if (t.mode == 2) t.mode = 3, t.speed = 4096;
        // The rigs come before the first camera.
        for (int i = 0; i < 3; ++i) world.view.projection[i][i] = world.view.view[i][i] = 4096;
        world.view.projection[3][3] = 4096;
        timeline.tick(0, *this);
        c.clearSprites(), c.blank();
    }

    bool frame(const Input&) override {
        if (rest) return --rest, true;
        console.clearSprites();
        switch (task) {
        case Task::fadeIn:
            if (ultimate::Scene::fade(main.brightness, other.brightness, false)) go(Task::play);
            break;
        case Task::play:
            scheduler.tick(scene, *this);
            if (task == Task::play) rest = period() - 1;
            break;
        case Task::fadeOut:
            if (ultimate::Scene::fade(main.brightness, other.brightness, true)) task = Task::end, console.sounds().stopAll(0), console.sounds().stopStream(0);
            break;
        case Task::end: task = Task::over; break;  // 020962E8 waits for the loading to end
        case Task::over: break;
        }
        console.blank();
        return task != Task::over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? other : main; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    bool mainBelow() const override { return true; }
    std::optional<Trail> trail() const override { return Trail{timeline.first.value, timeline.second.value, pictures}; }

    // --- What the parts in game/ ask for
    using File = std::vector<uint8_t>;
    File unpack(unsigned number) const {
        const auto data = Console::need(console.common, number & 0x7FFFFFFF);
        return data.data[0] == 'B' ? File(data.data, data.data + data.size) : Console::unpack(data);
    }
    File load(unsigned number) const {  // of the two partners, which only a test of the developers names
        return console.common.entry(number).size ? unpack(number) : File{};
    }
    static bool hasTextures(const File& file) { return TextureSet::open({file.data(), file.size()}).has_value(); }
    void bindTexturedModel(unsigned slot, const File& file, unsigned) { bindModel(slot, file, 0), bindTexture(slot, file); }
    void bindModel(unsigned slot, const File& file, unsigned) {
        if (!file.empty()) figures[slot].model = world.actor(file);
    }
    void bindTexture(unsigned slot, const File& file) {
        auto& f = figures[slot];
        if (f.model && !file.empty()) f.dress = world.textures(file), ModelWorld::dress(*f.model, *f.dress);
    }
    void shareModel(unsigned slot, unsigned source, unsigned) {
        figures[slot].model = world.actor(figures[source].model->file), figures[slot].dress = figures[source].dress;
        if (figures[slot].dress) ModelWorld::dress(*figures[slot].model, *figures[slot].dress);
    }
    void clearTexture(unsigned) {}
    void loadItem(unsigned, unsigned) {}
    unsigned attachAnimation(unsigned slot, unsigned track, unsigned number, int clip) {
        auto file = unpack(number);
        // 02019DE8: a number below zero takes the motion away, but its time goes on.
        if (clip < 0) return ClipBank{{file.data(), file.size()}}.length(0).value_or(0);
        return attach(figures[slot], track, std::move(file), unsigned(clip));
    }
    bool preload(unsigned number, unsigned) { return queue.submit(number) && queue.run(console.common); }
    void update() {}
    bool complete(unsigned, unsigned) { return false; }
    bool available(unsigned id) const { return ultimate::findRecord(records, id).has_value(); }
    std::optional<uint16_t> bind(unsigned id, unsigned channel, unsigned number, bool) {
        auto file = queue.take(number);
        if (!file || !director->bind(id, channel, *file)) return {};
        return attach(figures[*ultimate::findRecord(records, id)], channel, std::move(*file), 0);
    }
    void invoke(unsigned, unsigned, unsigned) {}
    void seek(unsigned, unsigned, unsigned) {}
    void finishTask() { task = Task::fadeOut; }
    unsigned random(unsigned count) { return console.random(count); }
    void playSound(unsigned handle, unsigned number) { console.sound(handle, number); }
    void audioControl(unsigned, unsigned number) { console.sounds().stopEffect(0, int(number)); }
    void sequence(unsigned volume, unsigned frames) { console.sounds().moveVolume(1, int(volume), int(frames)); }
    void playClip(unsigned number) { console.sounds().stream(int(number)); }
    void fadeSound(unsigned frames) { console.sounds().stopStream(int(frames)); }

    void controls() {  // 0209631C
        world.clear(), world.clearMatrices();
        stream.tick(scheduler.frame, false, *this) || damaged();
        for (const auto& m : stream.models)
            if (const auto at = m.id && (m.tracks[0].callback || m.tracks[1].callback) ? ultimate::findRecord(records, m.id) : std::nullopt)
                records[*at].position[0] = m.scatter.x, records[*at].position[2] = m.scatter.z;
        if (const auto at = ultimate::findRecord(records, ultimate::backdropModel)) figures[*at].yaw = ultimate::turnBackdrop(figures[*at].yaw);
        timeline.tick(scheduler.frame, *this) || damaged();
    }
    unsigned priority(unsigned i) const { return records[i].priority; }
    bool active(unsigned i) const { return records[i].id != 0; }
    void draw(unsigned i) {
        auto& f = figures[i];
        if (!f.model) return;
        const auto& at = records[i].position;
        world.placeUnderCamera({4096, 4096, 4096}, title::Rotation::axis(world.angles, 1, f.yaw), {at[0], at[1], at[2]});
        for (const auto& m : stream.models) {
            if (m.id != records[i].id) continue;
            auto& a = f.model->animation;
            for (unsigned k = 0; k < 4; ++k)
                if (!f.clips[k].empty()) a.*ModelWorld::timeOf(f.clips[k]) = int(m.tracks[k].position);
            if (a.joints) a.jointTime = int(m.tracks[f.jointClip].position);
            for (size_t k = 0; k < f.earlier.size(); ++k) a.layers[k].time = int(m.tracks[f.earlier[k]].position);
        }
        world.drawPosed(*f.model);
    }
    void flush() { world.placeOrigin(); }
    void applyLights() {  // The rigs have been drawn. Their places are those of the camera and the lights.
        director->update(view, stream), view.normalizeLights();
        for (unsigned i = 0; i < 4; ++i) {
            const auto& d = view.lights[i].direction;
            world.surroundings.lights[i] = {{int16_t(d.x), int16_t(d.y), int16_t(d.z)}, view.lights[i].color};
        }
    }
    void applyCamera() {
        auto& c = world.camera;
        c.lens.sine = view.sine, c.lens.cosine = view.cosine, c.lens.aspect = view.aspect, c.lens.nearZ = view.nearZ, c.lens.farZ = view.farZ;
        c.eye = view.eye, c.target = view.target, c.up = view.up;
        world.aim();
    }
    unsigned vblanks() const { return 0; }
    unsigned scanline() const { return 192; }
    void waitVBlank() {}
    void delay(unsigned) {}
    void swapBuffers(unsigned mode) { world.send(0x50, {mode}), ++pictures; }
    unsigned poll() const { return 0; }  // of the other console

private:
    enum class Task { fadeIn, play, fadeOut, end, over };
    struct Figure {
        std::unique_ptr<ModelWorld::Actor> model;
        std::shared_ptr<ModelWorld::Dress> dress;
        std::array<File, 4> clips;
        unsigned jointClip = 0;         // the one that the time of the bones comes from
        std::vector<unsigned> earlier;  // those before it
        uint16_t yaw = 0;
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    ScreenRegisters main, other;
    ultimate::Scene scene;
    ultimate::FrameScheduler scheduler;
    ultimate::DisplayRecords records{};
    ultimate::ModelStream stream;
    ultimate::Timeline timeline;
    ultimate::AnimationQueue queue;
    std::optional<ultimate::Director> director;
    ultimate::View view;
    std::array<Figure, 24> figures;
    Task task = Task::fadeIn;
    unsigned rest = 0, pictures = 0;

    static bool damaged() { throw std::runtime_error("The Ultimate attack is damaged."); }
    unsigned period() const { return scene.current.sequence < 7 ? 3 : 2; }  // how many frames of the display one of the scene takes
    void go(Task next) { task = next, rest = next == Task::play ? period() - 1 : 0; }
    unsigned attach(Figure& f, unsigned channel, File file, unsigned clip) {
        if (!f.model) return ClipBank{{file.data(), file.size()}}.length(clip).value_or(0);
        f.clips[channel] = std::move(file);
        const auto& data = f.clips[channel];
        auto& a = f.model->animation;
        const auto joints = a.joints;
        const auto length = ModelWorld::bind(*f.model, data, clip);
        if (data[1] == 'C') {  // the average of two motions, as in a battle
            if (joints) a.layers.push_back({*joints, 0}), f.earlier.push_back(f.jointClip);
            f.jointClip = channel;
        }
        return length;
    }
};

} // namespace app
