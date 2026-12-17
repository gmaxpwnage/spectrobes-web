#pragma once

#include "combat.hpp"

namespace spectrobes::battle {

// The team controller grants one slot permission to act. A unit callback
// consumes that permission and supplies the delay before the next slot.
struct Turns {
    enum class Phase { countdown, ready, recovery };
    struct Slot {
        bool present = false;
        uint16_t interval = 0, recovery = 0, action = 0, chargedAction = 0;
    };
    std::array<Slot, 3> slots{};
    Phase phase = Phase::countdown;
    uint16_t current = 0, granted = 0, remaining = 30;

    // 0209EAB8, 0209EA54, 0209E9BC. An absent slot is skipped on
    // rotation. A knocked-out unit still occupies a one-tick turn.
    void tick(const Team& team) {
        switch (phase) {
            case Phase::countdown:
                if (!--remaining) {
                    granted = 1;
                    phase = Phase::ready;
                }
                return;
            case Phase::ready:
                if (!slots[current].present) remaining = 1;
                else if (granted) return;
                phase = Phase::recovery;
                return;
            case Phase::recovery:
                if (--remaining) return;
                for (unsigned i = 0; i < slots.size(); ++i) {
                    current = (current + 1) % slots.size();
                    if (!slots[current].present) continue;
                    remaining = team.hp[current] ? slots[current].interval : 1;
                    phase = Phase::countdown;
                    return;
                }
                // An empty roster would spin forever on hardware.
                remaining = 1;
        }
    }

    // 0209EB10. The command pass advances age before this callback.
    template<class Host>
    void act(unsigned index, uint16_t& age, Host& host) {
        if (current != index || !granted) return;
        granted = 0;
        const auto& slot = slots[index];
        remaining = slot.recovery;
        const bool charged = age == 360;
        if (charged) age = 0;
        host.effect(charged ? slot.chargedAction : slot.action);
    }

    // 0209EBA8 and 0209EBF4 cancel the turn with different delays.
    void skip(unsigned index, bool immediate) {
        if (current != index || !granted) return;
        granted = 0;
        remaining = immediate ? 1 : 60;
    }
};

} // namespace spectrobes::battle
