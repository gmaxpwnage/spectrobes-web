// The save file on the backup chip: writing, switching between the halves, reading back and damage.
#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/save/save_file.hpp"

namespace save_file_test {
struct MemoryChip {
    uint8_t* data;
    uint32_t bytes;
    uint64_t now;
    int failAt = -1, operations = 0; // The operation with this number fails, if the game looks at its outcome.
    bool fails() { return operations++ == failAt; }
    uint32_t size() const { return bytes; }
    uint64_t clock() const { return now; }
    bool identify() { return !fails(); }
    bool read(uint32_t at, uint8_t* to, uint32_t count) {
        const uint32_t place = at % (bytes / 2);
        const bool checked = !place || place >= 0x5B4 || (place >= 12 && count > 3);
        if (fails() && checked) return false;
        std::memcpy(to, data + at, count);
        return true;
    }
    bool write(uint32_t at, const uint8_t* from, uint32_t count) {
        if (fails()) return false;
        std::memcpy(data + at, from, count);
        return true;
    }
};

inline void testSaveFile() {
    using namespace spectrobes::save_file;
    std::vector<uint8_t> memory(0x10000, 0xFF), state(0x1C6C), records(256 * 64);
    MemoryChip chip{memory.data(), 0x10000, 1000};
    Session session;
    auto run = [&](Job job, uint32_t* seconds = nullptr) {
        Result r;
        int polls = 0;
        do r = session.poll(job, chip, state.data(), seconds); while (r == Result::none && ++polls < 2000);
        return r;
    };
    session.beginLoad();
    assert(run(Job::checkMagic) == Result::damaged); // an empty chip
    for (std::size_t i = 0; i < records.size(); ++i) records[i] = uint8_t(i * 7);
    state[0x12E4] = 42;
    std::memset(&state[lastClockAt], 0xFF, 8); // Before the first save the time played starts at 0.
    session.beginSave(records.data(), 0, 4);
    assert(run(Job::create) == Result::done);
    assert(memory[currentAt] == 0 && !std::memcmp(&memory[0], &memory[0x8000], 4) && memory[0] == 0xA4);
    assert(!std::memcmp(&memory[8], &memory[0x8008], 0x45F6 - 8));

    // An ordinary save goes to the other half. If the power fails, the old one stays current.
    state[0x12E4] = 43;
    chip.now = 1060;
    session.beginSave(nullptr, 128, 0);
    assert(run(Job::save) == Result::done && memory[currentAt] == 1 && memory[progressAt] == 42 && memory[0x8000 + progressAt] == 43);
    state[0x12E4] = 44;
    session.beginSave(nullptr, 128, 0);
    for (int i = 0; i < 6; ++i) assert(session.poll(Job::save, chip, state.data()) == Result::none);
    uint32_t seconds = 0;
    session = {};
    session.beginLoad();
    assert(run(Job::readTitle, &seconds) == Result::done && seconds == 60);
    session.beginLoad();
    const auto all = run(Job::readAll);
    assert(all == Result::done);
    assert(state[0x12E4] == 43);
    assert(session.boxes.size() == boxesSize && !std::memcmp(session.boxes.data(), records.data(), records.size()));

    // If the chip reports an error, the game switches to the incomplete save all the same.
    state[0x12E4] = 45;
    session.beginSave(nullptr, 128, 0);
    chip.operations = 0, chip.failAt = 7;
    assert(run(Job::save) == Result::damaged && memory[currentAt] == 0);
    chip.failAt = -1;
    session.beginLoad();
    assert(run(Job::readProgress) == Result::damaged);
    memory[currentAt] = 1;

    // Damage in the current half is found, and the whole other half does not help.
    memory[0x8000 + progressAt + 100] ^= 1;
    session.beginLoad();
    assert(run(Job::readProgress) == Result::damaged);
    memory[2] ^= 1;
    session = {};
    session.beginLoad();
    assert(run(Job::checkMagic) == Result::otherVersion);
}
} // namespace save_file_test

#ifdef REFERENCE_TEST
namespace save_file_test {
inline spectrobes::save_file::Session session;
}
// what: 0 a new session object, 1 beginLoad, 2 beginSave, 3 poll. out: result, the fields and the flags.
// Returns the size of the block, 0 without one. `failAt` is the reading that fails.
extern "C" int saveFileBlock(const uint8_t* data, int index, int failAt, uint8_t* out) {
    using namespace spectrobes::save_file;
    struct Reader {
        const uint8_t* data;
        int left;
        uint32_t size() const { return 0x10000; }
        bool read(uint32_t address, uint8_t* to, uint32_t count) {
            if (!left--) return false;
            std::memcpy(to, data + address, count);
            return true;
        }
    } chip{data, failAt};
    const auto block = readBlock(chip, blocks[unsigned(index)]);
    std::copy(block.begin(), block.end(), out);
    return int(block.size());
}
extern "C" void saveFileStep(int what, int job, uint8_t* chipData, uint64_t now, int failAt, int* operations, uint8_t* state,
                             const uint8_t* boxes, uint32_t piece, uint32_t measure, uint32_t* seconds, uint32_t* out, uint8_t* taken) {
    using namespace spectrobes::save_file;
    auto& s = save_file_test::session;
    out[0] = 0;
    if (what == 0) s = {};
    if (what == 1) s.beginLoad();
    if (what == 2) s.beginSave(boxes, piece, measure);
    if (what == 3) {
        save_file_test::MemoryChip chip{chipData, 0x10000, now, failAt, *operations};
        out[0] = uint32_t(s.poll(Job(job), chip, state, seconds));
        *operations = chip.operations;
        if (!s.boxes.empty()) std::memcpy(taken, s.boxes.data(), s.boxes.size());
    }
    const uint32_t values[]{s.length, s.address, s.cursor, s.count, s.flags(), uint32_t(s.result), s.step, s.current, s.piece, s.written, s.total, s.open};
    std::memcpy(out + 1, values, sizeof values);
}
#endif
