#pragma once

// Texture files, their place in video memory and their upload. Models refer
// to textures by name, so any file with the right names can dress a model.

#include "joint_animation.hpp"
#include <vector>

namespace spectrobes {

struct VideoSpan {
    uint32_t start = 0, size = 0;

    // The library packs both numbers into one word. Texture sizes count 16
    // bytes and palette sizes count 8.
    uint32_t key(unsigned sizeShift) const { return (start >> 3 & 0xFFFF) | (size >> sizeShift) << 16; }
};

// A first-fit allocator over a list of free regions. Freed regions go to the
// front, so recently used memory gets reused first.
class VideoPool {
    std::vector<VideoSpan> free;
    unsigned spare;  // unused list nodes. The original has a fixed supply.

public:
    VideoPool(std::vector<VideoSpan> regions, unsigned nodes)
        : free(std::move(regions)), spare(nodes - unsigned(free.size())) {}

    // 0202842C
    std::optional<VideoSpan> allocate(uint32_t size, uint32_t alignment) {
        for (size_t i = 0; i < free.size(); ++i) {
            const auto start = (free[i].start + alignment - 1) & ~(alignment - 1);
            const auto padding = start - free[i].start;
            if (free[i].size < size + padding) continue;
            if (padding) {
                if (!spare) return {};
                free.insert(free.begin(), {free[i].start, padding});
                --spare;
                ++i;
            }
            free[i].start += size + padding;
            free[i].size -= size + padding;
            if (!free[i].size) {
                free.erase(free.begin() + ptrdiff_t(i));
                ++spare;
            }
            return VideoSpan{start, size};
        }
        return {};
    }

    // 020282D0 joins the span with free neighbours on either side. Without a
    // spare node the memory is lost.
    bool release(VideoSpan span) {
        auto merged = span;
        for (size_t i = 0; i < free.size();) {
            const auto region = free[i];
            const bool after = region.start == span.start + span.size;
            const bool before = region.start + region.size == span.start;
            if (after) merged.size = region.start + region.size - merged.start;
            if (before) {
                merged.size += merged.start - region.start;
                merged.start = region.start;
            }
            if (after || before) {
                free.erase(free.begin() + ptrdiff_t(i));
                ++spare;
            } else
                ++i;
        }
        if (!spare) return false;
        free.insert(free.begin(), merged);
        --spare;
        return true;
    }
};

// The TEX0 block of a texture file, or of a model file with textures inside.
struct TextureSet {
    struct Texture {
        uint32_t parameter = 0;  // format, size and address for the hardware
        int width = 0, height = 0;
    };
    Bytes block;
    VideoSpan texels{}, colors{};  // valid once loaded

    // 0202F4C8
    static std::optional<TextureSet> open(Bytes file) {
        const size_t directory = file.half(12);
        const unsigned blocks = file.half(14);
        if (blocks == 1 && file.word(0) != 0x30585442) return {};  // "BTX0"
        const size_t start = file.word(directory + (blocks == 1 ? 0 : 4));
        if (!file.contains(start, 60) || file.word(start) != 0x30584554) return {};  // "TEX0"
        return TextureSet{file.slice(start, file.size - start)};
    }

    uint32_t texelBytes() const { return uint32_t(block.half(12)) << 3; }
    uint32_t compressedBytes() const { return uint32_t(block.half(28)) << 3; }
    uint32_t colorBytes() const { return uint32_t(block.half(48)) << 3; }
    NameTable textures() const { return table(60); }
    NameTable palettes() const { return table(block.half(52)); }

    std::optional<Texture> texture(const char* name) const {
        const auto list = textures();
        const auto i = list.find(name);
        if (!i) return {};
        const uint32_t size = list.block.word(list.offset(*i) + 4);
        return Texture{list.value(*i) + (texels.start >> 3 & 0xFFFF), int(size & 0x7FF), int(size >> 11 & 0x7FF)};
    }

    // Four-color palettes are addressed in steps of 8 bytes, others in 16.
    std::optional<uint16_t> palette(const char* name) const {
        const auto list = palettes();
        const auto i = list.find(name);
        if (!i) return {};
        const auto entry = list.value(*i);
        const unsigned shift = entry >> 16 & 1 ? 0 : 1;
        return uint16_t(((entry & 0xFFFF) >> shift) + ((colors.start >> 3 & 0xFFFF) >> shift));
    }

private:
    NameTable table(size_t at) const { return {block.slice(at, block.size > at ? block.size - at : 0)}; }
};

// Texture and palette memory of one scene. All scenes use 512 KB and 64 KB,
// except for overlay 0 with 128 KB and 32 KB.
struct TextureMemory {
    VideoPool texels, colors;

    // 020289B4, 02028678 and 02028C00. Each 128 KB bank is a region of its
    // own, so textures cross banks only after neighbours have been freed.
    explicit TextureMemory(uint32_t texelSize = 0x80000, uint32_t colorSize = 0x10000, unsigned nodes = 256)
        : texels(banks(texelSize), nodes), colors({{0, colorSize}}, nodes) {}

    // 02028900 and 02028B1C
    std::optional<VideoSpan> allocateTexels(uint32_t size) {
        size = size ? (size + 15) & ~15u : 16;
        return size >= 0x7FFF0 ? std::nullopt : texels.allocate(size, 1);
    }
    std::optional<VideoSpan> allocateColors(uint32_t size) {
        size = size ? (size + 7) & ~7u : 8;
        return size >= 0x7FFF8 ? std::nullopt : colors.allocate(size, 16);
    }

    // 02017C00. The hardware can read four-color palettes only from the
    // first 64 KB. The library would ensure that, but the engine looks for
    // the flag at +0x20 instead of +0x32 and never asks for it.
    template<class Host>
    bool load(TextureSet& set, Host& host) {
        auto reserve = [](uint32_t size, VideoSpan& span, auto allocate) {
            span = {};
            if (!size) return true;
            const auto found = allocate(size);
            if (found) span = *found;
            return found.has_value();
        };
        const bool placed = reserve(set.texelBytes(), set.texels, [&](uint32_t n) { return allocateTexels(n); });
        const bool colored = reserve(set.colorBytes(), set.colors, [&](uint32_t n) { return allocateColors(n); });
        // No scene sets memory aside for compressed textures.
        if (!placed || !colored || set.compressedBytes()) {
            // A missing palette is released all the same, as an empty span. In
            // the original, the second such failure loses all free memory.
            colors.release(set.colors);
            if (set.texels.size) texels.release(set.texels);
            set.texels = set.colors = {};
            return false;
        }
        // 02017B44 and 02017AFC
        const auto& b = set.block;
        if (set.texelBytes()) host.uploadTexels(set.texels.start, b.slice(b.word(20), set.texelBytes()));
        if (set.colorBytes()) host.uploadColors(set.colors.start, b.slice(b.word(56), set.colorBytes()));
        return true;
    }

    // 0201A288
    void unload(TextureSet& set) {
        if (set.texels.size) texels.release(set.texels);
        if (set.colors.size) colors.release(set.colors);
        set.texels = set.colors = {};
    }

private:
    static std::vector<VideoSpan> banks(uint32_t size) {
        std::vector<VideoSpan> result;
        // Banks join the list in the order 0, 2, 3, 1, each at the front.
        for (uint32_t bank : {1, 3, 2, 0}) {
            const uint32_t start = bank * 0x20000;
            if (size > start) result.push_back({start, std::min<uint32_t>(size - start, 0x20000)});
        }
        return result;
    }
};

} // namespace spectrobes
