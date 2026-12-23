#pragma once

#include "geometry.hpp"

namespace spectrobes {

// Shared by the map and its child scenes. Scene IDs in the save are
// distinct from both overlay numbers and map exit codes.
struct Location {
    uint16_t flags = 0, scene = 0, previous = 0;
    Vector3 position{};
    uint16_t heading = 0;

    void enter(uint16_t next) {
        previous = scene;
        scene = next;
    }
};

} // namespace spectrobes
