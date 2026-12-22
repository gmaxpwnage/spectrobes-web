#pragma once

#include "transition.hpp"
#include <algorithm>
#include <cstdlib>

namespace spectrobes::map {

// 02098748 pushes these tasks in reverse order. Popping the fade-out
// exposes the root and enables the exit switch in the same map frame.
struct Tasks {
    enum class Phase { fadeIn, field, fadeOut, done };
    Phase phase = Phase::fadeIn;
    int top = 16, bottom = 16;
    uint16_t entryDelay = 0;
    int exitDelay = 0;
    uint16_t pendingEvent = 0xffff;
    bool ready = false, fieldActive = false;
    int8_t savedMusic = 0;

    // 02099934, 020997B8. A second trigger cannot replace a queued script.
    void queue(Field& field, uint16_t event) {
        if (field.scripted) return;
        field.scripted = true;
        pendingEvent = event;
    }

    void cancel(Field& field) {
        field.scripted = false;
        pendingEvent = 0xffff;
    }

    template<class Host>
    uint16_t tick(Field& field, Save& save, Transition& transition, bool& showLayers, Host& host) {
        switch (phase) {
            case Phase::fadeIn:
                if (entryDelay) --entryDelay;
                else fadeIn(field, save, transition, host);
                break;
            case Phase::field:
                return update(field, save, transition, showLayers);
            case Phase::fadeOut:
                if (exitDelay > 0) --exitDelay;
                else fadeOut();
                break;
            case Phase::done: break;
        }
        return 0xffff;
    }

private:
    // 02099AF0. Completion tests the sum before either screen steps.
    template<class Host>
    void fadeIn(Field& field, Save& save, Transition& transition, Host& host) {
        host.setVolume(0, 13);
        const int sum = top + bottom;
        auto step = [](int brightness) {
            return std::clamp(brightness + (brightness < 0) - (brightness > 0), -16, 16);
        };
        top = step(top);
        bottom = step(bottom);
        if (sum) return;
        phase = Phase::field;
        const auto event = host.entryEvent();
        if (event == 0xfffe) {
            transition.pendingMusic = true;
            const auto previous = save.location.previous;
            transition.musicDelay = previous == 4 || previous == 6 || previous == 7 ? 0 : 90;
        } else {
            queue(field, event);
            if (event == 618) transition.pendingMusic = true;
        }
        save.fieldMusic = savedMusic = transition.music;
        ready = true;
    }

    // 02099648, 0209971C. An exit takes precedence over a pending event, and
    // an event waits until a beaten boss has left the map.
    uint16_t update(const Field& field, Save& save, Transition& transition, bool& showLayers) {
        fieldActive = true;
        if (field.request != Exit::idle) {
            phase = Phase::fadeOut;
            if (field.request == Exit::battle) transition.delay = 96;
            return 0xffff;
        }
        uint16_t started = 0xffff;
        if (pendingEvent != 0xffff && !field.bossEvent) {
            save.location.enter(5);
            started = pendingEvent;
            save.encounter.origin = pendingEvent;
            pendingEvent = 0xffff;
        }
        showLayers = false;
        return started;
    }

    // 020999CC. Unlike entry, only the previous top value gates completion.
    void fadeOut() {
        const int previous = top;
        auto step = [](int brightness) {
            return std::clamp(brightness + (brightness < 0 ? -1 : 1), -16, 16);
        };
        top = step(top);
        bottom = step(bottom);
        if (std::abs(previous) >= 16) phase = Phase::done;
    }
};

} // namespace spectrobes::map
