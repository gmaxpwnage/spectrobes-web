// The memory that the recovered code and the DS display share, at the addresses of the console.
#pragma once

#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace app {

class Memory {
public:
    static constexpr uint32_t ramBase = 0x02000000, heapBase = 0x02200000, heapEnd = 0x02400000;
    static constexpr uint32_t textureBase = 0x06800000, textureColors = 0x06880000;
    unsigned textureChanges = 1;  // counts, so that the GPU gets new textures only

    void uploadTexture(uint32_t to, const uint8_t* data, uint32_t size) { write(textureBase + to, data, size), ++textureChanges; }

    uint8_t* at(uint32_t address, uint32_t size = 1) {
        for (auto& r : regions)
            if (address >= r.base && address - r.base + uint64_t(size) <= r.data.size()) return r.data.data() + (address - r.base);
        throw std::out_of_range("The game used memory that is not there: " + std::to_string(address));
    }
    uint16_t half(uint32_t address) { const auto* p = at(address, 2); return uint16_t(p[0] | p[1] << 8); }
    uint32_t word(uint32_t address) { return half(address) | uint32_t(half(address + 2)) << 16; }
    void writeHalf(uint32_t address, uint16_t v) { auto* p = at(address, 2); p[0] = uint8_t(v), p[1] = uint8_t(v >> 8); }
    void writeWord(uint32_t address, uint32_t v) { writeHalf(address, uint16_t(v)), writeHalf(address + 2, uint16_t(v >> 16)); }
    void write(uint32_t address, const uint8_t* data, uint32_t size) { if (size) std::memcpy(at(address, size), data, size); }
    void copy(uint32_t from, uint32_t to, uint32_t size) { if (size) std::memmove(at(to, size), at(from, size), size); }

    template <class T>
    void copyOut(uint32_t from, T* to, unsigned bytes) {
        for (unsigned i = 0; i < bytes / sizeof(T); ++i) to[i] = sizeof(T) == 1 ? T(*at(from + i)) : T(half(from + 2 * i));
    }

    // 02042554 and 02042568 store words. The processor drops the low bits of an address.
    void fillWords(uint32_t value, uint32_t to, uint32_t size) {
        for (uint32_t i = 0; i < size; i += 4) writeWord((to + i) & ~3u, value);
    }
    void copyWords(uint32_t from, uint32_t to, uint32_t size) {
        for (uint32_t i = 0; i < size; i += 4) writeWord((to + i) & ~3u, word((from + i) & ~3u));
    }

    void copyWordsFrom(const uint8_t* data, uint32_t to, uint32_t size) {
        for (uint32_t i = 0; i < size; i += 4)
            writeWord((to + i) & ~3u, data[i] | data[i + 1] << 8 | data[i + 2] << 16 | uint32_t(data[i + 3]) << 24);
    }

    uint32_t allocate(uint32_t size) {
        const uint32_t start = next;
        next += (size + 31) & ~31u;
        if (next > heapEnd) throw std::runtime_error("The game ran out of memory.");
        std::memset(at(start, size), 0, size);
        return start;
    }
    void reset() {
        for (auto& r : regions) std::fill(r.data.begin(), r.data.end(), uint8_t(0));
        next = heapBase, ++textureChanges;
    }

private:
    struct Region {
        uint32_t base;
        std::vector<uint8_t> data;
    };
    // Main memory, colors, backgrounds and sprites of either screen, the sprite table, and the memory banks that only the
    // program sees: textures from 0 and their colors from 0x80000.
    std::vector<Region> regions{{ramBase, std::vector<uint8_t>(0x400000)}, {0x05000000, std::vector<uint8_t>(0x800)},
                                {0x06000000, std::vector<uint8_t>(0x80000)}, {0x06200000, std::vector<uint8_t>(0x20000)},
                                {0x06400000, std::vector<uint8_t>(0x40000)}, {0x06600000, std::vector<uint8_t>(0x20000)},
                                {0x07000000, std::vector<uint8_t>(0x800)},
                                {textureBase, std::vector<uint8_t>(0xA4000)}};
    uint32_t next = heapBase;
};

} // namespace app
