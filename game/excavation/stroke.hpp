#pragma once

#include "stamp.hpp"
#include "../core/geometry.hpp"
#include <utility>

namespace spectrobes::excavation {

using spectrobes::Point;

// 020996CC. Use ascending major-axis order even when dragging backwards.
// A tie chooses Y. Include both endpoints and keep the minor coordinate
// unchanged on an exact half-step.
template<class Visit>
void rasterize(Point a, Point b, Visit visit) {
    const int dx = a.x > b.x ? a.x - b.x : b.x - a.x;
    const int dy = a.y > b.y ? a.y - b.y : b.y - a.y;
    const bool steep = dy >= dx;
    if (steep) {
        std::swap(a.x, a.y);
        std::swap(b.x, b.y);
    }
    if (a.x > b.x) std::swap(a, b);
    const int major = b.x - a.x;
    const int minor = steep ? dx : dy;
    const int step = a.y < b.y ? 1 : -1;
    int error = major / 2;
    int y = a.y;
    for (int x = a.x; x <= b.x; ++x) {
        visit(steep ? Point{y, x} : Point{x, y});
        error -= minor;
        if (error < 0) {
            y += step;
            error += major;
        }
    }
}

template<class Emit>
uint16_t stroke(Surface field, Tool tool, Point a, Point b, Uploads& queue,
                uint16_t& counter, Emit emit) {
    uint16_t result = 0;
    rasterize(a, b, [&](Point p) {
        const int depth = brushDepth(field.mask, field.soil, tool.weights, p.x, p.y);
        result += stamp(field, tool, p.x, p.y, depth, queue, counter, emit);
    });
    return result;
}

} // namespace spectrobes::excavation
