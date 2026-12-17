#pragma once

#include <cstdint>

namespace spectrobes {

// The caller supplies the cartridge's 129 arctangents and 4096 pairs of
// signed sine/cosine values. One full turn spans 65536 angle units.
struct AngleTables {
    const int16_t* arctangent;
    const int16_t* sinCos;

    // 02039E04. Fold into the first octant, rounding the fixed-point
    // ratio to 12 fractional bits before looking up the top seven.
    uint16_t direction(int y, int x) const {
        if (!y) return x < 0 ? 32768 : 0;
        const unsigned ax = x < 0 ? -int64_t(x) : x;
        const unsigned ay = y < 0 ? -int64_t(y) : y;
        const unsigned minor = ax < ay ? ax : ay;
        const unsigned major = ax < ay ? ay : ax;
        const unsigned ratio = (uint64_t(minor) * 4096 + major / 2) / major;
        int angle = arctangent[ratio >> 5];
        if (ay > ax) angle = 16384 - angle;
        if (x < 0) angle = 32768 - angle;
        return uint16_t(y < 0 ? -angle : angle);
    }
};

} // namespace spectrobes
