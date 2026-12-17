#pragma once

#include "transition.hpp"
#include <array>
#include <cstddef>

namespace spectrobes::excavation {

// 020A7700, called after the local task stack advances in WakeUp step 1.
struct Awakening {
    enum class Phase : uint16_t {
        waiting, selecting, confirming, preparing, idle, restoring, closing, closed = 0xffff
    };
    enum class Action {
        cancelSound, updateSelection, updateCursor, confirmed, finishSelection,
        prepareRecord, prepareSprites, prepared, resetDisplay, releaseMain,
        resetResources, releaseItem, restoreCarousel
    };
    struct Input {
        bool b, touch;
        uint16_t x, y;

        bool cancel() const {
            return b || (touch && x >= 222 && x < 254 && y >= 2 && y < 34);
        }
    };
    struct Record {
        uint16_t id;
        uint8_t value, flags;
    };

    Phase phase = Phase::waiting;
    int16_t elapsed = 0, exitTicks = 0;
    uint16_t selection = 0;
    Record selected{};
    std::array<uint8_t, 6> spriteFlags{};
    bool cancelAnimation = false;

    // The selection indexes the four-byte records at save data + 0x12E8.
    // The caller supplies the currently available records and resource hooks.
    template<class Run>
    void tick(Transition& fade, Input input, const Record* records, std::size_t count, Run&& run) {
        if (!fade.ready) return;
        switch (phase) {
        case Phase::waiting:
            if (elapsed < 60) ++elapsed;
            if (elapsed < 60 || !input.cancel()) return;
            run(Action::cancelSound);
            cancelAnimation = true;
            exitTicks = 0;
            phase = Phase::closing;
            break;
        case Phase::selecting:
            run(Action::updateSelection);
            run(Action::updateCursor);
            break;
        case Phase::confirming:
            if (!run(Action::confirmed) || selection >= count) return;
            selected = records[selection];
            selected.flags &= 1;
            phase = Phase::preparing;
            run(Action::finishSelection);
            run(Action::prepareRecord);
            run(Action::prepareSprites);
            for (auto& flags : spriteFlags) flags |= 2;
            break;
        case Phase::preparing:
            if (!run(Action::prepared)) return;
            run(Action::resetDisplay);
            run(Action::releaseMain);
            run(Action::resetResources);
            for (unsigned i = 0; i < 9; ++i) run(Action::releaseItem, i);
            break;
        case Phase::restoring:
            run(Action::restoreCarousel);
            break;
        case Phase::closing:
            if (++exitTicks >= 40) {
                phase = Phase::closed;
                fade.finish();
            }
            break;
        case Phase::idle:
        case Phase::closed:
            break;
        }
    }
};

} // namespace spectrobes::excavation
