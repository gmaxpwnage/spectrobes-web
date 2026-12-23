#pragma once

// Draws model files. A model carries a small script that walks the skeleton,
// picks materials and submits meshes. This interpreter turns the script into
// the geometry commands that the original sends to the DS, so a renderer
// only has to understand those commands.

#include "material_animation.hpp"
#include "textures.hpp"
#include <algorithm>
#include <bitset>
#include <functional>

namespace spectrobes {

// Hardware geometry commands that the interpreter issues by itself. Meshes
// contain many more.
enum class Geometry : uint8_t {
    matrixMode = 0x10, pushMatrix, popMatrix, storeMatrix, restoreMatrix, identity,
    load4x4, load4x3, multiply4x4, multiply4x3, multiply3x3, scale, translate,
    textureCoordinate = 0x22,
    polygonAttributes = 0x29, textureImage, texturePalette,
    diffuseAmbient = 0x30, specularEmission,
};

enum class MatrixMode : uint32_t { projection, position, positionAndNormal, texture };

// Colors that a material may take from the scene instead of its own file.
struct SceneMaterial {
    uint32_t diffuseAmbient = 0, specularEmission = 0, polygon = 0;
};

// The render state of one material, ready to be submitted.
struct MaterialState {
    uint32_t diffuseAmbient = 0, specularEmission = 0, polygon = 0, image = 0, palette = 0;
    bool wireframe = false;
    bool transformed = false;  // needs a texture matrix
    bool ownTransform = false;
    TextureTransform transform{};
    int width = 0, height = 0;                   // of the texture the model was made for
    int widthRatio = 4096, heightRatio = 4096;  // if the bound texture has another size

    bool visible() const { return polygon & 0x1F0000; }
};

class Model {
    Bytes file;  // from the start of one model

    // What a texture file adds to a material. The original writes this into
    // the model file.
    struct Dressing {
        std::optional<TextureSet::Texture> texture;
        std::optional<uint16_t> palette;
        bool hasPalette = false;
    };
    std::vector<Dressing> dressings{};

    static int32_t fixedMultiply(int64_t a, int64_t b) { return int32_t((a * b) >> 12); }

    // 020393E0, the rounded quotient of two whole numbers below 2048.
    static int32_t ratio(int a, int b) {
        return b ? int32_t((((int64_t(a) << 44) / (int64_t(b) << 12)) + 0x80000) >> 20) : 0;
    }

    // Two lists in the material block name the textures and palettes, each
    // with the materials that use it.
    template<class Use>
    bool eachName(unsigned list, Use use) const {
        const auto block = file.slice(materialBlock, file.size - materialBlock);
        const size_t start = block.half(2 * list);
        const NameTable names{block.slice(start, block.size > start ? block.size - start : 0)};
        bool complete = true;
        for (unsigned i = 0; i < names.count(); ++i) {
            const auto entry = names.value(i);
            const auto users = block.slice(entry & 0xFFFF, entry >> 16 & 0xFF);
            const char* name = names.name(i);
            for (size_t k = 0; name && k < users.size; ++k)
                if (users.data[k] < dressings.size()) complete &= use(name, users.data[k]);
            if (!name) complete = false;
        }
        return complete;
    }

public:
    Skeleton skeleton;
    NameTable materials, shapes;
    size_t materialBlock = 0, shapeBlock = 0;

    static std::optional<Model> open(Bytes resource, unsigned index = 0) {
        const auto block = ClipBank{resource}.block();
        const NameTable models{block.slice(8, block.size > 8 ? block.size - 8 : 0)};
        const auto skeleton = Skeleton::open(resource, index);
        if (!skeleton) return {};
        Model m;
        const size_t start = models.value(index);
        m.file = block.slice(start, block.size - start);
        m.skeleton = *skeleton;
        auto section = [&](size_t at) { return m.file.slice(at, m.file.size > at ? m.file.size - at : 0); };
        m.materialBlock = m.file.word(8);
        m.shapeBlock = m.file.word(12);
        m.materials = {section(m.materialBlock + 4)};
        m.shapes = {section(m.shapeBlock)};
        if (!m.materials.block.data || !m.shapes.block.data || m.scalingRule() > 1 || m.file.data[22])
            return {};  // no model in the game uses the other rules
        m.dressings.resize(m.materials.count());
        return m;
    }

