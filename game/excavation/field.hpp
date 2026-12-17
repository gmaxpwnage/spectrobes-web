#pragma once

#include <cstdint>

// ASUE, ARM9 overlay 5. Coordinates here are already clipped to the field.
namespace spectrobes::excavation {

constexpr unsigned width = 224;
constexpr unsigned height = 192;
constexpr unsigned textureStride = 256;

// 0209D334 and 0209D340. The texture and mask share a pitch, unlike soil.
constexpr unsigned textureOffset(unsigned x, unsigned y) {
    return 2 * (y * textureStride + x);
}

inline unsigned maskAt(const uint8_t* mask, unsigned x, unsigned y) {
    return mask[y * textureStride + x];
}

// 0209D2A8. The high nibble of the field descriptor selects the blue rule.
// Black is transparent even if the source texel had its high bit set.
constexpr uint16_t shade(unsigned color, unsigned depth, unsigned mode) {
    unsigned rgb = (((color & 31) * depth >> 7) & 31)
                 | (((color & 992) * depth >> 7) & 992);
    rgb |= mode == 6 ? color & 31744 : ((color & 31744) * depth >> 7) & 31744;
    return rgb ? rgb | 32768 : 0;
}

struct Coverage {
    unsigned total = 0;
    unsigned uncovered = 0;

    unsigned percent() const {
        // The game also treats an empty artifact mask as complete.
        if (uncovered == total) return 100;
        return uncovered * 100 / total;
    }
};

// A span never crosses a row. Return the last sampled depth so the DS
// adapter can suspend mid-row without rescanning a prefix.
#ifdef __EMSCRIPTEN__
__attribute__((always_inline))
#endif
inline unsigned scan(Coverage& result, const uint8_t* mask, const uint8_t* soil,
                     unsigned count, unsigned lastDepth = 0) {
    for (unsigned i = 0; i < count; ++i) {
        if (!mask[i]) continue;
        ++result.total;
        lastDepth = soil[i];
        result.uncovered += mask[i] >= lastDepth;
    }
    return lastDepth;
}

// 0209D058
inline unsigned progress(const uint8_t* mask, const uint8_t* soil) {
    Coverage result;
    for (unsigned y = 0; y < height; ++y)
        scan(result, mask + y * textureStride, soil + y * width, width);
    return result.percent();
}

// 0209D0F4. Queue transparent texels in raster order for features that
// already reach the initial surface. The caller owns the texture queue.
template<class Clear>
void initialize(const uint8_t* mask, uint8_t* soil, Clear clear) {
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width; ++x) {
            soil[y * width + x] = 80;
            if (maskAt(mask, x, y) >= 80) clear(textureOffset(x, y));
        }
    }
}

} // namespace spectrobes::excavation
