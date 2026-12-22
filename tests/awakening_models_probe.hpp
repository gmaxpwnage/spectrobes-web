#pragma once

#include <cassert>
#include <cstring>

#include "../game/excavation/awakening_stage.hpp"

namespace awakening_models_test {

using namespace spectrobes;
using namespace spectrobes::excavation;

inline void testAwakeningModels() {
    const auto fossil = FossilModel::of(522);
    assert(fossil.model == 0x474 && fossil.texture == 0x45E);
    map::Save save;
    assert(checkAwakening(save, 255) == AwakeningCheck::ready);
    assert(checkAwakening(save, 256) == AwakeningCheck::storageFull);
    save.setFlag(626, true);
    assert(checkAwakening(save, 0) == AwakeningCheck::locked);

    // Tracks without a file are left out.
    uint8_t record[200]{};
    record[0] = 7, record[4] = 9, record[18] = 5, record[24 + 8*6 + 2] = 2;
    const AwakenedSpectrobe spectrobe{{record, sizeof record}};
    const auto appear = spectrobe.clips(AwakenedSpectrobe::Pose::appear);
    assert(spectrobe.model() == 7 && spectrobe.texture(1) == 9);
    assert(appear.size() == 1 && appear[0].track == 1 && appear[0].number == 2 && !appear[0].looped);

    // Every step leaves a taller gap below and a wider one above.
    uint16_t source[1024];
    for (int i = 0; i < 1024; ++i) source[i] = uint16_t(i + 1);
    int previous = 0;
    for (int step = 0; step < 5; ++step) {
        const auto map = Shutters::draw(source, step, 17);
        int covered = 0;
        for (auto tile : map) covered += tile != 0;
        assert(covered > previous);
        previous = covered;
    }
    assert(Shutters::draw(source, 4, 17) == Shutters::draw(source, 9, 17));
}

#ifdef REFERENCE_TEST
// Writes part, model and clip count, then file, loop flag and rate per clip.
extern "C" int machineModelsFor(int stage, int* out) {
    const int* start = out;
    for (const auto& entry : machineModels(MachineStage(stage))) {
        *out++ = int(entry.part);
        *out++ = entry.model;
        *out++ = int(entry.clips.size());
        for (const auto& clip : entry.clips) {
            *out++ = clip.file;
            *out++ = clip.looped;
            *out++ = clip.rate;
        }
    }
    return int(out - start);
}
extern "C" void fossilModelFor(int fossil, int* out) {
    const auto model = FossilModel::of(uint16_t(fossil));
    out[0] = model.model, out[1] = model.texture, out[2] = FossilModel::pitch, out[3] = FossilModel::scale;
    std::memcpy(out + 4, &FossilModel::position, 12);
}
// Model and texture, then track, file, clip number, loop flag and rate per clip.
extern "C" int awakenedSpectrobe(const uint8_t* record, int color, int pose, int* out) {
    const int* start = out;
    const AwakenedSpectrobe spectrobe{{record, 200}};
    *out++ = spectrobe.model();
    *out++ = spectrobe.texture(unsigned(color));
    for (const auto& clip : spectrobe.clips(AwakenedSpectrobe::Pose(pose)))
        for (int value : {int(clip.track), int(clip.file), int(clip.number), int(clip.looped), int(clip.rate)}) *out++ = value;
    return int(out - start);
}
extern "C" int awakenedSpecies(int fossil) { return AwakenedSpectrobe::species(uint16_t(fossil)); }
extern "C" void followLocators(const JointPlace* joint, Vector3* out) {
    out[0] = fossilPosition(*joint);
    const auto camera = PathCamera::at(*joint);
    out[1] = camera.eye, out[2] = camera.target, out[3] = camera.up;
}
extern "C" int awakeningCheck(int stored, int flag, int milestone) {
    map::Save save;
    save.setFlag(626, flag);
    save.milestones[0] = uint8_t(milestone);
    return int(checkAwakening(save, unsigned(stored)));
}
// Clip lengths come from the test: 0 for a clip that the file does not have.
extern "C" AwakeningStage* stageCreate(int (*length)(int, int), const uint8_t* (*record)(int)) {
    auto* stage = new AwakeningStage;
    stage->files.clipLength = [=](uint16_t file, int clip) -> std::optional<uint16_t> {
        if (const int frames = length(file, clip)) return uint16_t(frames);
        return {};
    };
    stage->files.modelRecord = [=](uint16_t species) { return Bytes{record(species), 200}; };
    return stage;
}
extern "C" void stageDestroy(AwakeningStage* stage) { delete stage; }
extern "C" void stageRun(AwakeningStage* stage, int operation, int fossil, int color) {
    using Pose = AwakenedSpectrobe::Pose;
    switch (operation) {
    case 0: stage->show(MachineStage::carousel); break;
    case 1: stage->placeFossil(uint16_t(fossil)); break;
    case 2: stage->show(MachineStage::opening); break;
    case 3: stage->startListening(); break;
    case 4: stage->show(MachineStage::reveal, MachinePart::laser); break;
    case 5: stage->part(MachinePart::fossilPath).reset(); break;
    case 6: stage->show(MachineStage::reveal, MachinePart::setup); break;
    case 7: stage->part(MachinePart::setup).reset(); break;
    case 8: stage->fossil.reset(); break;
    case 9: stage->loadSpectrobe(uint16_t(fossil), unsigned(color)); break;
    case 10: stage->pose(Pose::appear); break;
    case 11: stage->pose(Pose::stand); break;
    case 12: stage->hideMachine(); break;
    case 13: stage->part(MachinePart::laser).reset(); break;
    case 14: stage->raiseFossil(); break;
    case 15: stage->spectrobe.reset(); break;
    case 16: stage->advance(); break;
    }
}
// For every model on the stage: its place (8 fossil, 9 Spectrobe), file,
// texture, position and clips, each with file, frame, length and end flag.
extern "C" int stageRead(const AwakeningStage* stage, int* out) {
    const int* start = out;
    auto write = [&](int place, const std::optional<AwakeningStage::Model>& model) {
        if (!model) return;
        for (int value : {place, int(model->file), int(model->texture), int(model->position.x), int(model->position.y),
                          int(model->position.z), int(model->clips.size())}) *out++ = value;
        for (const auto& clip : model->clips)
            for (int value : {int(clip.file), clip.track.frame, int(clip.track.length), int(clip.track.finished)}) *out++ = value;
    };
    for (int i = 0; i < 8; ++i) write(i, stage->machine[unsigned(i)]);
    write(8, stage->fossil);
    write(9, stage->spectrobe);
    return int(out - start);
}
extern "C" void drawShutters(const uint16_t* source, int step, int lowerEdge, uint16_t* out) {
    const auto map = Shutters::draw(source, step, lowerEdge);
    std::memcpy(out, map.data(), sizeof map);
}
#endif

} // namespace awakening_models_test
