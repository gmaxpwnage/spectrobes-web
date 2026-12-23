#pragma once

#include "scene.hpp"
#include "../core/resources.hpp"
#include <optional>

namespace spectrobes::battle {

// The two arena models have independent orientations and scales.
struct StageLayer {
    uint16_t model = 0, texture = 0;
    std::array<uint16_t, 4> banks{};
    uint16_t yaw = 0;
    int scale = 0;

    static StageLayer decode(Bytes record, bool reverse) {
        StageLayer layer;
        layer.model = record.half(0);
        layer.texture = record.half(2);
        for (unsigned i = 0; i < 4; ++i) layer.banks[i] = record.half(4+2*i);
        if (layer.model && reverse) layer.yaw = 32768;
        layer.scale = int32_t(record.word(20));
        return layer;
    }
};

struct Stage {
    Arena arena;
    uint32_t update = 0;
    StageLayer floor, backdrop;
    std::array<std::array<Point, 3>, 5> formations{};

    // 020981D4 / 020A3204. Multiple encounters share the same
    // descriptor. Its formation pointer refers to resident ARM9 data.
    static std::optional<Stage> decode(Bytes main, Bytes overlay, unsigned encounter, unsigned local) {
        if (encounter >= 41) return {};
        const auto address = overlay.word(0xE9918-0x957E0 + 4*encounter);
        if (address < 0x020957E0) return {};
        const auto record = overlay.slice(address-0x020957E0, 80);
        if (!record.data || record.word(28) < 0x02000000) return {};
        const auto points = main.slice(record.word(28)-0x02000000, 60);
        if (!points.data) return {};

        Stage stage;
        stage.update = record.word(4);
        stage.arena.origin = {int16_t(record.half(8)), int16_t(record.half(12)), int16_t(record.half(10))};
        stage.arena.width = int16_t(record.half(14));
        stage.arena.depth = int16_t(record.half(16));
        stage.arena.radius = int32_t(record.word(20));
        stage.arena.stiffness = int32_t(record.word(24));
        stage.floor = StageLayer::decode(record.slice(32, 24), local == 0);
        stage.backdrop = StageLayer::decode(record.slice(56, 24), local != 0);
        size_t offset = 0;
        for (auto& formation : stage.formations) {
            for (auto& point : formation) {
                point = {int16_t(points.half(offset)), int16_t(points.half(offset+2))};
                offset += 4;
            }
        }
        return stage;
    }

    // The arena's own function (its record +4), called in each frame: 26 functions turn the backdrop slowly. Any other
    // arena stands still.
    bool turn() {
        switch (update) {
        case 0x020A8418: case 0x020B68AC: case 0x020B68C0: case 0x020B68E8: case 0x020B68FC: case 0x020B6910: case 0x020B6924:
        case 0x020B6938: case 0x020B694C: case 0x020B6960: case 0x020B6974: case 0x020B6988: case 0x020B699C: case 0x020B69B0:
        case 0x020B69C4: case 0x020B69D8: case 0x020B69EC: case 0x020B6A00: case 0x020B6A14: case 0x020B6A28: case 0x020B6A3C:
        case 0x020B6A50: case 0x020B6A64: case 0x020B6A78: case 0x020B6A8C:
            backdrop.yaw += 64;
            return true;
        case 0x020A8404: backdrop.yaw += 128; return true;
        default: return false;
        }
    }

    // 0209C5C0. The non-casting side can be moved back to the first
    // formation on return from an Ultimate. Boss arenas keep their row.
    unsigned formation(const Scene& scene, unsigned encounter, unsigned side, unsigned row) const {
        const auto& combat = scene.combat;
        const bool returning = (scene.argument & 2) && combat.comboSide != side;
        return returning && (combat.mode == Mode::variant || encounter < 33) ? 0 : row;
    }

    Point position(unsigned side, unsigned row, unsigned slot) const {
        const auto& p = formations[row][slot];
        if (side) return {int16_t(arena.width+255-p.x), int16_t(arena.depth+255-p.y)};
        return {int16_t(p.x+256), int16_t(p.y+256)};
    }
};

} // namespace spectrobes::battle
