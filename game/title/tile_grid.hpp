#pragma once

#include "prompt.hpp"
#include <cstdlib>

namespace spectrobes::title {

// Overlay 6 splits a captured title screen into a grid of model quads.
// Coordinates use 12 fractional bits. The original motion code converts
// to single precision for acceleration and truncates back on each step.
struct TileGrid {
    enum class Mode { ripple, collapse, spin, press };
    static constexpr int columns = 15, rows = 11, count = columns * rows;
    static constexpr int unit = 4096;

    struct Tile {
        Triple position{}, velocity{}, target{};
        Triple scale{unit, unit, unit};
        int distance = 0;
        bool started = false, settled = false;
        uint16_t pitch = 0, yaw = 0, step = 0;
        int turns = 0;
        bool spinning = false;
    };

    std::array<Tile, count> tiles{};
    Mode mode = Mode::ripple;
    int selected = 0, radius = 0, furthest = -1;
    bool pending = false, waiting = true;
    bool done = true, expanded = false;

    // 02095EA0, 02095B2C..02095C54. The collapse starts with a 3x3
    // patch. The ripple starts at the touched tile alone.
    void reset() {
        for (int i = 0; i < count; ++i) {
            tiles[i] = Tile{};
            tiles[i].position = {i % columns * unit, -(i / columns) * unit, 0};
        }
        radius = mode == Mode::collapse ? 1 : 0;
        furthest = radius - 1;
        selected = 0;
        waiting = true;
        pending = false;
    }

    void select(int index) {
        selected = index;
        waiting = false;
        pending = true;
    }

    // 020964A0. A scripted transition can start without a stylus hit.
    void start(int column, int row) {
        reset();
        done = false;
        select(column >= 0 && column < columns && row >= 0 && row < rows
               ? row * columns + column : 0);
    }

    // 020975F4..0209782C. A hit is a projected tile index, or -1.
    void tick(int hit = -1, bool continuous = false) {
        if (mode == Mode::press) tiles[selected].position[2] = 0;
        if (waiting && !pending && hit >= 0 && hit < count) select(hit);
        if (mode == Mode::ripple || mode == Mode::collapse) {
            if (waiting || advanceWave()) done = true;
            return;
        }

        if (mode == Mode::spin) {
            if (pending) {
                Tile& tile = tiles[selected];
                tile.spinning = true;
                tile.turns = std::min(tile.turns + 1, 10);
            }
            bool idle = true;
            for (auto& tile : tiles) {
                if (!tile.spinning) continue;
                idle = false;
                rotate(tile);
            }
            if (idle && !continuous) done = true;
        } else if (pending) tiles[selected].position[2] = -unit;
        else if (!continuous) done = true;
        pending = false;
        waiting = true;
    }

private:
    bool advanceWave() {
        bool idle = true;
        const Triple origin = tiles[selected].position;
        for (int i = 0; i < count; ++i) {
            Tile& tile = tiles[i];
            const int dx = i % columns - selected % columns;
            const int dy = i / columns - selected / columns;
            tile.distance = std::max(std::abs(dx), std::abs(dy));
            if (tile.distance > radius || tile.settled) continue;
            idle = false;
            if (mode == Mode::ripple) ripple(tile);
            else collapse(tile, origin);
            tile.started = true;
        }
        radius = furthest + 1;
        if (mode == Mode::ripple && tiles[selected].position[2] == -5 * unit)
            expanded = true;
        // Completion is reported on the first frame with no moving tiles.
        return idle;
    }

    // 02097D68. The wave front uses the depth before this frame's motion.
    void ripple(Tile& tile) {
        int& z = tile.position[2];
        int& target = tile.target[2];
        int& velocity = tile.velocity[2];
        if (!tile.started) {
            const float attenuation = tile.distance * 0.3f;
            target = std::min(0, int(-unit * (5.0f - attenuation)));
            velocity = int(-0.04f * target);
            return;
        }
        if (std::abs(z) < 122 && std::abs(velocity) < 81) {
            z = 0;
            tile.settled = true;
            return;
        }
        if (tile.distance > furthest && z <= -1228 / (tile.distance + 1))
            furthest = tile.distance;

        // Slow down near each turning point without changing the stored speed.
        auto reaches = [target](int value) { return target > 0 ? value >= target : value <= target; };
        int step = reaches(z - 3 * velocity) ? velocity / 3 : velocity;
        if (reaches(z - step)) {
            z = target;
            target = int(-0.6f * target);
            velocity = int(-0.3f * target);
        } else z -= step;
    }

    // 0209792C. Tiles accelerate toward the chosen center, then shrink.
    void collapse(Tile& tile, const Triple& origin) {
        auto& p = tile.position;
        auto& v = tile.velocity;
        auto& target = tile.target;
        if (!tile.started) {
            target = origin;
            for (int i = 0; i < 3; ++i) v[i] = int((target[i] - p[i]) * 0.02f);
            return;
        }
        if (std::abs(p[0] - target[0]) < 409 && std::abs(p[1] - target[1]) < 409) {
            p[0] = target[0];
            p[1] = target[1];
            for (int& axis : tile.scale) axis -= 204;
            if (tile.scale[0] <= 204) {
                tile.scale.fill(0);
                tile.settled = true;
            }
            return;
        }
        furthest = std::max(furthest, tile.distance);
        for (int i = 0; i < 3; ++i) {
            const int next = p[i] + v[i];
            if (v[i] < 0 ? next < target[i] : next > target[i]) p[i] = target[i];
            else {
                p[i] = next;
                v[i] += int(v[i] * 0.05f);
            }
        }
    }

    // 02097830. One revolution is 65536 angle units.
    static void rotate(Tile& tile) {
        tile.step = (tile.turns + 1) * 728;
        if (tile.yaw + tile.step >= 65535 - tile.step) {
            tile.yaw = 0;
            if (tile.turns) --tile.turns;
            else {
                tile.pitch = 0;
                tile.spinning = false;
            }
        } else {
            tile.yaw += tile.step;
            tile.pitch += (tile.turns + 1) * 910;
        }
    }
};

} // namespace spectrobes::title
