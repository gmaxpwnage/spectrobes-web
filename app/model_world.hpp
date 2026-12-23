// The models of a scene in the app: files, textures and clips as the resident library keeps them (02017380 to 0202E934),
// and the commands for the geometry engine that each frame sends.
#pragma once

#include <functional>
#include <memory>

#include "../game/animation_track.hpp"
#include "../game/model.hpp"
#include "../game/model_scene.hpp"
#include "../game/scene_camera.hpp"
#include "console.hpp"
#include "geometry_engine.hpp"

namespace app {

class ModelWorld {
public:
    using Matrix34 = std::array<int32_t, 12>;

    // A model with its clip. The file belongs to it, because polygon numbers are written into it (0202F358).
    struct Actor {
        std::vector<uint8_t> file, clip;
        std::optional<Model> model;
        ModelAnimation animation;
        AnimationTrack track;
        // More joint clips, each with a time of its own (0201A188 with its last parameter set)
        struct Layer { std::vector<uint8_t> clip; AnimationTrack track; };
        std::vector<Layer> layers;

        void advance() {
            track.advance();
            for (auto& l : layers) l.track.advance();
        }
    };
    struct Dress {
        std::vector<uint8_t> file;
        TextureSet set;
    };

    Console& console;
    GeometryEngine engine;
    Display3d display;
    AngleTables angles;
    model_scene::Surroundings surroundings;
    SceneCamera camera;
    CameraBuilder builder;
    const CameraBuilder* seenFrom = nullptr;  // for models that face the viewer, if not `builder`
    Camera view{};
    std::function<void(uint8_t, const uint32_t*, unsigned)> listener;  // for tests: every command that is sent

    ModelWorld(Console& c, uint32_t texels, uint32_t colors) : console(c), memory(texels, colors) {
        c.memory.copyOut(0x0206F47C, sines.data(), unsigned(sizeof sines));
        angles.sinCos = sines.data();
        camera = SceneCamera::defaults(angles);
        // The scenes' common settings: opaque black behind everything, edges, blending
        display.clearColor = 0x7FFF | 63u << 24;
    }

    // 020179D4 and 0201797C: room in the texture memory for something else than a model
    uint32_t texels(uint32_t bytes) {
        const auto span = memory.allocateTexels(bytes);
        if (!span) throw std::runtime_error("There is no room for the textures.");
        return span->start;
    }
    uint32_t colors(uint32_t bytes) {
        const auto span = memory.allocateColors(bytes);
        if (!span) throw std::runtime_error("There is no room for the colors of the textures.");
        return span->start;
    }

    // 0201DB2C with 0201A594. Every file of a scene is unpacked first.
    std::unique_ptr<Actor> actor(std::vector<uint8_t> file, unsigned index = 0) {
        auto a = std::make_unique<Actor>();
        a->file = std::move(file);
        a->model = Model::open(bytes(a->file), index);
        if (!a->model) throw std::runtime_error("A model of the cartridge is damaged.");
        return a;
    }
    // 0201A3F0 (02017C00)
    std::unique_ptr<Dress> textures(std::vector<uint8_t> file) {
        auto d = std::make_unique<Dress>();
        d->file = std::move(file);
        const auto set = TextureSet::open(bytes(d->file));
        if (!set) throw std::runtime_error("A texture of the cartridge is damaged.");
        d->set = *set;
        struct Upload {
            Memory& m;
            void uploadTexels(uint32_t to, Bytes from) { m.uploadTexture(to, from.data, uint32_t(from.size)); }
            void uploadColors(uint32_t to, Bytes from) { m.uploadTexture(0x80000 + to, from.data, uint32_t(from.size)); }
        } upload{console.memory};
        if (!memory.load(d->set, upload)) throw std::runtime_error("There is no room for the textures.");
        return d;
    }
    void release(Dress& d) { memory.unload(d.set); }  // 0201A288
    // 020196C4
    static void dress(Actor& a, const Dress& d) { a.model->undress(), a.model->dress(d.set); }
    // Which time of a model a clip counts
    static int32_t ModelAnimation::*timeOf(const std::vector<uint8_t>& file) {
        switch (file[1]) {  // BCA0, BMA0, BTA0, BTP0 and BVA0
            case 'M': return &ModelAnimation::colorTime;
            case 'T': return file[2] == 'P' ? &ModelAnimation::patternTime : &ModelAnimation::textureTime;
            case 'V': return &ModelAnimation::visibilityTime;
            default: return &ModelAnimation::jointTime;
        }
    }
    // 0201A188
    void play(Actor& a, std::vector<uint8_t> file, bool loop = true, unsigned number = 0) {
        a.clip = std::move(file);
        a.animation = {}, a.layers.clear();
        a.track = {};
        a.track.present = a.track.playing = true, a.track.loop = loop, a.track.speed = 4096;
        a.track.start(bind(a, a.clip, number));
    }
    // A clip for one kind of change of the model, and its length. The caller keeps the file.
    static uint16_t bind(Actor& a, const std::vector<uint8_t>& file, unsigned number = 0) {
        const auto data = bytes(file);
        uint16_t frames = 0;
        const auto use = [&](auto& place, auto clip) {
            if (clip) frames = uint16_t(clip->frames());
            place = clip;
        };
        switch (data.word(0)) {
            case 0x30414342: use(a.animation.joints, JointClip::open(data, number)); break;      // BCA0
            case 0x30414D42: use(a.animation.colors, MaterialClip::open(data, number)); break;   // BMA0
            case 0x30415442: use(a.animation.textures, TextureClip::open(data, number)); break;  // BTA0
            case 0x30505442: use(a.animation.patterns, PatternClip::open(data, number)); break;  // BTP0
            case 0x30415642: use(a.animation.visibility, VisibilityClip::open(data, number)); break;  // BVA0
        }
        if (!frames) throw std::runtime_error("A clip of the cartridge is damaged.");
        return frames;
    }
    // One more joint clip for a model that plays one already
    void playToo(Actor& a, std::vector<uint8_t> file) {
        const auto clip = JointClip::open(bytes(file));
        if (!clip) throw std::runtime_error("A clip of the cartridge is damaged.");
        auto& l = a.layers.emplace_back();
        l.clip = std::move(file);  // the bytes stay where they are
        a.animation.layers.push_back({*clip, 0});
        l.track.present = l.track.playing = l.track.loop = true, l.track.speed = 4096;
        l.track.start(uint16_t(clip->frames()));
    }
    // 0202F358: the number that keeps polygons of one kind apart
    static void number(Actor& a, unsigned material, unsigned value) {
        const auto whole = a.model->whole();
        auto* at = a.file.data() + (whole.data - a.file.data()) + a.model->materialRecord(material) + 12;
        at[3] = uint8_t((at[3] & 0xC0) | value);
    }

