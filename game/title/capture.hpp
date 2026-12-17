#pragma once

#include "controller.hpp"
#include "tile_grid.hpp"

namespace spectrobes::title {

// The title uses bank D, offset zero. The copy destination is a separate
// texture offset. A renderer handles these requests in the order emitted.
enum class CaptureCommand { capture, swap, copyTexture, saveDisplay, restoreDisplay, draw };

struct Capture {
    TileGrid grid;
    bool ready = false, active = false, queued = false;
    bool forced = false, continuous = false, blocked = true;
    bool captured = false, needsSwap = false;
    bool preserveDisplay = true;
    int textureOffset = 0;

    // 0209735C. Menu touches use the nearest intersection. The divisor is
    // truncated before rounding the pen coordinates to the nearest tile.
    static int pick(Point pen) {
        if (pen.x < 0 || pen.x >= 256 || pen.y < 0 || pen.y >= 192) return -1;
        constexpr int dx = 256 / (TileGrid::columns - 1);
        constexpr int dy = 192 / (TileGrid::rows - 1);
        return (pen.y + dy / 2) / dy * TileGrid::columns + (pen.x + dx / 2) / dx;
    }

    // 020966F8. Connect to SceneState's service callback. The caller can
    // forward unrelated actions to storage, audio and model services.
    template<class Render>
    bool handle(Controller& controller, Input input, Action action, int a, int b, Render& render) {
        switch (action) {
            case Action::setMode: grid.mode = TileGrid::Mode(a); break;
            case Action::blockEffectInput: blocked = a; break;
            case Action::finishEffect: continuous = a; break;
            case Action::pressSlot: grid.reset(); break;
            case Action::setEffect: // 02096674
                forced = a;
                if (forced) textureOffset = b;
                else {
                    active = ready = false;
                    grid.reset();
                }
                break;
            case Action::clearDisplay: // 02095834
                active = ready = queued = preserveDisplay = continuous = false;
                grid.done = true;
                grid.expanded = false;
                grid.reset();
                break;
            case Action::startEffect:
                active = queued = true;
                activate(render);
                grid.start(a, b);
                break;
            case Action::updateEffect:
                update(input, render);
                break;
            default: return false;
        }
        controller.ready = ready;
        controller.effect = {active, grid.expanded, !grid.waiting && grid.done};
        return true;
    }

private:
    // 02097210. Consume a captured frame once, even if another scripted
    // animation starts before the old one has restored the display.
    template<class Render>
    void activate(Render& render) {
        render(CaptureCommand::saveDisplay, preserveDisplay);
        if (captured) {
            render(CaptureCommand::copyTexture, textureOffset);
            captured = false;
        }
    }

    // 02096B60. Capturing, swapping and activating happen on separate ticks.
    template<class Render>
    void update(Input input, Render& render) {
        const bool touch = input.down && !blocked;
        if (ready && ((!active && queued) || (active && grid.done && !continuous)
                      || (forced && touch && grid.done))) {
            grid.done = active;
            active = !active;
            queued = false;
            if (active) {
                activate(render);
                grid.reset();
            } else {
                render(CaptureCommand::restoreDisplay, 0);
                if (!forced) ready = false;
            }
        }
        if (!active && ready && !forced) queued = true;
        if (ready && needsSwap) {
            render(CaptureCommand::swap, 1);
            needsSwap = false;
        }
        if (!ready && !active && (touch || forced)) {
            // 02096D80. 256x192 pixels, bank D, blend coefficients 8 and 8.
            render(CaptureCommand::capture, 0x80330808u);
            ready = captured = needsSwap = true;
        }
        if (active || continuous) {
            grid.tick(touch ? pick(input.pen) : -1, continuous);
            render(CaptureCommand::draw, 0);
        }
    }
};

} // namespace spectrobes::title