    Bytes whole() const { return file; }
    Bytes script() const { return file.slice(file.word(4), file.size > file.word(4) ? file.size - file.word(4) : 0); }
    // Rule 1 lets a joint cancel the scale of its parent.
    unsigned scalingRule() const { return file.data[21]; }
    // Meshes store positions in a smaller range than the skeleton uses.
    uint32_t meshScale() const { return file.word(28); }
    uint32_t inverseMeshScale() const { return file.word(32); }
    // Blended vertices need each joint's inverse resting transform.
    size_t bindPose(unsigned joint) const { return file.word(16) + size_t(joint) * 84; }
    int32_t number(size_t at) const { return int32_t(file.word(at)); }

    // The display list of one mesh, in packed hardware commands.
    Bytes mesh(unsigned shape) const {
        if (shape >= shapes.count()) return {};
        const size_t at = shapeBlock + shapes.value(shape);
        return file.slice(at + file.word(at + 8), file.word(at + 12));
    }

    // 0202AA30. Materials that already have a texture keep it. Returns false
    // if the file lacks a name, and those materials stay bare.
    bool dress(const TextureSet& set) {
        const bool textured = eachName(0, [&](const char* name, unsigned material) {
            auto& d = dressings[material];
            const auto texture = set.texture(name);
            if (texture && !d.texture) d.texture = texture;
            return texture.has_value();
        });
        const bool colored = eachName(1, [&](const char* name, unsigned material) {
            auto& d = dressings[material];
            const auto palette = set.palette(name);
            if (palette && !d.hasPalette) {
                d.palette = palette;
                d.hasPalette = true;
            }
            return palette.has_value();
        });
        return textured && colored;
    }

    // 0202AC50 and 0202AAB0. The old palette number stays behind until the
    // next one replaces it.
    void undress() {
        for (auto& d : dressings) {
            d.texture.reset();
            d.hasPalette = false;
        }
    }

    size_t materialRecord(unsigned material) const { return materialBlock + materials.value(material); }

    // 0202DAD8 before animation.
    std::optional<MaterialState> material(unsigned index, const SceneMaterial& scene) const {
        if (index >= materials.count()) return {};
        const size_t at = materialRecord(index);
        if (!file.contains(at, 44)) return {};
        const unsigned flags = file.half(at + 30);
        // Three bits each choose which colors come from the file (0206F350).
        auto mix = [](uint32_t own, uint32_t other, unsigned choice) {
            const uint32_t mask = (choice & 1 ? 0x7FFFu : 0) | (choice & 2 ? 0x7FFF0000u : 0) | (choice & 4 ? 0x8000u : 0);
            return (own & mask) | (other & ~mask);
        };
        MaterialState s;
        s.diffuseAmbient = mix(file.word(at + 4), scene.diffuseAmbient, flags >> 6 & 7);
        s.specularEmission = mix(file.word(at + 8), scene.specularEmission, flags >> 9 & 7);
        const auto polygonMask = file.word(at + 16);
        s.polygon = (file.word(at + 12) & polygonMask) | (scene.polygon & ~polygonMask);
        s.image = file.word(at + 20);
        s.palette = file.half(at + 28);
        s.wireframe = flags & 32;
        s.width = file.half(at + 32);
        s.height = file.half(at + 34);
        s.widthRatio = number(at + 36);
        s.heightRatio = number(at + 40);
        if (const auto& texture = dressings[index].texture) {
            s.image |= texture->parameter;
            s.widthRatio = ratio(texture->width, s.width);
            s.heightRatio = ratio(texture->height, s.height);
        }
        if (const auto& palette = dressings[index].palette) s.palette = *palette;
        if (!(flags & 1)) return s;
        s.transformed = s.ownTransform = true;
        size_t next = at + 44;
        if (!(flags & 2)) {
            s.transform.scaleS = number(next);
            s.transform.scaleT = number(next + 4);
            next += 8;
        }
        if (!(flags & 4)) {
            s.transform.sine = int16_t(file.half(next));
            s.transform.cosine = int16_t(file.half(next + 2));
            next += 4;
        }
        if (!(flags & 8)) {
            s.transform.moveS = number(next);
            s.transform.moveT = number(next + 4);
        }
        return s;
    }

