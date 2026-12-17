#pragma once

#include "scene.hpp"

namespace spectrobes::title {

// Logical identities for the descriptors referenced by 020D8CD8.
// The host supplies the two resident links for non-selection exits.
enum class Destination { none, movie, map, launcher, wifiUtility, next, fallback };

constexpr unsigned overlay(Destination target) {
    switch (target) {
        case Destination::map:
        case Destination::movie: return 1;
        case Destination::launcher: return 10;
        case Destination::wifiUtility: return 11;
        default: return 0;
    }
}

struct Route {
    Destination target = Destination::none;
    uint32_t argument = 0;
};

struct Routes {
    std::array<std::array<uint32_t, 3>, 3> arguments{};
    bool nextAvailable = false;

    // 02098D18 installs these slots. 0209E1C0 replaces all three when
    // the carousel changes pages. The selected index is latched on exit.
    Route selected(unsigned page, unsigned index) const {
        using D = Destination;
        constexpr D destinations[3][3] = {
            {D::movie, D::launcher, D::map},
            {D::launcher, D::launcher, D::wifiUtility},
            {D::launcher, D::launcher, D::launcher}
        };
        if (page >= 3 || index >= 3) return {};
        return {destinations[page][index], arguments[page][index]};
    }
};

// The scene preserves the engine's display shadow, three bank settings
// and just bit 15 of EXMEMCNT. Other bits can change during the scene.
struct DisplayState {
    std::array<uint32_t, 297> shadow{};
    std::array<uint32_t, 3> banks{};
    uint16_t externalMemory = 0;
};

enum class Event {
    allocate, initializeClock, resetRenderer, initializeScene, installRoutes,
    advanceStep, input, updateSelection, uploadSprites, animateSprites,
    submitSprites, finishDrawing, checkNotice, releaseBackup, changeScene,
    setVolume, stopSound, clearScreen, enterMap, recordTime, stopDrawing,
    freeText, freeSprites, detachModel, freeModel, restoreDisplay, resetInput,
    releaseGraphics, releaseContext, clearContext, resetScene, freeRoutes,
    releaseEffects, closeAuxiliaryHeap, closeSceneHeap
};

struct Lifecycle {
    SceneState state;
    Routes routes;
    DisplayState saved;
    Scene scene = Scene::copyright;
    bool allocated = false, finished = false;
    bool textLoaded = false, spritesLoaded = false, modelLoaded = false;
    bool noticeActive = false;
    uint16_t currentScene = 0, previousScene = 0, lastSelection = 0;
    uint64_t timestamp = 0;

    // 02098FB0, 02098C0C and 02098AD8 share the allocation and display
    // prologue at 020992AC. Resource loading belongs to the host.
    template<class Host>
    void begin(Scene entry, uint16_t save, DisplayState& display, Host& host) {
        scene = entry;
        if (!allocated) {
            host(Event::allocate, 0x1ec8);
            allocated = true;
        }
        finished = false;
        lastSelection = 0;
        state.begin(entry, save);
        host(Event::initializeClock);
        saved = display;
        display.externalMemory &= 0x7fff;
        host(Event::resetRenderer);
        host(Event::initializeScene, int(entry));
        host(Event::installRoutes, entry == Scene::copyright ? 1 : 4);
        host(Event::advanceStep);
    }

    // 020993A8. A scene replacement synchronously shuts down the old
    // context. Snapshot the branch inputs before calling the host.
    template<class Host, class Tick>
    Route update(Host& host, Tick tick) {
        if (!allocated) return {};
        host(Event::input);
        tick(state);
        lastSelection = state.controller.menu.prompt.counter;
        host(Event::updateSelection, lastSelection);
        host(Event::uploadSprites);
        host(Event::animateSprites);
        host(Event::submitSprites);
        host(Event::finishDrawing);
        auto& menu = state.controller.menu;
        if (menu.prompt.saveChanged && host(Event::checkNotice)) {
            menu.prompt.saveChanged = false;
            noticeActive = false;
        }
        if (state.tasks.atRoot()) finished = true;
        if (!finished) return {};
        if (state.hasBackup) {
            host(Event::releaseBackup);
            state.hasBackup = false;
        }

        if (!state.exitRequested) {
            if (!routes.nextAvailable) {
                host(Event::changeScene, int(Destination::fallback));
                return {Destination::fallback};
            }
            host(Event::stopSound, 0);
            previousScene = currentScene;
            currentScene = 17;
            host(Event::changeScene, int(Destination::next));
            return {Destination::next};
        }

        const unsigned page = menu.page;
        const unsigned selection = menu.prompt.counter;
        const Route route = routes.selected(page, state.exitSelection);
        if (route.target != Destination::none)
            host(Event::changeScene, int(route.target), route.argument);
        if (page != 0) return route;
        if (selection == 0) {
            host(Event::setVolume, 0, 127);
            host(Event::stopSound, 0);
            host(Event::clearScreen);
        } else if (selection == 2) host(Event::enterMap);
        timestamp = host(Event::recordTime);
        return route;
    }

    // 02099C6C, 02099D84, 02099D48. A null context has no teardown.
    template<class Host>
    void close(DisplayState& display, Host& host) {
        if (!allocated) return;
        host(Event::stopDrawing);
        if (textLoaded) host(Event::freeText);
        if (spritesLoaded) host(Event::freeSprites);
        if (modelLoaded) {
            host(Event::detachModel);
            host(Event::freeModel);
        }
        textLoaded = spritesLoaded = modelLoaded = false;
        display.shadow = saved.shadow;
        display.banks = saved.banks;
        display.externalMemory = (display.externalMemory & 0x7fff) |
                                 (saved.externalMemory & 0x8000);
        host(Event::restoreDisplay);
        host(Event::resetInput);
        host(Event::releaseGraphics);
        host(Event::releaseContext);
        allocated = false;
        host(Event::clearContext);
        host(Event::resetScene);
        host(Event::freeRoutes);
        host(Event::releaseEffects);
        host(Event::closeAuxiliaryHeap);
        host(Event::closeSceneHeap);
    }
};

} // namespace spectrobes::title
