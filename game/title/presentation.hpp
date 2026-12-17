#pragma once

#include "capture.hpp"
#include "model_view.hpp"
#include "scene.hpp"

namespace spectrobes::title {

// Keep view state for the lifetime of one title scene. The host supplies
// the active camera, angle table and device services. A screen capture
// can switch cameras before the model pass on the very same frame.
struct Presentation {
    Capture capture;
    ModelView models;

    template<class Host>
    void tick(SceneState& scene, int result, Input input, const AngleTables& angles, Host& host) {
        auto& controller = scene.controller;
        auto hit = [&](int index, Point pen) {
            return models.hit(controller, host.camera(), index, pen);
        };
        auto render = [&](CaptureCommand command, unsigned argument) {
            host.capture(command, argument, capture.grid);
        };
        auto service = [&](Action action, int a = 0, int b = 0) {
            if (capture.handle(controller, input, action, a, b, render)) return;
            if (action != Action::updateMenu) {
                host.service(action, a, b);
                return;
            }
            host.beginModels(capture.active);
            models.update(controller, angles, [&](ModelView::Layer layer, int index,
                                                   const Pose& pose, int intensity) {
                host.draw(layer, index, pose, intensity);
            });
            host.endModels();
        };
        scene.tick(result, input, hit, service);
    }
};

} // namespace spectrobes::title