    static unsigned solidity(const Actor& a, unsigned material) {  // 0202F084
        const auto whole = a.model->whole();
        return a.file[size_t(whole.data - a.file.data()) + a.model->materialRecord(material) + 14] & 31u;
    }
    // 0202EF04 and 0202F310: how solid the model is, all of it or one material
    static void solid(Actor& a, unsigned value, int only = -1) {
        const auto whole = a.model->whole();
        for (unsigned i = 0; i < whole.data[0x18]; ++i) {
            if (only >= 0 && unsigned(only) != i) continue;
            auto* at = a.file.data() + (whole.data - a.file.data()) + a.model->materialRecord(i) + 12;
            at[2] = uint8_t((at[2] & 0xE0) | value);
        }
    }

    // 0203BED0 and 0203C060: back to no matrices, and the default material
    void clearMatrices() { send(0x10, {3}), send(0x15, {}), send(0x10, {0}), send(0x10, {2}), send(0x12, {0}), send(0x15, {}); }
    void clear() { clearMatrices(), send(0x29, {0x1F0080}), send(0x2A, {0}), send(0x2B, {0}); }
    // 02019568. The commands follow with the first model.
    // Where a point was in the last picture (0202EC4C)
    ScreenPoint project(Vector3 at) const { return view.project(at); }
    Vector3 near(Point pixel) const { return view.unproject(pixel).nearPoint; }  // 0202E9B4
    void aim(uint16_t held = 0) {
        camera.apply(builder, angles, held);
        builder.build({0, 0, 255, 191}, view);
    }

