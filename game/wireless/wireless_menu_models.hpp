// ASUE overlay 7. The pre-round and trade menus build three pairs of models
// at 020C2BE4 and 020BE4C4. Only the second animation's initial clock differs.
#pragma once

#include <array>
#include <cstdint>
#include "../graphics/scene_camera.hpp"

namespace spectrobes {

struct WirelessMenuModels {
    struct Pair { int x, y, z, speed; };
    static constexpr std::array<Pair, 3> trade{{
        {-8192, 6554, 9011, 20480}, {-8192, -819, 9011, 24576}, {-8192, -7782, 9011, 16384}
    }};
    static constexpr Pair pair(bool duel, int index) {
        constexpr int clocks[] = {36864, 49152, 53248};
        Pair p = trade[index];
        if (duel) p.speed = clocks[index];
        return p;
    }

    struct Resource {
        int model, texture, motion, animation, rate;
    };
    static constexpr Resource front{0x60B, -1, 0x602, 0x604, 1024};
    static constexpr Resource rear{0x6B8, 0x6B6, 0x6B4, 0x6B5, 2048};
    static constexpr int group = 0x199;
    static SceneCamera camera() {
        SceneCamera c;
        c.type = SceneCamera::Type::orthographic;
        c.lens.farZ = 8388608;
        c.eye = {0, 0, 49152};
        return c;
    }

    template<class Host>
    static void setup(bool duel, Host& host) {
        host.camera(camera());
        for (int i = 0; i < 3; ++i) {
            host.load(i, false, front, group);
            host.load(i, true, rear, group);
            host.position(i, pair(duel, i));
            host.configureFront(i, 4096, 4096, front.rate, 1, 1);
        }
    }

    // 020C2B58 and 020BDBC0. Both animations go before either model.
    template<class Host>
    static void release(Host& host) {
        for (int i = 0; i < 3; ++i) {
            host.stop(i, false);
            host.stop(i, true);
            host.freeModel(i, false);
            host.freeModel(i, true);
        }
    }
};

} // namespace spectrobes
