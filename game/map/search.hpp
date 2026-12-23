#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "find_code.hpp"
#include "encounter.hpp"
#include "../graphics/camera.hpp"
#include "transition.hpp"

// The partner's search on the map: a ring spreads around the player and marks
// buried items that the partner can sense (ASUE, ARM9 overlay 1).
namespace spectrobes::map {

struct BuriedItem {
    Vector3 position{};
    uint16_t kind = 0;   // Row of the item kind table.
    int16_t item = 0;
    uint32_t senses = 0; // The partner needs one of these bits.

    static BuriedItem from(const ObjectState& words) {
        return {{int32_t(words[0]), int32_t(words[1]), int32_t(words[2])}, uint16_t(words[3]),
                int16_t(words[3] >> 16), words[4]};
    }
    ObjectState words() const {
        return {uint32_t(position.x), uint32_t(position.y), uint32_t(position.z), uint32_t(kind) | uint32_t(uint16_t(item)) << 16, senses};
    }
};

// Bytes 2 and 3 of a row in the item kind table.
struct ItemKind {
    static constexpr int8_t none = -1;
    int8_t form = none;     // Who wears the part: 0 adults, 1 evolved. None for minerals.
    int8_t partCode = none; // None without a custom part.

    bool mineral() const { return form == none; }

    // 020A8CBC
    FindCode bury(int16_t item) const {
        FindCode find;
        find.item = uint16_t(item);
        find.mineral = mineral();
        find.sturdy = find.mineral && item == 39;
        if (find.mineral) return find;
        find.evolvedPart = form == 1;
        find.partIndex = partCode == 0;
        find.hasPart = partCode != none;
        return find;
    }
};

// 020A9194. The range comes from four bits of the partner's species record.
inline int32_t searchRange(unsigned rank) {
    constexpr int32_t ranges[] = {0, 4915, 6144, 8192, 10240, 12288, 16384, 20480};
    return rank >= 1 && rank <= 7 ? ranges[rank] : 0;
}

struct SearchPulse {
    static constexpr int growth = 409, shrinkage = 512, maxFossils = 99, touchRadius = 8;
    static constexpr int refusalSound = 4, endSound = 24, fullMessage = 356;

    // Three rings rise and fade one after another once the pulse is full.
    struct Wave {
        static constexpr int32_t opaque = 31 * 4096;
        uint16_t delay = 0;
        int32_t opacity = opaque, height = 0;

        void rise() {
            if (delay) {
                --delay;
                return;
            }
            height += growth;
            opacity -= 4096;
            if (opacity <= 0) *this = {};
        }
    };
    struct Mark {
        bool visible = false;
        Point pixel{};
    };

    bool active = false, found = false;
    bool full = false;
    Vector3 center{};
    int32_t scale = 0, range = 0;
    uint32_t senses = 0;
    int16_t modelRadius = 0; // Of the ring at scale 1, doubled.
    std::array<Wave, 3> waves{{{0}, {8}, {16}}};
    std::vector<Mark> marks;
    int chosen = -1;

    // 020A86C4. The host projects points (`project`), knows how high the marks
    // float (`markHeight`) and plays sounds and messages.
    template<class Host>
    void tick(Save& save, Field& field, const std::vector<BuriedItem>& items,
              const std::vector<ItemKind>& kinds, Vector3 partner, unsigned fossils, bool blocked,
              bool evenFrame, std::optional<Point> tap, Host& host) {
        marks.resize(items.size());
        if (blocked || field.request != Exit::idle) {
            found = false;
            if (active) host.sound(endSound);
            active = false;
        }
        if (active) {
            center = partner;
            if (scale < range) scale += growth;
            else {
                full = true;
                scale = range;
                reveal(save, items, evenFrame, host);
            }
            if (chosen < 0) choose(save, field, items, kinds, fossils, tap, host);
        } else if (!found) {
            if (scale <= 0) {
                scale = 0;
                full = false;
            } else scale -= shrinkage;
            for (auto& mark : marks) mark.visible = false;
        }
        for (unsigned i = 0; i < waves.size(); ++i) {
            if (full) waves[i].rise();
            else waves[i] = {uint16_t(8 * i)};
        }
    }

private:
    static bool dug(const Save& save, unsigned index) { return save.dug[index / 32] >> index % 32 & 1; }

    template<class Host>
    void reveal(const Save& save, const std::vector<BuriedItem>& items, bool evenFrame, Host& host) {
        const int reach = int((int64_t(modelRadius / 2) * range + 2048) >> 12);
        for (unsigned i = 0; i < items.size(); ++i) {
            if (dug(save, i) || !(items[i].senses & senses)) continue;
            Vector3 point = items[i].position;
            point.y = center.y;
            if (EncounterSymbol::separation(point, center) > reach) continue;
            point.y = host.markHeight(i);
            const ScreenPoint screen = host.project(point);
            if (!screen.inside) continue;
            found = marks[i].visible = true;
            if (evenFrame) marks[i].pixel = screen.pixel;
        }
    }

    // 020A8DF0
    int touched(std::optional<Point> tap) const {
        if (!tap) return -1;
        auto close = [](int a, int b) { return a >= b - touchRadius && a <= b + touchRadius; };
        for (unsigned i = 0; i < marks.size(); ++i)
            if (marks[i].visible && close(tap->x, marks[i].pixel.x) && close(tap->y, marks[i].pixel.y))
                return int(i);
        return -1;
    }

    template<class Host>
    void choose(Save& save, Field& field, const std::vector<BuriedItem>& items,
                const std::vector<ItemKind>& kinds, unsigned fossils, std::optional<Point> tap, Host& host) {
        const int index = touched(tap);
        if (index < 0) return;
        const auto& target = items[index];
        const auto& kind = kinds[target.kind];
        if (!kind.mineral() && fossils >= maxFossils) {
            host.sound(refusalSound);
            host.message(fullMessage);
            active = found = false;
            return;
        }
        field.request = Exit::excavation;
        ++save.digs;
        save.find = kind.bury(target.item).pack();
        save.dug[index / 32] |= 1u << index % 32;
        chosen = index;
    }
};

} // namespace spectrobes::map
