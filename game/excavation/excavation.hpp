#pragma once

#include "debris.hpp"
#include "stroke.hpp"
#include "../graphics/camera.hpp"

namespace spectrobes::excavation {

// State shared by successive touch samples. The caller owns the field
// buffers, cartridge tables and upload storage for the session.
struct Excavation {
    Surface field;
    Uploads uploads;
    AngleTables angles;
    Debris debris{};
    uint16_t shadedSinceLaunch = 0;

    uint16_t dig(Tool tool, Point from, Point to, const Camera& camera) {
        return dig(tool, from, to, [&](Point cell) { return camera.unproject(cell).nearPoint; });
    }

    // The excavation camera must map the debris play area into the field.
    void updateDebris(const Camera& camera) {
        updateDebris([&](Vector3 position) { return camera.project(position).pixel; });
    }

    // Supply the camera's screen-to-world transform at the boundary.
    template<class Unproject>
    uint16_t dig(Tool tool, Point from, Point to, Unproject unproject) {
        return stroke(field, tool, from, to, uploads, shadedSinceLaunch,
            [&](unsigned x, unsigned y, unsigned depth, int dx, int dy) {
                const Vector3 origin = unproject(Point{int(x), int(y)});
                scatter(debris, angles, origin, depth, dx, dy);
            });
    }

    template<class Project>
    void updateDebris(Project project) {
        advance(debris, field.mask, field.soil, project);
    }

    unsigned percentComplete() const {
        return progress(field.mask, field.soil);
    }
};

} // namespace spectrobes::excavation
