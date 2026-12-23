#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

// The save file on the card's backup chip (resident code, 02013D6C to 0201678C).
//
//   0      the magic number and the version
//   4      a word: bit 0 tells which copy of the progress is current, bit 1 which copy of the boxes
//   8      seconds played
//   C      the progress: 5A6 bytes and a checksum
//   5B4    the boxes: 256 Spectrobes of 64 bytes and a checksum
//   45B6   the options: 72 bytes without a checksum
//
// The second half of the chip has the same layout. A save goes to the half that is not current, and the word at 4 is
// changed last, so that the old save stays current if the power fails. (After an error of the chip the game changes the word all the
// same.) Each call of a poll moves one piece of the file.
namespace spectrobes::save_file {

constexpr uint16_t magic = 0x8CA4, version = 0x19F1;
constexpr uint32_t currentAt = 4, secondsAt = 8, progressAt = 0xC, boxesAt = 0x5B4, optionsAt = 0x45B6;
constexpr uint32_t progressSize = 0x5A8, boxesSize = 0x4002, optionsSize = 0x48;
constexpr uint32_t longestPlay = 0x36EE44; // 999 hours and 59 minutes

// 02014560 and 02015D44: the parts of the game's state that make up the progress, one after the other in the file.
struct Field { uint16_t offset, size; };
constexpr std::array<Field, 37> progressFields{{
    {0x12E4, 4}, {0x12E8, 0x18C}, {0x1474, 2}, {0x1478, 0x8C}, {0x1504, 0x40}, {0x1544, 8}, {0x154C, 8},
    {0x1554, 32}, {0x1574, 8}, {0x157C, 12}, {0x1588, 12}, {0x1598, 48}, {0x874, 2}, {0x10EE, 2}, {8, 0x50},
    {0x15C8, 52}, {0x15FC, 4}, {0x1124, 0x1C0}, {0x1600, 4}, {0x58, 1}, {0x59, 1}, {0x5A, 1}, {0x5B, 1}, {0x5C, 1},
    {0x1B7D, 7}, {0x1B84, 28}, {0x1604, 28}, {0x1620, 20}, {0x10F4, 3}, {0x10F7, 1}, {0x1638, 1}, {0x1639, 1},
    {4, 2}, {0x1C08, 16}, {0x1C18, 4}, {0x1C04, 2}, {6, 2},
}};

// Offsets in the game's state
constexpr uint32_t busyAt = 0x1114, lastClockAt = 0x1118, versionAt = 0x1476, titlePlaceAt = 0x1634,
                   titleByteAt = 0x1638, optionsWordAt = 0x1594, optionsNamesAt = 0x1C20, languageAt = 0x1C60;

// The sum of the big-endian halfwords with its carries added back in, as in an IP header
inline uint16_t sum(const uint8_t* data, uint32_t size) {
    uint32_t total = 0;
    for (uint32_t i = 0; i < size; i += 2) total += data[i] << 8 | data[i + 1];
    while (total >> 16) total = (total & 0xFFFF) + (total >> 16);
    return uint16_t(total);
}

// 02016648. The last two bytes are the complement of the sum of the others.
inline void seal(std::vector<uint8_t>& block) {
    const auto end = block.size() - 2;
    const uint16_t check = uint16_t(~sum(block.data(), uint32_t(end)));
    block[end] = uint8_t(check >> 8);
    block[end + 1] = uint8_t(check);
}

// 02014D28
inline bool intact(const std::vector<uint8_t>& block) { return sum(block.data(), uint32_t(block.size())) == 0xFFFF; }

inline std::vector<uint8_t> packProgress(const uint8_t* state) {
    std::vector<uint8_t> block(progressSize);
    uint32_t at = 0;
    for (const auto& field : progressFields) {
        std::memcpy(&block[at], state + field.offset, field.size);
        at += field.size;
    }
    seal(block);
    return block;
}

inline void unpackProgress(const std::vector<uint8_t>& block, uint8_t* state) {
    uint32_t at = 0;
    for (const auto& field : progressFields) {
        std::memcpy(state + field.offset, &block[at], field.size);
        at += field.size;
    }
}

// 02075320: what can be read by itself. Only the last one is, by the incubator (overlay 2, 02098388), when it finds no
// boxes in memory. The routines that would write such a block (02013260 and 020131A8) are never started.
struct Block { uint32_t address, size; bool checked; };
constexpr std::array<Block, 4> blocks{{{0, 2, false}, {secondsAt, 4, false}, {optionsAt, 4, false}, {boxesAt, boxesSize, true}}};

// 02012E6C, for a chip that answers. If the checksum is wrong, the same block of the second half is tried. The word at
// 4 plays no part: a good first half is taken even if the second is the current one.
// Returns nothing after an error of the chip or if both are damaged.
template <class Chip>
std::vector<uint8_t> readBlock(Chip& chip, const Block& block) {
    std::vector<uint8_t> data(block.size);
    for (uint32_t half = 0; half < 2; ++half) {
        if (!chip.read(block.address + half * (chip.size() / 2), data.data(), block.size)) break;
        if (!block.checked || intact(data)) return data;
    }
    return {};
}

enum class Result : uint32_t {
    none, done,
    noChip,  // The chip does not answer.
    damaged, // It fails, or a checksum or the magic number is wrong.
    otherVersion,
};

// What a session does, one entry point each
enum class Job {
    checkMagic,   // 02013D6C
    readOptions,  // 02013EE0
    readTitle,    // 02014048: the seconds played and what else the title screen shows
    readBoxes,    // 020142A8
    readProgress, // 02014304
    readAll,      // 0201436C: the progress, then the boxes
    save,         // 0201541C: the progress
    saveAll,      // 02015490: with the boxes
    saveOptions,  // 020153B8
    create,       // 02015258: a new file, everything into both halves
};

// `Chip` has size(), identify(), read(address, data, count) and write(address, data, count), which return whether they
// worked, and clock(), the seconds since 2000.
class Session {
public:
    // 02015200
    void beginLoad() {
        last = second = false;
        everything = true;
        piece = 0x200;
        step = 0;
        boxesNext = false;
    }

