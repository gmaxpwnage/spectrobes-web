// The logos after the console is turned on (Seq_Copyright, overlay 6 02098FB0): what the scene loads and shows. The order
// of its steps is in scene.hpp.
#pragma once

#include <functional>

#include "../graphics/display_registers.hpp"
#include "scene.hpp"

namespace spectrobes::title {

struct LogoHost {
    std::function<void(const ScreenRegisters&, const ScreenRegisters&)> placeLayers;
    std::function<uint32_t(uint32_t)> word;                                // the tables of the overlay
    std::function<void(uint32_t from, uint32_t to, unsigned bytes)> copy;
    std::function<void(uint32_t to, unsigned bytes)> clear;
    std::function<void(unsigned file, unsigned slot)> loadPacked;          // 0201DFE0
    std::function<void(unsigned file, unsigned slot)> loadLocalized;       // 0201E184
    std::function<void(unsigned kind, unsigned slot, unsigned palette)> textPalette;  // 020215F4
    std::function<uint32_t(unsigned slot)> slot;
    std::function<int()> check;                                            // 02013D6C, one step of it
    std::function<int()> write;                                            // 02015258, the same for a new save
    std::function<void(Action, int)> warn;                                 // the messages about a damaged or new save
};

class LogoScene {
public:
    ScreenRegisters upperScreen, lowerScreen;

    explicit LogoScene(LogoHost h) : host(std::move(h)) {
        state.begin(Scene::copyright, 0);
        // 02099240
        upperScreen.control = 0x10210, upperScreen.layers = {0, 0x2090, 0, 0};
        lowerScreen.control = 0x211A10, lowerScreen.layers = {0, 0x2818, 0, 0x2010};
        upperScreen.brightness = lowerScreen.brightness = 0x401F;
        host.placeLayers(upperScreen, lowerScreen);
        // 020990B0
        host.copy(0x020D8844, host.slot(0), 2), host.copy(0x020D8844, host.slot(2), 2);
        host.loadPacked(0x670, 3), host.loadLocalized(0x69E, 13);
        // 02098164: the frame and the colors of the messages
        host.copy(0x020D6834, host.slot(11), 0x2000);
        host.copy(0x020D67D4, host.slot(2) + 13 * 32, 0x60);
        host.clear(host.slot(21), 0x800);
        host.textPalette(0, 3, 9);
    }

    // 020993A8
    void frame() {
        const auto task = state.tasks.current().handler;
        state.task(task == Task::check ? host.check() : task == Task::warning ? host.write() : 0, *this);
    }
    bool over() const { return state.tasks.atRoot(); }
    uint16_t brightness(bool lower) const { return lower ? state.bottom : state.top; }
    const SceneState& steps() const { return state; }
    void sync() { upperScreen.brightness = state.top, lowerScreen.brightness = state.bottom; }

    // The services that SceneState asks for
    void operator()(Action action, int value = 0, int = 0, int = 0, int = 0) {
        if (action == Action::drawLogo) draw(unsigned(value));
        else if (action == Action::clearLogo) host.clear(host.slot(21), 0x800);  // 0209A070
        else if (action == Action::clearPalettes) backdrop(0x020E0AFC);
        else {
            if (action == Action::prepareWarning) backdrop(0x020E0AF0);
            if (action == Action::closeWarning) backdrop(0x020D8840);
            if (host.warn) host.warn(action, value);
        }
    }

private:
    void backdrop(uint32_t color) { host.copy(color, host.slot(0), 2), host.copy(color, host.slot(2), 2); }
    static constexpr uint32_t none = 0xC53;
    LogoHost host;
    SceneState state;

    // 02099E74. A logo has a picture for each screen, with 16 or 256 colors, or leaves the screen empty.
    void draw(unsigned logo) {
        const auto show = [&](ScreenRegisters& r, unsigned colors, uint32_t colorCount, uint32_t color, uint32_t tiles, uint32_t map) {
            const auto file = [&](uint32_t table) { return host.word(table + 4 * logo); };
            r.control &= ~0xF0000u;
            if (file(color) == none) return;
            r.control |= 0x10000;
            const uint32_t count = file(colorCount);
            if (count == 16) r.layers[1] &= 0xFF7F;
            if (count == 256) r.layers[1] |= 0x80;
            host.loadPacked(file(color), colors), host.loadPacked(file(tiles), colors ? 9 : 5), host.loadPacked(file(map), colors ? 19 : 15);
        };
        show(upperScreen, 0, 0x020D88B0, 0x020D88BC, 0x020D8874, 0x020D8898);
        show(lowerScreen, 2, 0x020D8A9C, 0x020D88D4, 0x020D888C, 0x020D88A4);
    }
};

} // namespace spectrobes::title
