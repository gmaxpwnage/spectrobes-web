#pragma once

#include "scenes.hpp"
#include "../graphics/brightness.hpp"

namespace spectrobes::excavation {

// Overlay 5 installs the same three callbacks for Scratch and WakeUp.
// Their work buffers differ, but both expose the same post-fade flag.
struct Transition {
    enum class Task { idle, fadeIn, active, fadeOut };
    using Tasks = SceneStack<Task, Scene>;

    Tasks tasks{Task::idle};
    bool ready = false;

    void begin(Scene scene) {
        tasks.reset();
        ready = false;
        tasks.push({0, Task::fadeOut, scene});
        tasks.push({0, Task::active, scene});
        tasks.push({0, Task::fadeIn, scene});
    }

    void finish() {
        if (tasks.current().handler == Task::active) tasks.pop();
    }

    void tick(uint16_t& top, uint16_t& bottom) {
        tasks.tick([&](Task task, Scene) {
            if (task == Task::idle) return;
            if (task == Task::active) {
                ready = true;
                return;
            }
            if (task == Task::fadeIn) ready = false;
            const unsigned target = task == Task::fadeIn ? 0 : 31;
            if (fadeScreens(top, bottom, target)) tasks.pop();
        });
    }
};

} // namespace spectrobes::excavation
