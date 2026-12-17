#pragma once

#include "prompt.hpp"

namespace spectrobes::title {

struct Slot {
    int16_t index = 0;
    uint16_t angle = 0;
    bool loaded = false;
    int32_t pressDepth = 0, intensity = 63;
    uint16_t tilt = 0;
};

struct Menu {
    using Stage = Prompt::Stage;
    using Offsets = std::array<int32_t*, 2>;

    Prompt prompt;
    std::array<Slot, 3> slots{};
    std::array<int, 3> counts{3, 3, 1};
    Stage firstAction = Stage::firstChoice;
    uint8_t page = 0, requestedPage = 0, request = 0;
    int itemCount = 3;
    int16_t rotation = 0;
    bool back = false;
    uint16_t returnFlag = 0;
    uint8_t choice = 0, dialog = 0, display = 0;
    uint8_t options = 0;
    uint8_t revealFrame = 0;
    bool menuEntry = false, pendingDialog = false;
    uint32_t polygon = 0;
    uint16_t blend = 0, weights = 0;

    // 0209F8FC. Slot indices can be negative during a turn. The unused
    // marker survives normalization but still participates in angle math.
    void layout() {
        if (itemCount <= 0) return;
        const int spacing = 65536 / itemCount;
        for (int i = 0; i < itemCount && i < 3; ++i) {
            auto& slot = slots[i];
            if (slot.index != 255) {
                int index = slot.index % itemCount;
                if (slot.index > 255 && (slot.index - 255) % itemCount == 0)
                    slot.index = 255;
                else slot.index = int16_t(index < 0 ? index + itemCount : index);
            }
            slot.angle = uint16_t(rotation * 182 + slot.index * spacing);
        }
    }

    // 020A01BC. The return offset is consumed once, before wrapping.
    void resetLayout() {
        for (int i = 0; i < 3; ++i) {
            if (i < itemCount) {
                slots[i].tilt = 0x11c6;
                slots[i].index = int16_t(i - returnFlag);
            } else {
                slots[i].index = 255;
                auto& model = prompt.models[i];
                model.hidden = model.transformMode = model.animationMode = 1;
            }
        }
        returnFlag = 0;
    }

    // 0209E1C0. Back decrements a byte before the modulo operation.
    template<class Service>
    void changePage(Service& service) {
        constexpr int links[3][3] = {{0, 1, 0}, {1, -1, 0}, {-1, 0, 0}};
        const auto previous = page;
        if (page >= 3 || (!back && prompt.counter >= 3)) return;
        page = uint8_t(page + (back ? -1 : links[page][prompt.counter])) % 3;
        back = false;
        requestedPage = page;
        itemCount = counts[page];
        if (page == 0 && previous == 1) returnFlag = 1;
        if (page == 2) service(Action::enterLastPage);
        resetLayout();
        layout();
        for (int i = 0; i < 3; ++i) {
            auto& model = prompt.models[i];
            if (i < itemCount) {
                model.scale.fill(8);
                if (slots[i].loaded) model.hidden = 0;
                model.transformMode = model.animationMode = 0;
            }
            service(Action::bindSlot, page, i);
        }
        request = 3;
        prompt.spriteStage = SpriteStage::hide;
        prompt.stage = Stage::grow;
        prompt.counter = 0;
    }

    // 0209E95C. Entry via TitleMenu skips the touch prompt. Only frame
    // two can advance, even if the effect is already ready at frame one.
    template<class Service>
    void reveal(bool& ready, Service& service) {
        if (revealFrame) service(Action::updateEffect);
        if (ready && revealFrame == 2) {
            prompt.foreground.scale.fill(8192);
            request = 3;
            if (menuEntry) openMenu(service);
            else {
                prompt.stage = Stage::hold;
                prompt.spriteStage = SpriteStage::intro;
            }
        } else if (!revealFrame) {
            service(Action::setEffect, 1, 32768);
        }
        ++revealFrame;
    }

    // 0209E130. The two effect ticks straddle the completion test.
    template<class Service>
    void finish(bool& ready, Service& service) {
        service(Action::updateEffect);
        if (ready) {
            prompt.stage = Stage::hold;
            display = 2;
            prompt.backdrop.hidden = 1;
            for (auto& model : prompt.models)
                model.hidden = model.transformMode = model.animationMode = 1;
            service(Action::finishEffect, 1);
            service(Action::startEffect, 7, 6);
        } else {
            service(Action::setEffect, 1, 32768);
        }
        service(Action::updateEffect);
    }

    // 0209E0F4
    template<class Service>
    void startExit(Service& service) {
        service(Action::setEffect, 0, 32768);
        service(Action::clearDisplay);
        prompt.mode = 1;
        service(Action::setMode, prompt.mode);
        prompt.stage = Stage::finish;
    }

    // 0209E088, 0209E06C, 0209DFFC
    void choose(Offsets offsets) {
        choice = uint8_t(prompt.stage) - uint8_t(Stage::firstChoice);
        dialog = choice == 2 ? 6 : 1;
        prompt.stage = Stage::hold;
        prompt.resetOffsets(offsets);
    }

    // Shared by direct menu entry and recovery after a save notice.
    void prepareModels(bool hide) {
        prompt.spriteStage = SpriteStage::steady;
        prompt.backdrop.hidden = 0;
        prompt.backdrop.scale.fill(81920);
        prompt.backdrop.depth = 20480;
        for (auto& model : prompt.models) {
            model.hidden = model.transformMode = model.animationMode = hide;
            if (hide) continue;
            model.scale.fill(8);
            model.x = model.y = 8192;
            model.depth = 16384;
            model.size.fill(8192);
            model.savedSize = model.size;
            model.savedPosition = model.position;
        }
        polygon |= 0x1f00;
        blend = 0x1e41;
        weights = 0x040c;
    }

private:
    template<class Service>
    void openMenu(Service& service) {
        service(Action::prepareMenu);
        prepareModels(pendingDialog);
        prompt.setup(service, true);
        prompt.stage = pendingDialog ? Stage::hold : Stage::grow;
        if (pendingDialog) prompt.foreground.mode = 4;
        service(Action::fadeIn);
    }
};

} // namespace spectrobes::title
