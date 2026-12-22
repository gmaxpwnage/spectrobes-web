// The weather and the drawing of actors on the map (overlay 1).
#pragma once

#include <cassert>
#include <vector>

#include "../game/map/actor_view.hpp"
#include "../game/map/weather.hpp"

namespace weather_test {
using namespace spectrobes;

inline void testWeather() {
    const auto none = [](int) { return 0; };
    map::Weather weather;
    map::Weather::View view{{0, 40960, 0}, {}, {0, 4096, -40960}};
    weather.start(map::Weather::Kind::rain, view, false, none);
    assert(weather.flakes.size() == 75);
    weather.update(view, none);
    assert(weather.flakes[0].at.x == -12 * 2048 && weather.flakes[0].at.y == 40960);
    weather.start(map::Weather::Kind::sparks, view, false, none);
    weather.update(view, none);
    assert(weather.flakes[0].alpha == 1 && weather.flakes[0].clip == 1 && weather.flakes[0].at.x == 8 * 2048);

    map::ActorView actor;
    for (int i = 0; i < 30; ++i) actor.fade(0, 0x19000, true);
    assert(actor.alpha == 1 && actor.visible && actor.rare);
    actor.fade(0, 0x19000, true);
    assert(!actor.visible && !actor.change(5, false) && actor.change(5, true) && !actor.change(5, true));
    actor.fade(0, 0, false);
    assert(actor.visible && !actor.shadow && actor.alpha == 2);
}
} // namespace weather_test

#ifdef REFERENCE_TEST
// Starts the weather if `steps` is 0, else updates it once. Six words for each flake are changed in place.
// `randoms` are raw numbers, and `limits` gets what they were asked for. Returns how many were used.
extern "C" int weatherRun(int kind, int update, const int* view, int many, const unsigned* randoms, int* limits,
                          int* flakes, int* count) {
    using namespace spectrobes;
    int used = 0;
    const auto random = [&](int limit) {
        limits[used] = limit;
        return limit ? int(randoms[used++] % unsigned(limit)) : (++used, 0);
    };
    const auto vector = [](const int* v) { return Vector3{v[0], v[1], v[2]}; };
    const map::Weather::View place{vector(view), vector(view + 3), vector(view + 6)};
    map::Weather weather;
    if (update) {
        weather.kind = map::Weather::Kind(kind);
        for (int i = 0; i < *count; ++i) {
            const int* f = flakes + 6 * i;
            weather.flakes.push_back({vector(f), uint16_t(f[3]), uint16_t(f[4]), uint8_t(f[5])});
        }
        weather.update(place, random);
    } else weather.start(map::Weather::Kind(kind), place, many, random);
    *count = int(weather.flakes.size());
    for (int i = 0; i < *count; ++i) {
        const auto& f = weather.flakes[unsigned(i)];
        const int row[] = {f.at.x, f.at.y, f.at.z, f.turn, f.clip, f.alpha};
        std::copy(std::begin(row), std::end(row), flakes + 6 * i);
    }
    return used;
}

// v: alpha, visible, shadow, rare, shown, spin, position (3), player (3), casts a shadow, floor (2), height,
// clip, even frame. The first six are changed; out: the placed model and shadow, the clip change, the facing.
extern "C" void actorView(int special, int* v, const int16_t* arctangent, int* out) {
    using namespace spectrobes;
    map::ActorView view;
    view.alpha = v[0], view.visible = v[1], view.shadow = v[2], view.rare = v[3], view.shown = uint16_t(v[4]), view.spin = uint16_t(v[5]);
    const Vector3 at{v[6], v[7], v[8]}, player{v[9], v[10], v[11]};
    const map::RollingFloor::Offset floor{v[13], v[14], 0};
    map::ActorView::Placed placed;
    int changed = 0;
    if (special) {
        placed.model = placed.shadow = view.placeSpecial(at, floor);
        view.fadeSpecial(at.z, player.z);
    } else {
        placed = map::ActorView::place(at, floor, v[15]);
        changed = view.change(uint16_t(v[16]), v[17]);
        view.fade(at.z, player.z, v[12]);
    }
    v[0] = view.alpha, v[1] = view.visible, v[2] = view.shadow, v[3] = view.rare, v[4] = view.shown, v[5] = view.spin;
    const int result[] = {placed.model.x, placed.model.y, placed.model.z, placed.shadow.x, placed.shadow.y, placed.shadow.z,
                          changed, map::ActorView::facePlayer(RadianTable{arctangent}, at, player)};
    std::copy(std::begin(result), std::end(result), out);
}
#endif