    // A fixed matrix that some reflective materials add, at the end of the
    // record.
    std::optional<size_t> reflectionMatrix(unsigned index) const {
        const size_t at = materialRecord(index);
        const unsigned flags = file.half(at + 30);
        if (!(flags & 0x2000)) return {};
        return at + 44 + (flags & 2 ? 0 : 8) + (flags & 4 ? 0 : 4) + (flags & 8 ? 0 : 8);
    }

    // 02031BC8, the texture rule every model in the game uses. The turn is
    // about the center of the texture and T counts from the bottom edge.
    static std::array<uint32_t, 16> textureMatrix(const MaterialState& s) {
        const auto& t = s.transform;
        // Keep the original's 32-bit products.
        auto product = [](int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); };
        const int cosS = fixedMultiply(t.scaleS, t.cosine), sinS = fixedMultiply(t.scaleS, t.sine);
        const int cosT = fixedMultiply(t.scaleT, t.cosine), sinT = fixedMultiply(t.scaleT, t.sine);
        const int moveS = int32_t((int64_t(t.scaleS) * t.moveS) >> 8);
        const int moveT = int32_t((int64_t(t.scaleT) * t.moveT) >> 8);
        std::array<int32_t, 16> m{};
        m[0] = cosS;
        m[5] = cosT;
        m[15] = 4096;
        if (!t.unitRotation()) {
            m[1] = product(-sinT, ratio(s.height, s.width)) >> 12;
            m[4] = product(sinS, ratio(s.width, s.height)) >> 12;
        }
        m[12] = product(s.width, t.scaleS - (sinS + cosS)) * 8 - product(s.width, moveS);
        m[13] = product(s.height, sinT - cosT - t.scaleT + 8192) * 8 + product(s.height, moveT);
        for (auto [cell, scale] : {std::pair{0, s.widthRatio}, {1, s.widthRatio}, {12, s.widthRatio},
                                   {4, s.heightRatio}, {5, s.heightRatio}, {13, s.heightRatio}})
            if (scale != 4096) m[cell] = fixedMultiply(m[cell], scale);
        std::array<uint32_t, 16> result;
        std::copy(m.begin(), m.end(), result.begin());
        return result;
    }
};

// The position and normal matrices as the geometry hardware keeps them.
// Billboards and blended joints read them back, so the interpreter follows
// its own commands.
struct MatrixUnit {
    struct Matrices {
        std::array<int32_t, 12> position{4096, 0, 0, 0, 4096, 0, 0, 0, 4096, 0, 0, 0};
        Rotation normal{4096, 0, 0, 0, 4096, 0, 0, 0, 4096};
    } current;
    std::array<Matrices, 32> stack{};
    unsigned mode = 2;

    void command(Geometry op, const uint32_t* raw) {
        auto value = [&](unsigned i) { return int32_t(raw[i]); };
        auto& p = current.position;
        auto& n = current.normal;
        if (op == Geometry::matrixMode) mode = raw[0] & 3;
        if (mode != 1 && mode != 2) return;
        const bool normal = mode == 2;
        switch (op) {
            case Geometry::storeMatrix: stack[raw[0] & 31] = current; break;
            case Geometry::restoreMatrix: current = stack[raw[0] & 31]; break;
            case Geometry::identity:
                p = Matrices{}.position;
                if (normal) n = Matrices{}.normal;
                break;
            case Geometry::load4x3:
                for (unsigned i = 0; i < 12; ++i) p[i] = value(i);
                if (normal) std::copy_n(p.begin(), 9, n.begin());
                break;
            case Geometry::multiply4x3:
            case Geometry::multiply3x3: {
                std::array<int32_t, 12> m{};
                for (unsigned i = 0; i < (op == Geometry::multiply4x3 ? 12u : 9u); ++i) m[i] = value(i);
                const auto left = p;
                for (unsigned r = 0; r < 4; ++r)
                    for (unsigned c = 0; c < 3; ++c)
                        p[3*r + c] = product(&m[3*r], &left[c], r == 3 ? left[9 + c] : 0);
                if (!normal) break;
                const auto turn = n;
                for (unsigned r = 0; r < 3; ++r)
                    for (unsigned c = 0; c < 3; ++c) n[3*r + c] = product(&m[3*r], &turn[c], 0);
                break;
            }
            case Geometry::scale:  // leaves normals alone
                for (unsigned r = 0; r < 3; ++r)
                    for (unsigned c = 0; c < 3; ++c) p[3*r + c] = int32_t((int64_t(p[3*r + c]) * value(r)) >> 12);
                break;
            case Geometry::translate: {
                const int32_t v[3] = {value(0), value(1), value(2)};
                for (unsigned c = 0; c < 3; ++c) p[9 + c] = product(v, &p[c], p[9 + c]);
                break;
            }
            default: break;
        }
    }

private:
    static int32_t product(const int32_t* row, const int32_t* column, int32_t extra) {
        return int32_t((int64_t(row[0]) * column[0] + int64_t(row[1]) * column[3] +
                        int64_t(row[2]) * column[6] + int64_t(extra) * 4096) >> 12);
    }
};

