#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace spectrobes::title {

using Triple = std::array<int32_t, 3>;

struct Model {
    int32_t mode = 0;
    int32_t x = 0, y = 0, depth = 0;
    int32_t hidden = 0;
    Triple scale{};
    int32_t transformMode = 0;
    Triple position{}, size{};
    int32_t animationMode = 0;
    Triple savedPosition{}, savedSize{};
};

struct Effect {
    bool active, expanded, complete;
};

enum class Action {
    timeout, confirmSound, startEffect, updateEffect, blockEffectInput,
    setupAlternate, setupAlternateLayers, setupAlternateModels, setupDefault, setMode,
    enterLastPage, loadPage, bindSlot, setEffect, clearDisplay, finishEffect,
    prepareMenu, setupSave, setupLayers, fadeIn, updateMenu,
    refreshSelection, pressSlot, sound, resetCamera, loadModel, loadTexture,
    loadAnimation, loadLocalizedTexture, unloadPage, loadSprites, updateSprites,
    showNotice, beginSaveNotice, resetCheck, clearLogo, drawLogo, prepareWarning,
    drawWarning, closeWarning, clearPalettes, scroll,
    restoreSprites, updateLabels, disposeSprites, loadBackground, releaseBackup, validateBackup,
    createDialogSprite, removeDialogSprite, beginText, drawText, endText,
    recordTime, prepareWrite, beginWrite, replaceNotice, freeNotice,
    prepareReward, grantReward, stopSound, saveBackup, prepareTextBuffers,
    setupMic, startMic, stopMic, setGain, openCalibration, closeCalibration,
    showMeter, hideMeter, saveGain, restoreMenu
};

enum class SpriteStage : uint8_t {
    load, show, idle, intro, hide, slide, restore, steady, dispose
};

struct Prompt {
    enum class Stage : uint8_t {
        initialize, idle, input, reveal, wait, grow, shrink, changePage,
        finish, startExit, firstChoice, secondChoice, thirdChoice, hold, stopped
    };

    Stage stage = Stage::wait;
    SpriteStage spriteStage = SpriteStage::hide;
    int32_t remaining = 0;
    uint16_t saveState = 0;
    bool saveChanged = false;
    bool alternate = false;
    uint16_t mode = 0, counter = 0, angleStep = 0;

    std::array<Model, 3> models{};
    Model foreground{}, backdrop{};
    std::array<uint8_t, 3> current{}, target{};

    // 0209E544. The countdown stops while the effect runs. Its flags may
    // change during updateEffect, so read the new values in the same frame.
    template<class Service>
    void wait(bool touched, uint16_t pressed, Effect& effect, Service service) {
        if (!effect.active) {
            remaining -= 167;
            if (remaining < 770000 && saveState == 1) changeSave(5);
            if (remaining < 0) {
                service(Action::timeout);
                return;
            }

            constexpr uint16_t aOrStart = 0x9;
            if (touched || (pressed & aOrStart)) {
                service(Action::confirmSound, 0, 25);
                if (saveState == 1) changeSave(5);
                else if (saveState == 2) changeSave(3);
                service(Action::startEffect, 7, 5);
            } else if (saveState == 2) {
                changeSave(3);
            }
        }

        service(Action::updateEffect);
        if (effect.expanded) expand();
        else if (effect.active) {
            foreground.depth -= 819;
            for (auto& axis : foreground.scale) axis -= 256;
        }

        if (!effect.complete) return;
        service(Action::blockEffectInput, 0);
        for (auto& model : models) {
            model.hidden = model.animationMode = 0;
            model.scale.fill(8);
            model.savedPosition = model.position;
            model.savedSize = model.size;
        }
        setup(service);
        stage = Stage::grow;
    }

    template<class Service>
    void setup(Service& service, bool enteringMenu = false) {
        if (alternate) {
            service(Action::setupAlternate);
            service(Action::setupAlternateLayers);
            service(Action::setupAlternateModels);
        } else {
            if (enteringMenu) {
                service(Action::setupSave, 0x6a4, 20);
                service(Action::setupLayers);
            }
            service(Action::setupDefault);
        }
        mode = 2;
        service(Action::setMode, mode);
    }

    // 0209E480. The first axis controls the clamp for all three axes.
    void grow(int32_t itemCount) {
        for (auto& model : models) {
            for (auto& axis : model.scale) axis += 128;
            if (model.scale[0] >= 2048) {
                model.scale.fill(2048);
                counter = 0;
                stage = Stage::hold;
                spriteStage = SpriteStage::restore;
            }
        }
        setSpacing(itemCount);
    }

    void setSpacing(int32_t itemCount) {
        angleStep = itemCount ? uint16_t((65536 / itemCount) / 1820) : 0;
    }

    // 0209E3B4. The two attached objects can be absent independently.
    void shrink(std::array<int32_t*, 2> offsets) {
        resetOffsets(offsets);
        for (auto& model : models) {
            for (auto& axis : model.scale) axis -= 128;
            if (model.scale[0] <= 8) {
                model.scale.fill(8);
                model.hidden = 1;
                stage = Stage::changePage;
            }
        }
    }

    void resetOffsets(std::array<int32_t*, 2> offsets) {
        current.fill(0);
        target.fill(2);
        for (auto offset : offsets)
            if (offset) *offset = 256 << 16;
    }

private:
    void changeSave(uint16_t state) {
        saveState = state;
        saveChanged = true;
    }

    void expand() {
        foreground.mode = 4;
        backdrop.hidden = 0;
        if (models.front().depth > 8192) {
            for (auto& axis : backdrop.scale) axis = std::min(axis + 2048, 81920);
            backdrop.depth = std::min(backdrop.depth + 256, 20480);
        }
        for (auto& model : models) {
            model.transformMode = 0;
            if (model.depth > 4096) {
                model.x = std::min(model.x + 256, 8192);
                model.y = std::min(model.y + 256, 8192);
            }
            for (auto& axis : model.size) axis = std::min(axis + 512, 8192);
            model.depth = std::min(model.depth + 256, 16384);
        }
    }
};

} // namespace spectrobes::title
