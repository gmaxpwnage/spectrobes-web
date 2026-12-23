#pragma once

// Computes the camera and lights of an Ultimate frame by frame from the rig
// models and their clips. A renderer needs nothing else to frame the scene.

#include "../graphics/model.hpp"
#include "ultimate_cast.hpp"
#include "ultimate_view.hpp"

namespace spectrobes::ultimate {

class Director {
    // The camera or the light rig. Channel 0 holds its joint clip and channel
    // 1 the material clip that colors the lights. A new clip on a channel
    // replaces the old one, as in the model stream.
    struct Rig {
        std::vector<uint8_t> file, motionFile, colorFile;
        std::optional<Model> model;
        std::optional<JointClip> motion;
        std::optional<MaterialClip> colors;
    };
    Rig cameraModel, lightModel;

    Director() = default;

    static std::optional<std::vector<uint8_t>> load(Pack archive, uint32_t id) {
        const auto file = archive.entry(id);
        if (file.contains(0, 4) && file.data[0] == 0x10) return unpackLz10(file);
        if (!file.data) return {};
        return std::vector<uint8_t>(file.data, file.data + file.size);
    }

    // The rigs read the joint's own rotation and position. Parents do not
    // apply.
    static Joint joint(const Rig& rig, unsigned index, int time) {
        auto pose = rig.model->skeleton.pose(index).value_or(JointPose{});
        if (rig.motion)
            if (const auto track = rig.motion->trackFor(index)) pose = rig.motion->sample(*track, time, pose);
        const auto& m = pose.rotation;
        return {{{m[0], m[1], m[2]}, {m[3], m[4], m[5]}, {m[6], m[7], m[8]}}, pose.translation};
    }

public:
    // Clips borrow the files next to them. Moving keeps them valid, but a
    // copy would not.
    Director(Director&&) = default;
    Director& operator=(Director&&) = default;

    // `overlay` is the image of overlay 9. The model table at 02099C38 names
    // both rigs of every sequence.
    static std::optional<Director> open(Bytes overlay, unsigned sequence, Pack archive) {
        if (sequence >= sequences) return {};
        Director director;
        size_t row = overlay.word(0x02099C38 - base + 4 * sequence) - base;
        for (; overlay.contains(row, 16) && overlay.word(row) != 0xFFFFFFFF; row += 16) {
            const auto id = overlay.word(row);
            if (id != cameraRig && id != lightRig) continue;
            auto& rig = id == cameraRig ? director.cameraModel : director.lightModel;
            // The top bit of the file number is a loading option.
            auto file = load(archive, overlay.word(row + 8) & 0x7FFFFFFF);
            if (!file) return {};
            rig.file = std::move(*file);
            rig.model = Model::open({rig.file.data(), rig.file.size()});
            if (!rig.model) return {};
        }
        if (!director.cameraModel.model || !director.lightModel.model) return {};
        return director;
    }

    // Call this when the model stream binds an animation. Other models are
    // ignored. Returns false for a damaged clip.
    bool bind(uint32_t model, unsigned channel, std::vector<uint8_t> file) {
        if ((model != cameraRig && model != lightRig) || channel > 1) return true;
        auto& rig = model == cameraRig ? cameraModel : lightModel;
        auto& storage = channel ? rig.colorFile : rig.motionFile;
        storage = std::move(file);
        const Bytes view{storage.data(), storage.size()};
        if (channel) rig.colors = MaterialClip::open(view);
        else rig.motion = JointClip::open(view);
        return channel ? rig.colors.has_value() : rig.motion.has_value();
    }

    // Times are 20.12 frames, from the tracks of each rig in the stream.
    void update(View& view, int cameraTime, int lightTime, int colorTime) const {
        const auto& cameraJoints = cameraModel.model->skeleton.joints;
        for (unsigned i = 0; i < cameraJoints.count(); ++i)
            if (view.followCamera(cameraJoints.name(i), joint(cameraModel, i, cameraTime))) break;

        const auto& lights = *lightModel.model;
        for (unsigned i = 0; i < lights.skeleton.joints.count(); ++i)
            view.followLight(lights.skeleton.joints.name(i), joint(lightModel, i, lightTime));
        for (unsigned i = 0; i < lights.materials.count(); ++i) {
            const char* name = lights.materials.name(i);
            auto color = lights.material(i, {})->diffuseAmbient;
            if (lightModel.colors)
                if (const auto clip = lightModel.colors->materials().find(name))
                    if (const auto sample = lightModel.colors->sample(*clip, colorTime))
                        color = uint32_t(sample->ambient) << 16;
            view.followLightColor(name, color);
        }
    }

    void update(View& view, const ModelStream& stream) const {
        auto time = [&](uint32_t id, unsigned channel) {
            for (const auto& model : stream.models)
                if (model.id == id) return int(model.tracks[channel].position);
            return 0;
        };
        update(view, time(cameraRig, 0), time(lightRig, 0), time(lightRig, 1));
    }
};

} // namespace spectrobes::ultimate
