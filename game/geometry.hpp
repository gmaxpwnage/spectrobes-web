#pragma once

#include <cstdint>

namespace spectrobes {

// Rounded 20.12 multiplication used by both field and battle movement.
inline int fixedProduct(int a, int b) {
    const auto value = int64_t(a) * b + 2048;
    return int(value / 4096 - (value % 4096 < 0));
}

struct Point { int x, y; };
struct Vector3 { int32_t x, y, z; };

} // namespace spectrobes
