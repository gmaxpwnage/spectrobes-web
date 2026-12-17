#pragma once

#include "menu_input.hpp"

namespace spectrobes::title {

struct Controller {
    using Stage = Prompt::Stage;

    Menu menu;
    MenuInput input;
    Effect effect{};
    bool ready = false;
    Triple hitSize{};
    Triple eye{}, target{};
    int cameraScale = 0;

    // 0209F3C8. Asset IDs identify entries in the game's archive. The
    // loader owns their storage and the shared model and texture bindings.
    template<class Service>
    void initialize(Service& service) {
        eye = {0, 0, 40960};
        target = {};
        cameraScale = 12288;
        service(Action::resetCamera);
        menu.rotation = 225;
        auto& prompt = menu.prompt;
        prompt.setSpacing(menu.itemCount);

        constexpr int foreground = 3, shared = 4, backdrop = 5;
        service(Action::loadModel, foreground, 0x5d8);
        service(Action::loadLocalizedTexture, foreground, 0x691);
        service(Action::loadAnimation, foreground, 0x5c9);
        prompt.foreground.mode = 4;
        prompt.foreground.depth = 12288;

        service(Action::loadModel, shared, 0x5d4);
        service(Action::loadTexture, shared, 0x5ce);
        service(Action::loadTexture, shared, 0x5cf);
        service(Action::unloadPage);
        service(Action::loadPage, menu.page);
        menu.resetLayout();
        menu.layout();

        constexpr int secondaryModels[] = {0x5d5, 0x5d7, 0x5d6};
        for (int i = 0; i < 3; ++i) {
            service(Action::loadModel, 6 + i, secondaryModels[i]);
            service(Action::loadAnimation, 6 + i, 0x5c8);
            auto& slot = menu.slots[i];
            slot.tilt = 0x11c6;
            slot.pressDepth = 0;
            slot.intensity = 63;
            auto& model = prompt.models[i];
            model.hidden = model.transformMode = model.animationMode = 1;
            model.scale.fill(64);
            model.size.fill(64);
            model.x = model.y = 0;
            model.position = model.savedPosition = {};
        }
        service(Action::loadModel, backdrop, 0x5d3);
        service(Action::loadTexture, backdrop, 0x5cd);
        prompt.backdrop.hidden = 1;
        prompt.backdrop.scale.fill(64);
        prompt.backdrop.depth = 12288;
        hitSize = {0xc4e, 0xc4e, 16};
        input.pending = true;
        input.animation = -1;
        menu.revealFrame = 0;
        prompt.stage = Stage::idle;
        menu.request = 2;
    }

    // 0209DFB0. Render after the active handler, using its new request.
    template<class HitTest, class Service>
    void tick(Input controls, Menu::Offsets offsets, HitTest hit, Service& service) {
        auto& prompt = menu.prompt;
        switch (prompt.stage) {
            case Stage::initialize: initialize(service); break;
            case Stage::idle:
            case Stage::hold:
            case Stage::stopped: break;
            case Stage::input: input.tick(menu, controls, hit, service); break;
            case Stage::reveal: menu.reveal(ready, service); break;
            case Stage::wait: prompt.wait(controls.touched, controls.pressed, effect, service); break;
            case Stage::grow: prompt.grow(menu.itemCount); break;
            case Stage::shrink: prompt.shrink(offsets); break;
            case Stage::changePage: menu.changePage(service); break;
            case Stage::finish: menu.finish(ready, service); break;
            case Stage::startExit: menu.startExit(service); break;
            case Stage::firstChoice:
            case Stage::secondChoice:
            case Stage::thirdChoice: menu.choose(offsets); break;
        }
        if (menu.request > 1) service(Action::updateMenu);
    }
};

} // namespace spectrobes::title
