#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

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
};

} // namespace spectrobes
