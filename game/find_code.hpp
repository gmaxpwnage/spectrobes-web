#pragma once

#include <cstdint>

namespace spectrobes {

// The map passes a buried item to the excavation in 16 bits at save+0x10EC.
// 020A8CBC in overlay 1 packs it and 0209F65C in overlay 5 takes it apart.
struct FindCode {
    uint16_t item = 0; // 10 bits
    bool hasPart = false, evolvedPart = false, partIndex = false; // Fossils only.
    bool mineral = false;
    bool sturdy = false; // Cannot break. Only mineral 39 is.

    uint16_t pack() const {
        return uint16_t(item | partIndex << 11 | evolvedPart << 12 | hasPart << 13 | mineral << 14 | sturdy << 15);
    }

    static FindCode unpack(uint16_t code) {
        FindCode find;
        find.item = code & 0x3FF;
        find.mineral = code >> 14 & 1;
        find.sturdy = code >> 15 & 1;
        if (find.mineral) return find;
        find.hasPart = code >> 13 & 1;
        // Without a custom part the other two bits are not read.
        find.evolvedPart = find.hasPart && (code >> 12 & 1);
        find.partIndex = find.hasPart && (code >> 11 & 1);
        return find;
    }
};

} // namespace spectrobes
