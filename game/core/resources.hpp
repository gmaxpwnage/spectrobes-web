#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace spectrobes {

// All offsets in the cartridge resource formats are little endian. Views
// borrow their data from the caller and never assume native alignment.
struct Bytes {
    const uint8_t* data = nullptr;
    size_t size = 0;

    bool contains(size_t start, size_t count) const {
        return data && start <= size && count <= size - start;
    }

    Bytes slice(size_t start, size_t count) const {
        if (!contains(start, count)) return {};
        return {data + start, count};
    }

    uint16_t half(size_t offset) const {
        if (!contains(offset, 2)) return 0;
        return data[offset] | (data[offset+1] << 8);
    }

    uint32_t word(size_t offset) const {
        if (!contains(offset, 4)) return 0;
        return half(offset) | uint32_t(half(offset+2)) << 16;
    }
};

// 0201E184. PackData/_out.pck has no embedded index. Consecutive
// offsets in the main ARM9 section delimit the stored bytes of each file.
struct Pack {
    Bytes offsets, payload;

    Bytes entry(unsigned id) const {
        if (offsets.size < 8 || id >= offsets.size/4 - 1) return {};
        const auto begin = offsets.word(id*4);
        const auto end = offsets.word(id*4+4);
        return end > begin ? payload.slice(begin, end-begin) : Bytes{};
    }
};

// Apl_Kan files use nested "pack" directories. Offsets are relative
// to the directory at +32. Entry zero holds the subfile count.
inline Bytes fieldEntry(Bytes file, unsigned index) {
    if (file.word(0) != 0x6B636170 || !file.contains(32, 8)) return {};
    const auto directory = file.slice(32, file.size-32);
    if (index >= directory.word(0)/8 || !directory.contains(index*8, 8)) return {};
    return directory.slice(directory.word(index*8), directory.word(index*8+4));
}

// 020069E4 selects a decoder from the high nibble. Ultimate animations
// use LZ10. Backreferences may overlap the growing output.
inline std::optional<std::vector<uint8_t>> unpackLz10(Bytes input) {
    if (!input.contains(0, 4) || input.data[0] != 0x10) return {};
    const size_t length = input.word(0) >> 8;
    if (!length || (length+8)/9 > input.size-4) return {};
    std::vector<uint8_t> output;
    output.reserve(length);
    size_t pos = 4;
    while (output.size() < length) {
        if (!input.contains(pos, 1)) return {};
        const unsigned flags = input.data[pos++];
        for (unsigned bit = 128; bit && output.size() < length; bit >>= 1) {
            if (!(flags & bit)) {
                if (!input.contains(pos, 1)) return {};
                output.push_back(input.data[pos++]);
                continue;
            }
            if (!input.contains(pos, 2)) return {};
            const unsigned pair = (input.data[pos] << 8) | input.data[pos+1];
            pos += 2;
            const unsigned count = (pair >> 12) + 3, distance = (pair & 4095) + 1;
            if (distance > output.size() || count > length-output.size()) return {};
            for (unsigned i = 0; i < count; ++i)
                output.push_back(output[output.size()-distance]);
        }
    }
    return output;
}

// BIOS RLUnComp (SWI 14). A run stores one value, a literal block
// stores each byte. Stop at the declared length before pack padding.
inline std::optional<std::vector<uint8_t>> unpackRl(Bytes input) {
    if (!input.contains(0,4) || input.data[0] != 0x30) return {};
    const size_t length = input.word(0) >> 8;
    if (!length || (length+64)/65 > input.size-4) return {};
    std::vector<uint8_t> output;
    output.reserve(length);
    size_t pos = 4;
    while (output.size() < length) {
        if (!input.contains(pos,1)) return {};
        const unsigned code = input.data[pos++];
        const bool run = code & 128;
        const size_t count = (code & 127) + (run ? 3 : 1);
        if (count > length-output.size() || !input.contains(pos,run ? 1 : count)) return {};
        if (run) output.insert(output.end(),count,input.data[pos++]);
        else {
            output.insert(output.end(),input.data+pos,input.data+pos+count);
            pos += count;
        }
    }
    return output;
}

struct ClipBank {
    Bytes file;

    // 0201A274. The first block contains a dictionary starting at +8.
    Bytes block() const {
        const auto directory = file.half(12);
        if (directory < 16 || !file.contains(directory, 4)) return {};
        const auto start = file.word(directory);
        if (!file.contains(start, 16)) return {};
        return file.slice(start, file.word(start+4));
    }

    unsigned count() const {
        const auto dictionary = block();
        return dictionary.size >= 16 ? dictionary.data[9] : 0;
    }

    // 0202F8B0. Each dictionary entry points back into the block.
    // Clip length is the halfword immediately following the format tag.
    std::optional<uint16_t> length(unsigned clip) const {
        const auto b = block();
        if (b.size < 16 || clip >= b.data[9]) return {};
        const size_t entries = 8 + b.half(14);
        const size_t stride = b.half(entries);
        if (stride < 4) return {};
        const size_t record = entries + 4 + clip*stride;
        if (!b.contains(record, 4)) return {};
        const auto offset = b.word(record);
        if (!offset || !b.contains(offset, 6)) return {};
        return b.half(offset+4);
    }

    // 02019BC0 and 02019DE8. A negative number selects a neutral pose that is
    // built into the game, one frame long. With a number that the file does
    // not have, the previous clip stays bound. So it does for a negative number
    // in a visibility file, because the tag of that built-in pose is misspelled.
    static constexpr uint16_t neutralLength = 1;
    static constexpr uint32_t visibilityFile = 0x30415642; // "BVA0"
    std::optional<uint16_t> selectedLength(int16_t clip) const {
        if (clip >= 0) return length(unsigned(clip));
        return count() && file.word(0) != visibilityFile ? std::optional(neutralLength) : std::nullopt;
    }
};

} // namespace spectrobes
