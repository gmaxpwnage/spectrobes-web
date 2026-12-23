#pragma once

#include <array>
#include <functional>
#include <optional>
#include <vector>

#include "../graphics/animation_track.hpp"
#include "awakening_models.hpp"

// The models on the awakening stage, from the chosen fossil to the Spectrobe.
namespace spectrobes::excavation {

struct AwakeningStage {
    struct Playing {
        uint16_t file = 0;
        int number = 0; // Negative for the neutral pose.
        AnimationTrack track;
    };
    struct Model {
        uint16_t file = 0, texture = 0;
        Vector3 position{};
        std::vector<Playing> clips;

        // Set on the tick on which the first clip ends.
        bool finished() const { return !clips.empty() && clips.front().track.finished; }
    };
    // What the stage reads from the cartridge. See ClipBank::selectedLength.
    struct Files {
        std::function<std::optional<uint16_t>(uint16_t file, int clip)> clipLength;
        std::function<Bytes(uint16_t species)> modelRecord;
    };

    Files files;
    std::array<std::optional<Model>, 8> machine{}; // By MachinePart.
    std::optional<Model> fossil, spectrobe;
    Bytes spectrobeRecord;

    std::optional<Model>& part(MachinePart which) { return machine[unsigned(which)]; }
    const std::optional<Model>& part(MachinePart which) const { return machine[unsigned(which)]; }

    void show(MachineStage stage) {
        for (const auto& entry : machineModels(stage)) show(entry);
    }
    void show(MachineStage stage, MachinePart which) {
        for (const auto& entry : machineModels(stage))
            if (entry.part == which) show(entry);
    }

    // 020A5D50
    void placeFossil(uint16_t id) {
        const auto files = FossilModel::of(id);
        fossil = Model{files.model, files.texture, FossilModel::position, {}};
    }

    // 020A62B8 and 020A66EC. The room has closed, so the camera stays put.
    void startListening() {
        part(MachinePart::cameraPath).reset();
        show(MachineStage::listening);
    }

    // 020A6490. The laser is removed separately (020A5F64, 020A5E6C).
    void hideMachine() {
        for (auto which : {MachinePart::fossilPath, MachinePart::room, MachinePart::backWheel, MachinePart::frontWheel})
            part(which).reset();
    }

    // 020A31E4, 020A30CC, 020A2F68
    void loadSpectrobe(uint16_t fossilId, unsigned color) {
        spectrobeRecord = files.modelRecord ? files.modelRecord(AwakenedSpectrobe::species(fossilId)) : Bytes{};
        const AwakenedSpectrobe source{spectrobeRecord};
        spectrobe = Model{source.model(), source.texture(color), AwakenedSpectrobe::hidden, {}};
    }
    void pose(AwakenedSpectrobe::Pose pose) {
        if (!spectrobe) return;
        if (pose == AwakenedSpectrobe::Pose::appear) spectrobe->position = AwakenedSpectrobe::position;
        spectrobe->clips.clear();
        for (const auto& clip : AwakenedSpectrobe{spectrobeRecord}.clips(pose))
            spectrobe->clips.push_back(play(clip.file, clip.number, clip.looped, clip.rate));
    }

    // 020A35D0, while the screen turns white.
    void raiseFossil() {
        if (fossil) fossil->position.y += 1024;
    }

    // 020198A4
    void advance() {
        auto advanceClips = [](std::optional<Model>& model) {
            if (model)
                for (auto& clip : model->clips) clip.track.advance();
        };
        for (auto& model : machine) advanceClips(model);
        advanceClips(fossil);
        advanceClips(spectrobe);
    }

private:
    void show(const MachineModel& entry) {
        auto& model = part(entry.part);
        if (entry.model) model = Model{entry.model, 0, {}, {}};
        if (!model) return;
        model->clips.clear();
        for (const auto& clip : entry.clips) model->clips.push_back(play(clip.file, 0, clip.looped, clip.rate));
    }

    // 02019DE8. A clip number that the file does not have leaves the first clip.
    Playing play(uint16_t file, int number, bool looped, int32_t rate) const {
        Playing result{file, number, {}};
        auto lengthOf = [&](int clip) { return files.clipLength ? files.clipLength(file, clip) : std::nullopt; };
        auto length = lengthOf(number);
        if (!length) length = lengthOf(result.number = 0);
        auto& track = result.track;
        track.present = track.playing = true;
        track.loop = looped;
        track.speed = rate;
        track.start(length.value_or(0));
        return result;
    }
};

} // namespace spectrobes::excavation
