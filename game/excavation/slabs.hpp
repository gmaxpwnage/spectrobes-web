#pragma once

#include "debris.hpp"

// The layers of rock that cover the field before digging starts (ASUE, ARM9
// overlay 5). Each tap shatters the top one.
namespace spectrobes::excavation {

// One of the 40 triangles of a slab.
struct Shard {
    enum class State : uint32_t { resting, flying, gone };

    std::array<Vector3, 3> corners; // In sixteenths, for the DS vertex format.
    std::array<Point, 3> texture;
    Vector3 center;
    Vector3 position{}, velocity{};
    Angles spin{}, rotation{};
    State state = State::resting;
};

struct Slab {
    static constexpr int rows = 4, columns = 5;
    std::array<Shard, 2 * rows * columns> shards;
    int32_t depth = 0;
    uint16_t remaining = 0;

    // 0209C57C. The inner points of a 6 x 5 grid are moved at random, and
    // every cell is cut along a random diagonal.
    void build(Random& random) {
        Point grid[rows + 1][columns + 1];
        for (auto& row : grid) {
            row[0].x = -52428;
            for (int c = 1; c < columns; ++c) row[c].x = row[c - 1].x + 13762 + random.below(9175);
            row[columns].x = 39322;
        }
        for (int c = 0; c <= columns; ++c) {
            grid[0][c].y = 39731;
            for (int r = 1; r < rows; ++r) grid[r][c].y = grid[r - 1][c].y - 14745 - random.below(9830);
            grid[rows][c].y = -38912;
        }
        auto* shard = shards.data();
        for (int r = 0; r < rows; ++r) {
            unsigned diagonals = random.below(65535);
            for (int c = 0; c < columns; ++c, diagonals >>= 1) {
                const int rising = diagonals & 1;
                cut(*shard++, {grid[r][c], grid[r + 1][c], grid[r + 1 - rising][c + 1]}, grid[0][0]);
                cut(*shard++, {grid[r + 1][c + 1], grid[r][c + 1], grid[r + rising][c]}, grid[0][0]);
            }
        }
        remaining = uint16_t(shards.size());
    }

private:
    static void cut(Shard& shard, const std::array<Point, 3>& points, Point corner) {
        shard = {};
        for (int i = 0; i < 3; ++i) {
            const Point p = points[i];
            shard.corners[i] = {p.x >> 4, p.y >> 4, 0};
            shard.texture[i] = {10 * (p.x - corner.x), 10 * (corner.y - p.y)};
            shard.center.x += shard.corners[i].x;
            shard.center.y += shard.corners[i].y;
        }
        shard.center.x /= 3;
        shard.center.y /= 3;
    }
};

struct RockSlabs {
    std::array<Slab, 8> slabs{};
    uint16_t count = 0, smashed = 0;

    // 0209F5E0. Two to eight slabs, most often four or five.
    static unsigned randomCount(Random& random) {
        const unsigned roll = random.below(32);
        unsigned count = 2;
        for (unsigned limit : {5, 11, 19, 25, 28, 30}) count += roll > limit;
        return count;
    }

    void build(unsigned amount, Random& random) {
        count = uint16_t(amount);
        smashed = 0;
        for (unsigned i = 0; i < slabs.size(); ++i) {
            slabs[i].remaining = 0;
            if (i >= count) continue;
            slabs[i].build(random);
            slabs[i].depth = 0x80000 - (int(i) - 1) * 0x8000;
        }
    }

    // 0209A0A0. The shards fly away from the tapped point. Returns false when
    // no slab is left.
    bool smash(Point target, AngleTables angles, Random& random) {
        if (smashed >= count) return false;
        for (auto& shard : slabs[smashed].shards) {
            const unsigned index = angles.direction(shard.center.y - (target.y >> 4),
                                                    shard.center.x - (target.x >> 4)) >> 4;
            shard.state = Shard::State::flying;
            shard.position = {0, 0, 65536};
            shard.velocity = {angles.sinCos[2 * index + 1] * 6 >> 4, angles.sinCos[2 * index] * 6 >> 4, 1536};
            shard.spin = {random.below(2048), random.below(2048), random.below(2048)};
            shard.rotation = {};
        }
        ++smashed;
        return true;
    }

    // 02099E90. A shard is gone once its center leaves the screen.
    void advance() {
        for (auto& slab : slabs) {
            for (auto& shard : slab.shards) {
                if (shard.state != Shard::State::flying) continue;
                shard.velocity.z -= 128;
                shard.position.x += shard.velocity.x;
                shard.position.y += shard.velocity.y;
                shard.position.z += shard.velocity.z;
                shard.rotation.x += shard.spin.x;
                shard.rotation.y += shard.spin.y;
                shard.rotation.z += shard.spin.z;
                const int x = shard.position.x + shard.center.x, y = shard.position.y + shard.center.y;
                if (x >= -55500 && x <= 42394 && y >= -41984 && y <= 42803) continue;
                shard.state = Shard::State::gone;
                --slab.remaining;
            }
        }
    }

    // 02097E88. Digging starts when every shard has left the screen.
    bool cleared() const {
        for (const auto& slab : slabs)
            if (slab.remaining) return false;
        return true;
    }
};

} // namespace spectrobes::excavation
