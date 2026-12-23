#pragma once

#include "scene_stack.hpp"
#include <algorithm>
#include <array>

namespace spectrobes {

// 020078EC. Resident handlers carry the high bit. Other handlers may
// only run while one of four loader slots contains their overlay.
struct LoadedOverlays {
    std::array<uint32_t, 4> slots;

    bool contains(uint32_t id) const {
        return (id & 0x80000000u) || std::find(slots.begin(), slots.end(), id) != slots.end();
    }
};

constexpr uint32_t shutdownStep = 0x7fffffff;

// Each scene can run a separate stack for local callbacks such as fades.
template<class Scene, class Context>
class SceneManager {
public:
    using Stack = SceneStack<Scene, Context>;
    Stack scenes;

    explicit SceneManager(Scene idle) : scenes(idle) {}

    // 02010AF0
    template<class Dispatch>
    void update(const LoadedOverlays& loaded, Dispatch dispatch) {
        if (!loaded.contains(scenes.current().id)) return;
        scenes.tick([&](Scene scene, Context context) {
            dispatch(scene, context, scenes.current().step);
        });
    }

    // 02010BC0. Skip duplicate shutdown notifications.
    template<class Dispatch>
    void leave(const LoadedOverlays& loaded, Dispatch dispatch) {
        if (scenes.atRoot()) return;
        if (scenes.current().step != shutdownStep) {
            scenes.setStep(shutdownStep);
            update(loaded, dispatch);
        }
        if (!scenes.atRoot()) scenes.pop();
    }

    template<class Dispatch>
    void change(typename Stack::Frame next, const LoadedOverlays& loaded, Dispatch dispatch) {
        leave(loaded, dispatch);
        scenes.push(next);
    }
};

} // namespace spectrobes