    // 020165B0. `boxes` are the 256 records for saveAll and create. `measure` picks the length of the progress bar:
    // 0 progress, 1 with the boxes, 2 the options in both halves, 3 the magic number, 4 a new file.
    void beginSave(const uint8_t* boxes, uint32_t bytesPerStep, unsigned measure) {
        last = second = once = switched = progressSecond = boxesSecond = false;
        source = boxes;
        current = 0;
        piece = bytesPerStep ? std::clamp<uint32_t>(bytesPerStep, 32, 256) : 128;
        step = 0;
        optionsNext = false;
        fresh = false;
        withBoxes = false;
        static constexpr uint32_t lengths[]{0x5A8, 0x45AA, 0x90, 8, 0x8BEC}; // 02016734
        if (measure < 5) {
            total = lengths[measure];
            written = 0;
        }
    }

    // Returns none until the job is over. `state` is the game's state, the block of 1C6C bytes. `seconds` gets the time
    // played for readTitle.
    template <class Chip>
    Result poll(Job job, Chip& chip, uint8_t* state, uint32_t* seconds = nullptr) {
        put32(state + busyAt, 1);
        switch (job) {
        case Job::checkMagic: load(chip, state, &Session::openMagic<Chip>, Take::magic, seconds); break;
        case Job::readOptions: load(chip, state, &Session::openOptions<Chip>, Take::options, seconds); break;
        case Job::readTitle:
            if (step == 0) openTitle(chip, state);
            else load(chip, state, static_cast<void (Session::*)(Chip&)>(nullptr), Take::title, seconds);
            break;
        case Job::readBoxes: load(chip, state, &Session::openBoxes<Chip>, Take::boxes, seconds); break;
        case Job::readProgress:
            everything = false;
            load(chip, state, &Session::openProgress<Chip>, Take::progress, seconds);
            break;
        case Job::readAll:
            if (boxesNext) load(chip, state, &Session::openBoxes<Chip>, Take::boxes, seconds);
            else load(chip, state, &Session::openProgress<Chip>, Take::progress, seconds);
            break;
        case Job::save:
            fresh = false; withBoxes = false; flagsKept = false;
            store(chip, state, Plan::progress);
            break;
        case Job::saveAll:
            fresh = false; withBoxes = true; flagsKept = false;
            store(chip, state, Plan::progressAndBoxes);
            break;
        case Job::saveOptions:
            fresh = false; withBoxes = false; flagsKept = true;
            store(chip, state, Plan::options);
            break;
        case Job::create:
            fresh = true; withBoxes = false; flagsKept = false;
            store(chip, state, optionsNext ? Plan::optionsAndMagic : Plan::progressAndBoxes);
            break;
        }
        return open ? Result::none : result;
    }

