#pragma once

#include "field.hpp"

namespace spectrobes::excavation {

constexpr unsigned brushSize = 15;

// 02099CE8. The input is one tool's 225 weights, centered at the touch.
// The original fills a signed temporary array and then takes its maximum
// starting at zero. Fold the reduction into the traversal.
inline int brushDepth(const uint8_t* mask, const uint8_t* soil, const uint8_t* weights,
                      int centerX, int centerY) {
    int best = 0;
    for (unsigned row = 0; row < brushSize; ++row) {
        const unsigned y = centerY - 7 + row;
        if (y >= height) continue;
        for (unsigned col = 0; col < brushSize; ++col) {
            const unsigned x = centerX - 7 + col;
            const int weight = weights[row * brushSize + col];
            if (!weight || x >= width) continue;
            const unsigned depth = soil[y * width + x];
            // The LS branch reads the brush column, not the field column.
            const int surface = depth > maskAt(mask, x, y) ? depth : maskAt(mask, col, y);
            if (surface - weight > best) best = surface - weight;
        }
    }
    return best;
}

} // namespace spectrobes::excavation
