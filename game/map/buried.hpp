// The things that lie buried in a room (overlay 1). The search for them is in search.hpp.
#pragma once

#include <cstdint>
#include <optional>
#include <vector>

#include "ground.hpp"
#include "search.hpp"

namespace spectrobes::map {

struct BuriedItems {
    static constexpr unsigned kindFile = 111;  // of the main pack: a count, then four bytes for each kind

    // 0209C108. Each place names up to four kinds. FFFF is not used.
    struct Place {
        int32_t x = 0, z = 0;
        uint16_t kinds[4]{0xffff, 0xffff, 0xffff, 0xffff};
    };
    unsigned items = 0;  // no more places than this are used
    std::vector<Place> places;

    static std::optional<BuriedItems> load(Bytes directory) {
        const auto header = fieldEntry(directory, 1);
        if (header.size < 44) return {};
        const auto block = fieldEntry(directory, 2 + !!(header.half(42) & 16));
        BuriedItems room;
        room.items = block.half(0);
        const unsigned count = block.half(2);
        if (!block.contains(4, 16 * count)) return {};
        for (unsigned i = 0; i < count; ++i) {
            const auto at = 4 + 16 * i;
            room.places.push_back({int32_t(block.word(at)), int32_t(block.word(at + 4)),
                                   {block.half(at + 8), block.half(at + 10), block.half(at + 12), block.half(at + 14)}});
        }
        return room;
    }

    enum class Source { fresh, saved, empty };
    // 0209BD8C. `before` is the scene before the map, in the numbers of `Exit`. After most screens the items
    // are those of the save.
    static Source source(unsigned before) {
        switch (before) {
        case 0: case 1: case 2: case 3: case 9: case 14: case 26: return Source::fresh;
        case 4: case 5: case 6: case 7: case 8: case 10: case 11: case 15: case 16: case 28: case 30:
            return Source::saved;
        default: return Source::empty;
        }
    }

    // What a partner needs to find an item. `body` is the low two bits of a custom part's halfword at +30.
    static uint32_t senses(int item, unsigned body) {
        if (item <= 40) return 16;  // minerals
        if (item < 501) return 1;
        constexpr uint8_t parts[] = {0, 8, 4, 2};
        return parts[body & 3];
    }

    // 0209BD8C and 0209C0D8. `random(4)` picks one of a place's kinds until one is used, `item(kind)` is the
    // first halfword of its row, and `body(item)` belongs to the part's record.
    template <class Random, class Item, class Body>
    std::vector<BuriedItem> bury(Random&& random, Item&& item, Body&& body) const {
        std::vector<BuriedItem> result(items);
        for (unsigned i = 0; i < places.size() && i < items; ++i) {
            const auto& place = places[i];
            auto& buried = result[i];
            do buried.kind = place.kinds[random(4)];
            while (buried.kind == 0xffff);
            buried.position = {place.x, 0, place.z};
            buried.item = int16_t(item(buried.kind));
            buried.senses = senses(buried.item, buried.item < 501 ? 0 : body(buried.item));
        }
        return result;
    }

    // The clip of the model that shows it (020A927C): minerals, fossils and parts. 61 to 64 look like minerals.
    // Other numbers leave the first clip.
    static std::optional<uint16_t> clip(int item) {
        if (item <= 40 || (item >= 61 && item <= 64)) return 2;
        if (item <= 60) return 3;
        if (item >= 501) return 1;
        return {};
    }

    // 020A9504. The model stands a tile above the ground.
    static int stand(Vector3 at, const Ground& ground) {
        if (const auto above = ground.probe(at, true)) return at.y + above->coordinates.y + 4096;
        if (const auto below = ground.probe(at)) return at.y - below->coordinates.y + 4096;
        return at.y;
    }
};

} // namespace spectrobes::map
