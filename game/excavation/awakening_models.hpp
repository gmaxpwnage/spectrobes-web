#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "../core/geometry.hpp"
#include "../map/transition.hpp"
#include "../core/resources.hpp"

// The machine that awakens fossils (ASUE, ARM9 overlay 5). File numbers are
// entries of PackData/_out.pck, and the comments give the names inside them.
namespace spectrobes::excavation {

struct MachineClip {
    uint16_t file = 0;
    bool looped = false;
    int32_t rate = 2048; // Half a frame per tick.
};

enum class MachinePart { backWheel, frontWheel, laser, room, cameraPath, fossilPath, tube, setup };

struct MachineModel {
    MachinePart part{};
    uint16_t model = 0; // 0 keeps the model and replaces its clips.
    std::vector<MachineClip> clips;
};

enum class MachineStage { carousel, opening, listening, reveal };

// The laser and the room start again with other clips at every stage.
inline std::vector<MachineModel> machineModels(MachineStage stage) {
    using Part = MachinePart;
    switch (stage) {
    case MachineStage::carousel: // 020A7120
        return {
            {Part::tube, 0x49F, {{0x48F, true, 4096}}},              // kks_turo
        };
    case MachineStage::opening: // 020A6A6C, once a fossil is chosen
        return {
            {Part::backWheel, 0x496, {{0x479, true}}},               // kks_bg_wakka
            {Part::frontWheel, 0x49A, {{0x47D, true}}},              // kks_g_wakka
            {Part::laser, 0x493, {{0x476}, {0x484}}},                // kakusei_laser_1
            {Part::room, 0x49B, {{0x47E}, {0x48C}, {0x487}}},        // kks_main_room01
            {Part::cameraPath, 0x497, {{0x47A}}},                    // kks_camera
            {Part::fossilPath, 0x498, {{0x47B}}},                    // kks_fossil_01
        };
    case MachineStage::listening: // 020A62B8 and 020A66EC; the camera path ends
        return {
            {Part::laser, 0, {{0x477, true}, {0x48A, true}, {0x485, true}}}, // kakusei_laser_2
            {Part::room, 0x49C, {{0x47F, true}}},                    // kks_main_room02
            {Part::fossilPath, 0x499, {{0x47C, true}}},              // kks_fossil_02
        };
    case MachineStage::reveal: // 020A6050 and 020A3404
        return {
            {Part::laser, 0, {{0x478, true}, {0x48B, true}, {0x486, true}, {0x491, true}}}, // kakusei_laser_3
            {Part::setup, 0x492, {{0x475}, {0x490}, {0x483}}},       // Kakusei_Setup
        };
    }
    return {};
}

// 020A5D50. Fossils 501 to 522 are S001_stone to S022_stone, each with its own
// texture file.
struct FossilModel {
    static constexpr uint16_t firstFossil = 501, fossilCount = 22;
    static constexpr uint16_t pitch = 0xBFF4;
    static constexpr int32_t scale = 512;
    static constexpr Vector3 position{0, 0x4CC, 43 * 4096};

    uint16_t model = 0, texture = 0;

    static FossilModel of(uint16_t fossil) {
        const auto index = uint16_t(fossil - firstFossil);
        return {uint16_t(0x45F + index), uint16_t(0x449 + index)};
    }
};

// The Spectrobe that wakes up. `record` is its 200-byte model record, the same
// one that battles use: model, textures by color, four clip files at +16, and
// from +24 a row of four clip numbers for every animation.
struct AwakenedSpectrobe {
    enum class Pose { appear = 6, stand = 3 };
    struct Clip {
        unsigned track = 0;
        uint16_t file = 0;
        int16_t number = 0; // Negative numbers select a neutral pose.
        bool looped = false;
        int32_t rate = 2048;
    };

    static constexpr int32_t scale = 512;
    static constexpr Vector3 hidden{0, 0x144CC, 0}; // 20 units above the stage
    static constexpr Vector3 position{0, 0x4CC, 0};

    Bytes record;

    static uint16_t species(uint16_t fossil) { return uint16_t(fossil - 500); }

    // 020A31E4. The model waits out of sight until it appears.
    uint16_t model() const { return record.half(0); }
    uint16_t texture(unsigned color) const { return record.half(2 + 2 * color); }

    // 020A30CC plays the appearance once. 020A2F68 replaces it with the
    // standing animation, which repeats.
    std::vector<Clip> clips(Pose pose) const {
        std::vector<Clip> result;
        for (unsigned track = 0; track < 4; ++track)
            if (const auto file = record.half(16 + 2 * track))
                result.push_back({track, file, int16_t(record.half(24 + 8 * unsigned(pose) + 2 * track)), pose == Pose::stand});
        return result;
    }
};

// A joint after its model has been posed, as three axes and an origin.
struct JointPlace {
    Vector3 x{}, y{}, z{}, origin{};
};

// 020A75A4. The fossil hangs from the joint "fossil_locator" of its path.
inline Vector3 fossilPosition(const JointPlace& locator) {
    return {locator.origin.x, locator.origin.y - 2048, locator.origin.z};
}

// 020A7620. The camera sits in "camera_locator" and looks along its z axis.
struct PathCamera {
    Vector3 eye{}, target{}, up{};

    static PathCamera at(const JointPlace& locator) {
        const auto& o = locator.origin;
        return {o, {o.x - locator.z.x, o.y - locator.z.y, o.z - locator.z.z}, normalizedVector(locator.y)};
    }
};

// 020A8804. A Spectrobe needs a free place in the storage of 256. Flag 626
// also stops the machine until the milestone at save+0x58 is set.
enum class AwakeningCheck { storageFull, locked, ready };
inline AwakeningCheck checkAwakening(const map::Save& save, unsigned storedSpectrobes) {
    if (storedSpectrobes >= 256) return AwakeningCheck::storageFull;
    if (save.flag(626) && !save.milestones[0]) return AwakeningCheck::locked;
    return AwakeningCheck::ready;
}

// 020AF254, 020AF3DC, 020AF5B4, 020AF73C and 020AF914. Shutters uncover the screen. The
// source holds them closed: two upper halves in rows 0 to 10 and the lower one
// from row 17. Each step moves the halves apart by one cell and the lower one
// by two. The listening screen starts the lower shutter at row 17, the
// selection screen at row 18. The naming screen starts it at row 19, and the
// upper halves two rows higher.
struct Shutters {
    static constexpr int width = 32, height = 24, lastStep = 4;
    using Map = std::array<uint16_t, width * height>;

    // `source` has 32 rows of 32 tiles.
    static Map draw(const uint16_t* source, int step, int lowerEdge, int upperEdge = 6) {
        Map map{};
        const int open = step < lastStep ? step : lastStep;
        auto copy = [&](int row, int column, int fromRow, int fromColumn) {
            map[row * width + column] = source[fromRow * width + fromColumn];
        };
        for (int row = lowerEdge - 2 * open, from = 17; row < height; ++row, ++from)
            for (int column = 0; column < width; ++column) copy(row, column, from, column);
        for (int row = open + upperEdge, from = 10; row >= 0; --row, --from) {
            for (int column = open + 11, tile = 15; column >= 0; --column, --tile) copy(row, column, from, tile);
            for (int column = 20 - open, tile = 16; column < width; ++column, ++tile) copy(row, column, from, tile);
        }
        return map;
    }
};

} // namespace spectrobes::excavation
