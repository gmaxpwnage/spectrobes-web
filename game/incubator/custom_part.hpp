#pragma once

#include <cstdint>

namespace spectrobes {

// A fossil can contain a custom part, which changes the look of an adult or
// evolved Spectrobe. Each form has two parts; number 0 is the plain form.
struct CustomPart {
    bool present = false, evolved = false;
    uint8_t index = 0;

    // The flag byte of a fossil in the save.
    static CustomPart fromFlags(uint8_t flags) {
        return {bool(flags & 1), bool(flags >> 1 & 1), uint8_t(flags >> 2 & 3)};
    }
    uint8_t flags() const { return uint8_t(present | evolved << 1 | (index & 3) << 2); }

    // The form that wears the part. Adults start at 101, evolved ones at 201.
    uint16_t species(uint16_t child) const { return uint8_t((evolved ? 200 : 100) + child); }
    uint8_t number() const { return uint8_t(index + 1); }
};

} // namespace spectrobes