// 0202BBA8, the average of the poses that several clips give a joint. Each
// clip has the full weight of 4096, as nothing in the game sets another. The
// products keep 32 bits, and each is rounded down before the sum.
struct PoseBlend {
    std::vector<JointPose> poses;
    unsigned count = 0;

    void add(const JointPose& pose) { poses.push_back(pose), ++count; }

    JointPose pose() const {
        if (count == 1) return poses[0];
        const int32_t weight = (4096 + int(count) / 2) / int(count);
        const auto part = [&](int32_t v) { return int32_t(uint32_t(weight) * uint32_t(v)) >> 12; };
        const auto join = [&](Vector3& to, Vector3 v) { to.x += part(v.x), to.y += part(v.y), to.z += part(v.z); };
        JointPose out;
        out.rotation = {};
        out.scale = out.inverseScale = {};
        for (const auto& p : poses) {
            join(out.scale, p.scale), join(out.inverseScale, p.inverseScale);
            // The translation has 64-bit products.
            if (!p.zeroTranslation) {
                out.translation.x += int32_t(int64_t(p.translation.x) * weight >> 12);
                out.translation.y += int32_t(int64_t(p.translation.y) * weight >> 12);
                out.translation.z += int32_t(int64_t(p.translation.z) * weight >> 12);
            }
            for (unsigned i = 0; i < 6; ++i) out.rotation[i] += part(p.rotation[i]);
            out.unitScale &= p.unitScale, out.unitRotation &= p.unitRotation, out.zeroTranslation &= p.zeroTranslation;
        }
        using namespace joint_detail;
        const auto z = normalizedVector(vectorCross(row(out.rotation, 0), row(out.rotation, 1)));
        const auto x = normalizedVector(row(out.rotation, 0));
        setRow(out.rotation, 0, x), setRow(out.rotation, 1, vectorCross(z, x)), setRow(out.rotation, 2, z);
        return out;
    }
};

// Clips playing on one model, with their times in 20.12 frames.
struct ModelAnimation {
    std::optional<JointClip> joints;
    // More joint clips on the same model. Joints that several of them move get the average.
    struct Layer { JointClip clip; int time = 0; };
    std::vector<Layer> layers;
    std::optional<MaterialClip> colors;
    std::optional<TextureClip> textures;
    std::optional<PatternClip> patterns;
    const TextureSet* patternSet = nullptr;  // where patterns find their textures
    std::optional<VisibilityClip> visibility;
    int jointTime = 0, colorTime = 0, textureTime = 0, patternTime = 0, visibilityTime = 0;
    // A scene may change the pose of a joint. It also gets the matrix so far, from which that joint hangs.
    std::function<void(unsigned joint, JointPose& pose, const std::array<int32_t, 12>& parent)> adjust;
    std::function<bool(unsigned joint)> hides;  // or not show the parts of a joint
};

