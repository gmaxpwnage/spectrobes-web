#pragma once

#include "scene.hpp"
#include "unit_script.hpp"
#include "../resources.hpp"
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

struct Lineup {
    std::array<RosterEntry, 3> members{};
    uint16_t formation = 0;

    // The persistent team record is 888 bytes, with three 112-byte
    // roster slots at the front. Keep their addresses as stable IDs.
    static std::optional<Lineup> decode(Bytes record, uint32_t address) {
        if (!record.contains(0, 888)) return {};
        Lineup team;
        team.formation = record.half(784);
        for (unsigned i = 0; i < team.members.size(); ++i) {
            const auto entry = record.slice(112*i, 112);
            team.members[i] = {
                address + 112*i, entry.half(44), entry.half(46), entry.half(36),
                int16_t(entry.half(48)), int16_t(entry.half(52)), entry.half(50), entry.half(54),
                {int32_t(entry.word(100)), int32_t(entry.word(108)), int32_t(entry.word(104))}
            };
        }
        return team;
    }
};

} // namespace spectrobes::battle
