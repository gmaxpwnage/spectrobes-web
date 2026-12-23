// The weather on the map (overlay 1): up to 150 small models that drift past the camera and start again
// beyond it. The four kinds are the objects of the list at 020D4738.
#pragma once

#include <cstdint>
#include <vector>

#include "../core/geometry.hpp"

namespace spectrobes::map {

struct Weather {
    enum class Kind : uint8_t { rain, sparks, spores, sand };
    static constexpr const char* files[] = {"Apl_Kan/Eff_Rain_PACK.bin", "Apl_Kan/Eff_Spark_PACK.bin",
                                            "Apl_Kan/Eff_Spore_PACK.bin", "Apl_Kan/Eff_Sand_PACK.bin"};
    static constexpr int rainSound = 52;
    static constexpr unsigned moreSpores = 0x261;  // the event with 150 of them instead of 50

    struct Flake {
        Vector3 at{};
        uint16_t turn = 0;   // +6 of its model
        uint16_t clip = 0;   // +92; sparks have four
        uint8_t alpha = 31;
    };
    struct View {
        Vector3 eye{}, target{};  // of the camera: +0xCC and +0xD8 of the map
        Vector3 player{};         // +0x37E4
    };

    Kind kind = Kind::rain;
    std::vector<Flake> flakes;

    // 020ABA74, 020ABF4C, 020AC440 and 020AC8C0. They all begin in one plane before the camera. The rain also
    // starts its sound. `random(n)` is below n.
    template <class Random>
    void start(Kind which, const View& view, bool many, Random&& random) {
        const auto& [eye, target, player] = view;
        kind = which;
        flakes.assign(kind == Kind::sparks ? 50 : kind == Kind::spores ? many ? 150 : 50 : 75, {});
        for (auto& flake : flakes) {
            const int side = random(2) ? 1 : -1, out = side * random(12) * 4096;
            flake.at = {eye.x + (kind == Kind::sand ? -out : out), 0, eye.z - 40960};
            switch (kind) {
            case Kind::rain: flake.at.y = random(eye.y / 4096) * 4096; break;
            case Kind::sparks:
                flake.at.y = random(eye.y / 4096) * 4096;
                flake.clip = uint16_t(random(4) + 1);
                break;
            case Kind::spores: flake.at.y = player.y + random(28) * 4096; break;
            case Kind::sand:
                flake.at.y = player.y + random(15) * 4096;
                flake.at.z = eye.z - (random(10) + 10) * 4096;
                flake.clip = 1;
                break;
            }
        }
    }

    // 020AB96C, 020ABD3C, 020AC208 and 020AC714
    template <class Random>
    void update(const View& view, Random&& random) {
        for (auto& flake : flakes) {
            if (kind == Kind::rain) {
                flake.at.y -= 4096;
                if (flake.at.y <= 0) {
                    flake.at.x = spread(view, random(24) - 12, random);
                    flake.at.y = view.eye.y + random(16) * 4096;
                    flake.at.z = view.eye.z - 40960 - random(10) * 4096;
                }
                continue;
            }
            drift(flake.at, random);
            if (!inside(flake.at, view)) {
                restart(flake, view, random);
                if (kind == Kind::sparks) flake.clip = uint16_t(random(4) + 1);
                if (kind != Kind::sand) flake.alpha = 0;
            }
            if (kind != Kind::sand && flake.alpha < 31) ++flake.alpha;
            flake.turn = uint16_t(flake.turn + random(1500));
        }
    }

private:
    template <class Random>
    void drift(Vector3& at, Random& random) const {
        if (kind == Kind::sparks) {  // down to the left
            at.x -= random(2048);
            at.y -= random(2048);
        } else if (kind == Kind::spores) {  // down, to either side
            const int one = random(256);
            at.x -= one - random(256);
            at.y -= random(128);
        } else {  // to the right
            at.x += random(0x555);
            at.y -= random(256);
        }
    }

    // Sparks and sand stay around the player, spores around what the camera looks at.
    bool inside(Vector3 at, const View& view) const {
        const auto center = kind == Kind::spores ? view.target : view.player;
        const int floor = view.player.y + (kind == Kind::spores ? 8192 : 0);
        const int front = kind == Kind::sparks ? 32768 : kind == Kind::spores ? 73728 : 98304;
        return at.x > center.x - 40960 && at.x < center.x + 40960 && at.y > floor && at.z > center.z - 49152 &&
               at.z < center.z + front;
    }

    // A slope to the side by half a tile to a tile for each step
    template <class Random>
    static int spread(const View& view, int steps, Random& random) {
        return view.eye.x + steps * (random(2048) + 2048);
    }

    template <class Random>
    void restart(Flake& flake, const View& view, Random& random) const {
        const int steps = kind == Kind::sparks ? random(24) + 8 : kind == Kind::spores ? random(24) - 12 : -random(10);
        flake.at.x = spread(view, steps, random);
        flake.at.y = view.player.y + random(kind == Kind::sparks ? 30 : kind == Kind::spores ? 28 : 20) * 4096;
        flake.at.z = view.eye.z - (kind == Kind::sand ? 16384 : 40960) - random(10) * 4096;
    }
};

} // namespace spectrobes::map