    // Boxes that were read. The game keeps the block and points save+1120 at it.
    std::vector<uint8_t> boxes;

    uint32_t length = 0, address = 0;
    uint32_t cursor = 0; // From the start of the block, plus half the chip for the second copy
    uint32_t count = 0;  // Bytes in this step
    uint32_t current = 0; // The word for address 4
    uint32_t written = 0, total = 0;
    uint32_t piece = 0;
    Result result = Result::none;
    uint8_t step = 0;
    bool last = false, once = false, second = false, switched = false;
    bool progressSecond = false, boxesSecond = false, everything = false;
    bool open = false; // A block is in memory.
    bool boxesNext = false, optionsNext = false;

    // The flags as the game packs them
    uint32_t flags() const {
        return last | once << 1 | second << 2 | switched << 3 | progressSecond << 4 | boxesSecond << 5 |
               everything << 6;
    }

private:
    enum class Take { magic, options, title, progress, boxes };
    enum class Plan { progress, progressAndBoxes, options, optionsAndMagic };

    const uint8_t* source = nullptr;
    std::vector<uint8_t> block;
    bool fresh = false, withBoxes = false, flagsKept = false;

    static void put32(uint8_t* to, uint32_t value) {
        for (int i = 0; i < 4; ++i) to[i] = uint8_t(value >> 8 * i);
    }
    static uint32_t get32(const uint8_t* from) {
        return from[0] | from[1] << 8 | from[2] << 16 | uint32_t(from[3]) << 24;
    }

    void fail(Result why) {
        result = why;
        step = 4;
    }

    // 020164BC. A new file starts as if its first copies were current.
    template <class Chip>
    bool identify(Chip& chip) {
        uint8_t word[4]{};
        const bool found = chip.identify();
        if (found) chip.read(currentAt, word, 4);
        else result = Result::noChip;
        progressSecond = !fresh && (word[0] & 1);
        boxesSecond = !fresh && (word[0] & 2);
        if (!found) step = 4;
        return found;
    }

    void allocate(uint32_t size, uint32_t at) {
        length = size;
        address = at;
        block.assign(size, 0);
        open = true;
    }

    void release() {
        block.clear();
        open = false;
    }

    // Reading

    template <class Chip>
    void openHalf(Chip& chip, uint32_t size, uint32_t at, bool half) {
        allocate(size, at);
        second = half;
        cursor = half ? chip.size() / 2 : 0;
        last = switched = false;
        once = true;
        step = 1;
    }

    void openFirst(uint32_t size, uint32_t at) {
        allocate(size, at);
        cursor = 0;
        last = second = once = switched = false;
        step = 1;
    }

