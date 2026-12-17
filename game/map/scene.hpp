#pragma once

#include "transition.hpp"

namespace spectrobes::map {

enum class Pass {
    upload, input, tasks, resetGeometry, resetState, camera, field, draw,
    prepareOverlay, drawOverlay, endCamera, updateModels, finishCamera, extra
};

struct Scene {
    Transition transition;
    Field field;
    uint32_t layers = 0;
    bool overlay = false, showLayers = false, extraPass = false;

    // 0209708C. Only resolve a map exit after submission. The local task
    // can change both the layer configuration and the pending exit.
    template<class Host>
    Target tick(Save& save, Host& host) {
        host.run(Pass::upload);
        host.run(Pass::input);
        host.run(Pass::tasks);
        host.run(Pass::resetGeometry);
        host.run(Pass::resetState);
        host.run(Pass::camera);
        host.run(Pass::field);
        host.run(Pass::draw);

        constexpr uint32_t pair = (1 << 2) | (1 << 3);
        if (overlay) {
            if (showLayers) layers |= pair;
            else layers &= ~pair;
            host.run(Pass::prepareOverlay);
            host.run(Pass::drawOverlay);
        } else if (!field.scripted) layers &= ~pair;

        host.run(Pass::endCamera);
        host.run(Pass::updateModels);
        host.run(Pass::finishCamera);
        if (extraPass) host.run(Pass::extra);
        host.swapBuffers(3);
        return transition.tick(host.atRoot(), save, field, host);
    }
};

} // namespace spectrobes::map