// `Sink` receives command(Geometry, const uint32_t* parameters, unsigned count)
// and mesh(Bytes displayList).
template<class Sink>
class ModelRenderer {
    const Model& model;
    const ModelAnimation& animation;
    SceneMaterial scene;
    Sink& sink;

public:
    MatrixUnit matrices{};
    // The camera and its inverse, if the camera is part of the projection matrix (0202B900)
    struct Viewer { std::array<int32_t, 12> camera, inverse; };
    std::optional<Viewer> viewer;

private:
    static constexpr unsigned noIndex = ~0u;
    bool shown = false, transparent = false;
    unsigned currentMaterial = noIndex;
    MaterialState state{};
    // Script options ask to keep a material for later or to reuse one.
    std::bitset<256> kept{}, blended{};
    std::vector<MaterialState> keptStates{};
    // Reciprocal scales by joint, unless the joint is not scaled.
    std::bitset<256> unscaled{};
    std::array<Vector3, 256> inverseScales{};
    std::vector<MatrixUnit::Matrices> joints{};  // already moved to the resting pose

    void send(Geometry op, std::initializer_list<uint32_t> values) { send(op, values.begin(), unsigned(values.size())); }
    void send(Geometry op, const uint32_t* values, unsigned count) {
        matrices.command(op, values);
        sink.command(op, values, count);
    }
    void send(Geometry op, Vector3 v) { send(op, {uint32_t(v.x), uint32_t(v.y), uint32_t(v.z)}); }
    void mode(MatrixMode m) { send(Geometry::matrixMode, {uint32_t(m)}); }
    void sendFile(Geometry op, size_t at, unsigned count) {
        uint32_t values[16];
        for (unsigned i = 0; i < count; ++i) values[i] = uint32_t(model.number(at + 4 * i));
        send(op, values, count);
    }

    // 0202DAD8
    bool setMaterial(unsigned index, unsigned option) {
        const bool reusable = option == 1 || option == 2;
        currentMaterial = index;
        if (reusable && kept[index]) state = keptStates[index];
        else {
            const auto base = model.material(index, scene);
            if (!base) return false;
            state = *base;
            animate(index);
            if (option == 2) {
                if (keptStates.size() <= index) keptStates.resize(index + 1);
                keptStates[index] = state;
                kept.set(index);
            }
        }
        // A fully transparent material draws nothing. Opacity zero means
        // wireframe to the hardware, so that has a flag of its own.
        transparent = !state.visible();
        if (transparent) return true;
        if (state.wireframe) {
            state.polygon &= ~0x1F0000u;
            if (kept[index] && reusable) keptStates[index].polygon = state.polygon;
        }
        send(Geometry::diffuseAmbient, {state.diffuseAmbient});
        send(Geometry::specularEmission, {state.specularEmission});
        send(Geometry::polygonAttributes, {state.polygon});
        send(Geometry::textureImage, {state.image});
        send(Geometry::texturePalette, {state.palette});
        if (!state.transformed) return true;
        mode(MatrixMode::texture);
        const auto matrix = Model::textureMatrix(state);
        send(state.ownTransform ? Geometry::load4x4 : Geometry::multiply4x4, matrix.data(), 16);
        mode(MatrixMode::positionAndNormal);
        return true;
    }

    void animate(unsigned index) {
        const char* name = model.materials.name(index);
        if (!name) return;
        if (animation.colors)
            if (const auto i = animation.colors->materials().find(name))
                if (const auto c = animation.colors->sample(*i, animation.colorTime)) {
                    state.diffuseAmbient = (state.diffuseAmbient & 0x8000) | c->diffuse | uint32_t(c->ambient) << 16;
                    state.specularEmission = (state.specularEmission & 0x8000) | c->specular | uint32_t(c->emission) << 16;
                    state.polygon = (state.polygon & ~0x1F0000u) | uint32_t(c->alpha) << 16;
                }
        if (animation.textures)
            if (const auto i = animation.textures->materials().find(name))
                if (const auto t = animation.textures->sample(*i, animation.textureTime)) {
                    state.transform = *t;
                    state.transformed = state.ownTransform = true;
                    // Texture coordinates have to pass through the matrix.
                    state.image = (state.image & 0x3FFFFFFF) | 0x40000000;
                }
        if (animation.patterns && animation.patternSet)
            if (const auto i = animation.patterns->materials().find(name))
                if (const auto key = animation.patterns->sample(*i, animation.patternTime)) {
                    // 020318D4 and 0203187C. The texture matrix still uses
                    // the size of the material's own texture.
                    if (const auto texture = key->texture ? animation.patternSet->texture(key->texture) : std::nullopt)
                        state.image = (state.image & 0xC00F0000) | texture->parameter;
                    if (const auto palette = key->palette ? animation.patternSet->palette(key->palette) : std::nullopt)
                        state.palette = *palette;
                }
    }