    template <class Chip> void openMagic(Chip& chip) { if (identify(chip)) openFirst(4, 0); }        // 02013E40
    template <class Chip> void openOptions(Chip& chip) { if (identify(chip)) openFirst(72, optionsAt); } // 02013FAC
    template <class Chip> void openProgress(Chip& chip) { // 02015120
        if (identify(chip)) openHalf(chip, progressSize, progressAt, progressSecond);
    }
    template <class Chip> void openBoxes(Chip& chip) { // 02015038
        if (identify(chip)) openHalf(chip, boxesSize, boxesAt, boxesSecond);
    }
    template <class Chip> void openTitle(Chip& chip, uint8_t* state) { // 020140DC
        if (!identify(chip)) return;
        const uint32_t half = progressSecond ? chip.size() / 2 : 0;
        chip.read(half + progressAt + 0x2DE, state + titlePlaceAt, 2); // The place, save+874
        chip.read(half + progressAt + 0x58A, state + titleByteAt, 1);
        openHalf(chip, 4, secondsAt, progressSecond);
    }

    // 02014E24. The end flips `second` and `switched`, as if to try the other copy, but nothing reads it again.
    template <class Chip>
    void readPiece(Chip& chip) {
        const uint32_t base = second ? chip.size() / 2 : 0;
        measure(base);
        if (!chip.read(cursor + address, &block[cursor - base], count)) return fail(Result::damaged);
        cursor += count;
        if (!last) return;
        cursor = 0;
        last = false;
        second = !second;
        switched = !switched;
        step = 2;
    }

    void measure(uint32_t base) {
        last = cursor + piece >= base + length;
        count = last ? base + length - cursor : piece;
    }

    // 020143F0
    void finishLoad(uint8_t* state) {
        release();
        put32(state + busyAt, 0);
        step = 0;
    }

    template <class Chip>
    void load(Chip& chip, uint8_t* state, void (Session::*start)(Chip&), Take take, uint32_t* seconds) {
        switch (step) {
        case 0: (this->*start)(chip); break;
        case 1: readPiece(chip); break;
        case 2:
            if ((take == Take::progress || take == Take::boxes) && !intact(block)) return fail(Result::damaged);
            result = Result::done; // 020167E0
            step = 3;
            break;
        case 3: deliver(chip, state, take, seconds); break;
        case 4: finishLoad(state); break;
        }
    }

    template <class Chip>
    void deliver(Chip& chip, uint8_t* state, Take take, uint32_t* seconds) {
        switch (take) {
        case Take::magic: // 02013DC8
            state[versionAt] = block[2];
            state[versionAt + 1] = block[3];
            if ((block[0] | block[1] << 8) != magic) result = Result::damaged;
            else if ((block[2] | block[3] << 8) != version) result = Result::otherVersion;
            finishLoad(state);
            break;
        case Take::options: // 02013F3C. The language at the end is left out.
            std::memcpy(state + optionsWordAt, &block[0], 4);
            std::memcpy(state + optionsNamesAt, &block[4], 64);
            step = 4;
            break;
        case Take::title: // 020140A0
            if (seconds) *seconds = get32(block.data());
            finishLoad(state);
            break;
        case Take::boxes: // 02014448
            boxes = block;
            finishLoad(state);
            break;
        case Take::progress: // 02014560
            unpackProgress(block, state);
            step = 4;
            if (!everything) break;
            release();
            beginLoad();
            boxesNext = true;
            openBoxes(chip);
            break;
        }
    }

    // Writing

    template <class Chip>
    void aim(Chip& chip, bool currentSecond, uint32_t mark) {
        switched = false;
        once = !fresh;
        second = !fresh && !currentSecond;
        cursor = second ? chip.size() / 2 : 0;
        if (second) current |= mark;
    }

