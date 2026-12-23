#pragma once

#include "../core/scene_manager.hpp"
#include <iterator>

namespace spectrobes::excavation {

enum class Scene { scratch, wakeUp, nameEntry, wifiNameEntry, idle };

// Numbered stages retain neutral names until their updates are recovered.
enum class Handler {
    none, startScratch, scratchIntro, digging, toolPanel, confirmExit, confirmFinish,
    scratch6, scratch7, scratch8, closeScratch,
    startWakeUp, wakeUp1, wakeUp2, startNameEntry, startWifiNameEntry,
    wifiNameUpdate, nameUpdate, closeWakeUp
};

// 020958A8, 020A1CE4, 020A1CA4, 020A1C64. Name entry shares teardown
// with awakening. The final awakening stage also uses the name updater.
constexpr Handler selectHandler(Scene scene, uint32_t step) {
    using H = Handler;
    constexpr H scratch[] = {H::startScratch, H::scratchIntro, H::digging, H::toolPanel,
        H::confirmExit, H::confirmFinish, H::scratch6, H::scratch7, H::scratch8, H::closeScratch};
    constexpr H wakeUp[] = {H::startWakeUp, H::wakeUp1, H::wakeUp2, H::nameUpdate};
    if (scene == Scene::idle) return H::none;
    if (step == shutdownStep) return scene == Scene::scratch ? H::closeScratch : H::closeWakeUp;
    switch (scene) {
    case Scene::scratch: return step < std::size(scratch) ? scratch[step] : H::none;
    case Scene::wakeUp: return step < std::size(wakeUp) ? wakeUp[step] : H::none;
    case Scene::nameEntry:
        if (step == 0) return H::startNameEntry;
        return step == 1 ? H::nameUpdate : H::none;
    case Scene::wifiNameEntry:
        if (step == 0) return H::startWifiNameEntry;
        return step == 1 ? H::wifiNameUpdate : H::none;
    default: return H::none;
    }
}

} // namespace spectrobes::excavation