    // 0202B8B0, 0202B8D8 and 0202B988: the whole state of the library with the place of the next model
    void place(const title::Triple& scale, const title::Rotation& r, const title::Triple& at) {
        uint32_t values[16];
        for (unsigned i = 0; i < 16; ++i) values[i] = uint32_t(view.projection[i / 4][i % 4]);
        send(0x10, {0}), send(0x16, values, 16);
        for (unsigned i = 0; i < 12; ++i) values[i] = uint32_t(view.view[i / 3][i % 3]);
        send(0x10, {2}), send(0x17, values, 12);
        settings(), put(scale, r, at), under = false;
    }
    // The same with the camera in the projection matrix (0202B900)
    void placeUnderCamera(const title::Triple& scale, const title::Rotation& r, const title::Triple& at) {
        uint32_t values[16];
        for (unsigned i = 0; i < 16; ++i) values[i] = uint32_t(view.projection[i / 4][i % 4]);
        send(0x10, {0}), send(0x16, values, 16);
        for (unsigned i = 0; i < 12; ++i) values[i] = uint32_t(view.view[i / 3][i % 3]);
        send(0x19, values, 12), send(0x10, {2}), send(0x15, {});
        settings(), put(scale, r, at), under = true;
    }
    void settings() {
        const auto& s = surroundings;
        for (uint32_t i = 0; i < 4; ++i) send(0x32, {i << 30 | direction(s.lights[i].direction)});
        const auto material = scene();
        send(0x30, {material.diffuseAmbient}), send(0x31, {material.specularEmission}), send(0x29, {material.polygon});
        send(0x60, {0xBFFF0000});
        for (uint32_t i = 0; i < 4; ++i) send(0x33, {i << 30 | s.lights[i].color});
    }
    void put(const title::Triple& scale, const title::Rotation& r, const title::Triple& at) {
        uint32_t values[12];
        for (unsigned i = 0; i < 9; ++i) values[i] = uint32_t(r.rows[i / 3][i % 3]);
        for (unsigned i = 0; i < 3; ++i) values[9 + i] = uint32_t(at[i]);
        send(0x19, values, 12);
        send(0x1B, {uint32_t(scale[0]), uint32_t(scale[1]), uint32_t(scale[2])});
        send(0x2A, {0});
    }
    void draw(Actor& a) {
        a.animation.jointTime = a.animation.colorTime = a.animation.textureTime = a.animation.patternTime = a.animation.visibilityTime = a.track.frame;
        for (size_t i = 0; i < a.layers.size(); ++i) a.animation.layers[i].time = a.layers[i].track.frame;
        drawPosed(a);
    }
    // The same with the times that are set already
    void drawPosed(Actor& a) {
        ModelRenderer<ModelWorld> renderer(*a.model, a.animation, scene(), *this);
        renderer.matrices.current = placed();
        if (under) {
            auto& v = renderer.viewer.emplace();
            const auto& back = (seenFrom ? *seenFrom : builder).viewInverse();
            for (unsigned i = 0; i < 12; ++i) v.camera[i] = view.view[i / 3][i % 3], v.inverse[i] = back[i / 3][i % 3];
        }
        if (!renderer.draw()) throw std::runtime_error("A model of the cartridge has a damaged script.");
    }
    void drawFirstShape(Actor& a) {
        ModelRenderer<ModelWorld> renderer(*a.model, a.animation, scene(), *this);
        renderer.matrices.current = placed();
        if (!renderer.drawFirstShape()) throw std::runtime_error("A model of the cartridge has a damaged shape.");
    }
    // 02019650
    void placeOrigin() { place({4096, 4096, 4096}, unit, {}); }

    // What the interpreter of the models calls
    void command(Geometry op, const uint32_t* values, unsigned count) { send(uint8_t(op), values, count); }
    void mesh(Bytes list) {
        uint32_t values[32];
        for (size_t at = 0; list.contains(at, 4);) {
            const uint32_t ops = list.word(at);
            at += 4;
            for (unsigned i = 0; i < 4; ++i) {
                const auto op = uint8_t(ops >> 8 * i);
                const unsigned count = GeometryEngine::parameters(op);
                for (unsigned k = 0; k < count; ++k) values[k] = list.word(at + 4 * k);
                at += 4 * count;
                if (op) send(op, values, count);
            }
        }
    }
    void send(uint8_t op, std::initializer_list<uint32_t> values) { send(op, values.begin(), unsigned(values.size())); }
    void send(uint8_t op, const uint32_t* values, unsigned count) {
        if (listener) listener(op, values, count);
        engine.command(op, values);
    }
    static constexpr title::Rotation unit{{{4096, 0, 0}, {0, 4096, 0}, {0, 0, 4096}}};

private:
    bool under = false;  // the camera is part of the projection matrix
    TextureMemory memory;
    std::array<int16_t, 8192> sines{};

    static Bytes bytes(const std::vector<uint8_t>& v) { return {v.data(), v.size()}; }
    MatrixUnit::Matrices placed() const {
        MatrixUnit::Matrices m;
        m.position = engine.positionMatrix(), m.normal = engine.normalMatrix();
        return m;
    }
    SceneMaterial scene() const {
        const auto& s = surroundings;
        return {s.diffuse | uint32_t(s.vertexColor) << 15 | uint32_t(s.ambient) << 16,
                s.specular | uint32_t(s.shininess) << 15 | uint32_t(s.emission) << 16,
                s.lightMask | s.polygonMode << 4 | s.cull << 6 | s.polygonFlags() | s.alpha << 16 | s.polygonId << 24};
    }
    static uint32_t direction(const std::array<int16_t, 3>& d) {  // 020394E4 and 0202B878
        const auto n = normalizedVector({d[0], d[1], d[2]});
        return uint32_t(n.x >> 3 & 1023) | uint32_t(n.y >> 3 & 1023) << 10 | uint32_t(n.z >> 3 & 1023) << 20;
    }
};

} // namespace app
