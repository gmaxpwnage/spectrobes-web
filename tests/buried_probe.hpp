// The things that lie buried in a room (overlay 1).
#pragma once

#include <algorithm>
#include <cassert>
#include <iterator>

#include "../game/map/buried.hpp"

namespace buried_test {
using namespace spectrobes;

inline void testBuried() {
    map::BuriedItems room;
    room.items = 2;
    room.places = {{100, 200, {0xffff, 7, 0xffff, 0xffff}}};
    unsigned next = 0;
    const auto items = room.bury([&](int) { return next++; }, [](unsigned kind) { return kind + 500; }, [](int) { return 2; });
    assert(items.size() == 2 && next == 2 && items[0].item == 507 && items[0].senses == 4 && !items[1].senses);
    assert(map::BuriedItems::source(26) == map::BuriedItems::Source::fresh);
    assert(map::BuriedItems::clip(62) == 2 && !map::BuriedItems::clip(65));
}
} // namespace buried_test

#ifdef REFERENCE_TEST
// Writes seven numbers for each item and a clip; `heights` are where the models stand. Returns their number.
extern "C" int buriedRun(const uint8_t* directory, int size, const uint8_t* file, int length, int variant,
                         const uint8_t* angles, const unsigned* randoms, const int16_t* rows, const uint8_t* bodies,
                         int* out, int* used) {
    using namespace spectrobes;
    const auto room = map::BuriedItems::load({directory, size_t(size)});
    const auto ground = map::Ground::load({file, size_t(length)}, unsigned(variant), {angles, 258});
    if (!room || !ground) return -1;
    *used = 0;
    const auto items = room->bury([&](int limit) { return randoms[(*used)++] % unsigned(limit); },
                                  [&](unsigned kind) { return rows[2 * kind]; }, [&](int item) { return bodies[item - 501]; });
    for (const auto& item : items) {
        const auto& p = item.position;
        const int row[] = {p.x, p.y, p.z, item.kind, item.item, int(item.senses),
                           map::BuriedItems::clip(item.item).value_or(0), map::BuriedItems::stand(p, *ground)};
        out = std::copy(std::begin(row), std::end(row), out);
    }
    return int(items.size());
}
extern "C" int buriedSource(int before) { return int(spectrobes::map::BuriedItems::source(unsigned(before))); }
#endif