    // 0202D4B8 and the scaling rules at 02031B08, 02031B44, 020321E8 and
    // 0203233C.
    bool setJoint(unsigned index, unsigned parent, unsigned flags) {
        const auto rest = model.skeleton.pose(index);
        if (!rest) return false;
        auto pose = *rest;
        PoseBlend sum;
        const auto sample = [&](const JointClip& clip, int time) {
            if (const auto track = clip.trackFor(index)) sum.add(clip.sample(*track, time, *rest));
        };
        if (animation.joints) sample(*animation.joints, animation.jointTime);
        for (const auto& layer : animation.layers) sample(layer.clip, layer.time);
        if (sum.count) pose = sum.pose();

        if (animation.adjust) animation.adjust(index, pose, matrices.current.position);

        std::optional<Vector3> cancel;
        if (model.scalingRule() == 1) {
            if (flags & 2) {
                unscaled.set(index, pose.unitScale);
                if (!pose.unitScale) inverseScales[index] = pose.inverseScale;
            }
            if ((flags & 1) && !unscaled[parent]) cancel = inverseScales[parent];
        }
        uint32_t values[12];
        std::copy(pose.rotation.begin(), pose.rotation.end(), values);
        const uint32_t position[] = {uint32_t(pose.translation.x), uint32_t(pose.translation.y), uint32_t(pose.translation.z)};
        std::copy_n(position, 3, values + 9);
        bool moved = pose.zeroTranslation;
        if (cancel) {
            if (!moved) send(Geometry::translate, pose.translation);
            moved = true;
            send(Geometry::scale, *cancel);
        }
        if (!pose.unitRotation)
            send(moved ? Geometry::multiply3x3 : Geometry::multiply4x3, values, moved ? 9 : 12);
        else if (!moved) send(Geometry::translate, pose.translation);
        if (!pose.unitScale) send(Geometry::scale, pose.scale);
        return true;
    }

    // 0202D180 turns a joint toward the viewer. Only its position and the
    // length of its axes survive. The position matrix has to include the
    // camera, as it does when the caller flushes both together.
    void faceViewer() {
        mode(MatrixMode::projection);
        send(Geometry::pushMatrix, {});
        send(Geometry::identity, {});
        auto p = matrices.current.position;
        if (viewer) {
            const auto& c = viewer->camera;
            const auto from = p;
            for (unsigned row = 0; row < 4; ++row)
                for (unsigned column = 0; column < 3; ++column) {
                    int64_t sum = 0;
                    for (unsigned k = 0; k < 3; ++k) sum += int64_t(from[3 * row + k]) * c[3 * k + column];
                    p[3 * row + column] = int32_t(sum >> 12) + (row == 3 ? c[9 + column] : 0);
                }
        }
        auto length = [&](unsigned r) {
            // 02039778 rounds the last bit of a root with one extra bit.
            const auto squared = uint64_t(int64_t(p[3*r])*p[3*r] + int64_t(p[3*r + 1])*p[3*r + 1] + int64_t(p[3*r + 2])*p[3*r + 2]);
            auto root = uint64_t(std::sqrt(double(squared * 4)));
            while (root * root > squared * 4) --root;
            while ((root + 1) * (root + 1) <= squared * 4) ++root;
            return uint32_t((root + 1) >> 1);
        };
        const uint32_t size[] = {length(0), length(1), length(2)};
        const uint32_t facing[] = {4096, 0, 0, 0, 4096, 0, 0, 0, 4096, uint32_t(p[9]), uint32_t(p[10]), uint32_t(p[11])};
        send(Geometry::popMatrix, {1});
        mode(MatrixMode::positionAndNormal);
        if (viewer) {
            uint32_t back[12];
            for (unsigned i = 0; i < 12; ++i) back[i] = uint32_t(viewer->inverse[i]);
            send(Geometry::load4x3, back, 12);
            send(Geometry::multiply4x3, facing, 12);
        } else {
            send(Geometry::load4x3, facing, 12);
        }
        send(Geometry::scale, size, 3);
    }

