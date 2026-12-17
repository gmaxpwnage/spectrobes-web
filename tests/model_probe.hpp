#pragma once

#include "../game/title/model_view.hpp"
#include <cstring>

#ifdef REFERENCE_TEST
namespace model_test {
using namespace spectrobes::title;

extern "C" int modelTest(const int16_t* table, const void* matrices, const int* in, int* out) {
    Controller controller;
    ModelView view;
    auto& menu = controller.menu;
    auto& prompt = menu.prompt;
    menu.page = *in++;
    menu.itemCount = *in++;
    controller.input.animation = *in++;
    prompt.foreground.mode = *in++;
    prompt.backdrop.hidden = *in++;
    for (auto* model : {&prompt.foreground, &prompt.backdrop}) {
        model->depth = *in++;
        for (int& component : model->scale) component = *in++;
    }
    for (int i = 0; i < 3; ++i) {
        auto& model = prompt.models[i];
        auto& slot = menu.slots[i];
        slot.angle = *in++;
        slot.tilt = *in++;
        slot.pressDepth = *in++;
        model.x = *in++;
        model.y = *in++;
        model.depth = *in++;
        model.hidden = *in++;
        model.transformMode = *in++;
        model.animationMode = *in++;
        for (auto* v : {&model.scale, &model.position, &model.size,
                        &model.savedPosition, &model.savedSize})
            for (int& component : *v) component = *in++;
    }
    spectrobes::Camera camera;
    std::memcpy(&camera, matrices, sizeof(camera));
    controller.hitSize = {3150, 3150, 16};
    int* start = out;
    auto write = [&](Triple v) { for (auto value : v) *out++ = value; };
    view.update(controller, {nullptr, table}, [&](ModelView::Layer layer, int, const Pose& pose, int) {
        *out++ = int(layer);
        write(pose.scale);
        for (auto& row : pose.rotation.rows) write(row);
        write(pose.position);
    });
    if (menu.page != 2) {
        for (int i = 0; i < menu.itemCount; ++i) {
            write(view.items[i].center);
            *out++ = view.hit(controller, camera, i, {in[0], in[1]});
        }
    }
    return int(out - start);
}

} // namespace model_test
#endif