    // 02015A18. The time since the last save or load is added to the seconds played first.
    template <class Chip>
    void storeProgress(Chip& chip, uint8_t* state) {
        if (!identify(chip)) return;
        const uint32_t half = chip.size() / 2;
        uint8_t word[4]{};
        chip.read(secondsAt + (progressSecond ? half : 0), word, 4);
        const uint64_t now = chip.clock();
        const int64_t before = int64_t(get32(state + lastClockAt) | uint64_t(get32(state + lastClockAt + 4)) << 32);
        uint32_t played = 0;
        if (before >= 0) played = std::min(get32(word) + uint32_t(now) - uint32_t(before), longestPlay);
        put32(word, played);
        put32(state + lastClockAt, uint32_t(now));
        put32(state + lastClockAt + 4, uint32_t(now >> 32));
        second = !progressSecond;
        length = 4;
        address = secondsAt + (second ? half : 0);
        do {
            address = secondsAt + (second ? half : 0);
            if (!chip.write(address, word, 4)) return fail(Result::damaged);
            second = !second;
        } while (fresh && !second);
        allocate(progressSize, progressAt);
        block = packProgress(state);
        aim(chip, progressSecond, 1);
        step = 1;
    }

    // 020156E8
    template <class Chip>
    void storeBoxes(Chip& chip) {
        allocate(boxesSize, boxesAt);
        std::memcpy(block.data(), source, boxesSize - 2);
        seal(block);
        aim(chip, boxesSecond, 2);
        last = false;
        step = 3;
    }

    // 020155BC
    template <class Chip>
    void storeOptions(Chip& chip, const uint8_t* state) {
        if (!identify(chip)) return;
        openFirst(optionsSize, optionsAt);
        std::memcpy(&block[0], state + optionsWordAt, 4);
        std::memcpy(&block[4], state + optionsNamesAt, 64);
        std::memcpy(&block[68], state + languageAt, 4);
    }

    // 020152EC. The magic number comes last, so that an interrupted new file does not count as one.
    void storeMagic() {
        openFirst(4, 0);
        block = {uint8_t(magic & 0xFF), magic >> 8, uint8_t(version & 0xFF), version >> 8};
        step = 3;
    }

    // 02015810. What does not switch between copies is written to both.
    template <class Chip>
    void writePiece(Chip& chip) {
        const uint32_t base = second ? chip.size() / 2 : 0;
        measure(base);
        if (!chip.write(cursor + address, &block[cursor - base], count)) return fail(Result::damaged);
        cursor += count;
        written += count;
        if (!last) return;
        if (second || once) {
            result = Result::done;
            ++step;
            return;
        }
        last = false;
        second = true;
        cursor = chip.size() / 2;
    }

    // 020154F0 and 020163F0
    template <class Chip>
    void finishSave(Chip& chip, uint8_t* state) {
        release();
        put32(state + busyAt, 0);
        step = 0;
        const bool firstPart = fresh && !optionsNext;
        if (!flagsKept && (!fresh || firstPart)) {
            // The boxes stay where they were. The game shifts -1 to the left, so all bits above are set as well.
            if (!withBoxes && !fresh && boxesSecond) current |= 0xFFFFFFFE;
            uint8_t word[4];
            put32(word, current);
            if (!chip.write(currentAt, word, 4)) fail(Result::damaged);
        }
        if (!firstPart) return;
        beginSave(nullptr, piece, 5);
        storeOptions(chip, state);
        optionsNext = true;
    }

    template <class Chip>
    void store(Chip& chip, uint8_t* state, Plan plan) {
        switch (step) {
        case 0:
            if (plan == Plan::progress || plan == Plan::progressAndBoxes) storeProgress(chip, state);
            else storeOptions(chip, state);
            break;
        case 2:
            if (plan == Plan::progressAndBoxes) storeBoxes(chip);
            else if (plan == Plan::optionsAndMagic) storeMagic();
            else step = 4; // 0201547C
            break;
        case 1:
        case 3: writePiece(chip); break;
        case 4: finishSave(chip, state); break;
        }
    }
};

} // namespace spectrobes::save_file