    // 0202C778 mixes several joints into one matrix for a soft seam. The
    // entries are a matrix slot, a joint and a weight in 1/256.
    bool blendJoints(Bytes list, unsigned target, unsigned count) {
        std::array<int32_t, 12> position{};
        Rotation normal{};
        mode(MatrixMode::projection);
        send(Geometry::storeMatrix, {1});
        send(Geometry::identity, {});
        mode(MatrixMode::positionAndNormal);
        if (!list.contains(0, size_t(count) * 3)) return false;
        for (unsigned i = 0; i < count; ++i) {
            const unsigned joint = list.data[3*i + 1];
            const int weight = list.data[3*i + 2] * 16;
            if (!blended[joint]) {
                // Undo the resting pose first. Later uses take the stored copy.
                const auto bind = model.bindPose(joint);
                if (joints.size() <= joint) joints.resize(joint + 1);
                send(Geometry::restoreMatrix, {list.data[3*i]});
                mode(MatrixMode::position);
                sendFile(Geometry::multiply4x3, bind, 12);
                joints[joint].position = matrices.current.position;
                mode(MatrixMode::positionAndNormal);
                sendNormal(bind + 48);
                joints[joint].normal = matrices.current.normal;
                blended.set(joint);
            }
            const auto& m = joints[joint];
            for (unsigned k = 0; k < 12; ++k) position[k] += int32_t((int64_t(m.position[k]) * weight) >> 12);
            for (unsigned k = 0; k < 9; ++k) normal[k] += int32_t((int64_t(m.normal[k]) * weight) >> 12);
        }
        uint32_t values[12]{};
        std::copy(normal.begin(), normal.end(), values);
        send(Geometry::load4x3, values, 12);
        mode(MatrixMode::position);
        std::copy(position.begin(), position.end(), values);
        send(Geometry::load4x3, values, 12);
        mode(MatrixMode::projection);
        send(Geometry::restoreMatrix, {1});
        mode(MatrixMode::positionAndNormal);
        send(Geometry::storeMatrix, {target});
        return true;
    }
    void sendNormal(size_t at) { sendFile(Geometry::multiply3x3, at, 9); }

    // 0202C304 maps a texture by the direction of the normals, for polish
    // and metal. The texture fills the range -1 to 1.
    void reflect(unsigned index) {
        if (state.image >> 30 != 2) {
            state.image = (state.image & 0x3FFFFFFF) | 0x80000000;
            if (kept[index]) keptStates[index].image = state.image;
            send(Geometry::textureImage, {state.image});
        }
        mode(MatrixMode::texture);
        const auto w = uint32_t(state.width), h = uint32_t(state.height);
        send(Geometry::scale, {w << 15, uint32_t(0) - (h << 15), 65536});
        send(Geometry::textureCoordinate, {(w << 3 & 0xFFFF) | h << 19});
        if (const auto extra = model.reflectionMatrix(index)) sendFile(Geometry::multiply4x4, *extra, 16);
        mode(MatrixMode::positionAndNormal);
        // The original reads the normal matrix back from the hardware.
        mode(MatrixMode::projection);
        send(Geometry::pushMatrix, {});
        send(Geometry::identity, {});
        send(Geometry::popMatrix, {1});
        mode(MatrixMode::positionAndNormal);
        uint32_t normal[9];
        std::copy(matrices.current.normal.begin(), matrices.current.normal.end(), normal);
        mode(MatrixMode::texture);
        if (viewer) {  // the camera is part of the projection
            uint32_t turn[9];
            std::copy_n(viewer->camera.begin(), 9, turn);
            send(Geometry::multiply3x3, turn, 9);
        }
        send(Geometry::multiply3x3, normal, 9);
        mode(MatrixMode::positionAndNormal);
    }

public:
    ModelRenderer(const Model& m, const ModelAnimation& a, SceneMaterial s, Sink& out)
        : model(m), animation(a), scene(s), sink(out) {
        unscaled.set(0);
    }

    // 0202E534 for shape 0 with material 0, without the skeleton. The material's own colors stay as they are in the file.
    bool drawFirstShape() {
        const auto scaled = [&](uint32_t by) { if (by != 4096) send(Geometry::scale, {by, by, by}); };
        scaled(model.meshScale());
        const auto base = model.material(0, scene);
        if (!base) return false;
        state = *base;
        const size_t at = model.materialRecord(0);
        state.polygon = uint32_t(model.number(at + 12));
        if (!(state.polygon & 0x1F0000)) return true;
        if (state.wireframe) state.polygon &= ~0x1F0000u;
        send(Geometry::diffuseAmbient, {uint32_t(model.number(at + 4))});
        send(Geometry::specularEmission, {uint32_t(model.number(at + 8))});
        send(Geometry::polygonAttributes, {state.polygon});
        send(Geometry::textureImage, {state.image});
        send(Geometry::texturePalette, {state.palette});
        if (state.transformed) {
            mode(MatrixMode::texture);
            const auto matrix = Model::textureMatrix(state);
            send(Geometry::load4x4, matrix.data(), 16);
            mode(MatrixMode::positionAndNormal);
        }
        const auto mesh = model.mesh(0);
        if (!mesh.data) return false;
        sink.mesh(mesh);
        scaled(model.inverseMeshScale());
        return true;
    }

    // 0202E4E4. The low five bits of a command select the handler at 02083B68
    // and the upper three its options. Returns false for a damaged script.
    bool draw() {
        const auto script = model.script();
        for (size_t at = 0; script.contains(at, 1);) {
            const unsigned op = script.data[at] & 31, option = script.data[at] >> 5;
            auto byte = [&](size_t i) { return script.contains(at + i, 1) ? unsigned(script.data[at + i]) : 0; };
            // Joints and billboards may name a matrix slot to store the
            // result in and one to start from, in that order.
            const bool stores = option & 1, restores = option & 2;
            switch (op) {
                case 0: ++at; break;
                case 1: return true;
                case 2: {  // 0202E018
                    const unsigned joint = byte(1);
                    shown = animation.visibility ? animation.visibility->visible(joint, animation.visibilityTime)
                                                 : byte(2) & 1;
                    if (animation.hides && animation.hides(joint)) shown = false;
                    at += 3;
                    break;
                }
                case 3:  // 0202DF40
                    if (shown) send(Geometry::restoreMatrix, {byte(1)});
                    at += 2;
                    break;
                case 4:  // 0202DA54. A hidden joint still changes materials.
                    if ((shown || byte(1) != currentMaterial) && !setMaterial(byte(1), option)) return false;
                    at += 2;
                    break;
                case 5: {  // 0202D900
                    if (shown && !transparent) {
                        const auto mesh = model.mesh(byte(1));
                        if (!mesh.data) return false;
                        sink.mesh(mesh);
                    }
                    at += 2;
                    break;
                }
                case 6:
                    if (restores) send(Geometry::restoreMatrix, {byte(stores ? 5 : 4)});
                    if (!setJoint(byte(1), byte(2), byte(3))) return false;
                    if (stores) send(Geometry::storeMatrix, {byte(4)});
                    at += 4 + stores + restores;
                    break;
                case 7:
                    if (restores) send(Geometry::restoreMatrix, {byte(stores ? 3 : 2)});
                    faceViewer();
                    if (stores) send(Geometry::storeMatrix, {byte(2)});
                    at += 2 + stores + restores;
                    break;
                case 9: {
                    const unsigned count = byte(2);
                    if (!blendJoints(script.slice(at + 3, script.size > at + 3 ? script.size - at - 3 : 0), byte(1), count))
                        return false;
                    at += 3 + 3 * count;
                    break;
                }
                case 11: {  // 0202C628
                    const auto size = option ? model.inverseMeshScale() : model.meshScale();
                    send(Geometry::scale, {size, size, size});
                    ++at;
                    break;
                }
                case 12:
                    if (shown) reflect(byte(1));
                    at += 3;
                    break;
                default: return false;  // 8, 10 and 13 never occur in this game
            }
        }
        return false;
    }
};

} // namespace spectrobes
