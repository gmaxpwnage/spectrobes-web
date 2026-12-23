#pragma once

#include <cstdint>
#include <vector>

namespace spectrobes {

// Resident sequence dispatcher, 02010CA0–02010E9C. The global scene and
// its local callbacks use separate stacks with the same operations.
template<class Handler, class Context>
class SceneStack {
public:
    struct Frame {
        uint32_t id;
        Handler handler;
        Context context;
        uint32_t step = 0;
    };

    explicit SceneStack(Handler idle) : idleHandler(idle) { reset(); }

    void reset() {
        frames.clear();
        push({0x80000001u, idleHandler, {}});
    }

    const Frame& current() const { return frames.back(); }
    unsigned depth() const { return unsigned(frames.size()); }
    bool atRoot() const { return depth() == 1; }
    void push(Frame frame) { frames.push_back(frame); }

    Frame pop() {
        const Frame removed = current();
        frames.pop_back();
        if (frames.empty()) reset();
        return removed;
    }

    Frame replace(Frame frame) {
        const Frame removed = pop();
        push(frame);
        return removed;
    }

    void nextStep() { ++frames.back().step; }
    void setStep(uint32_t step) { frames.back().step = step; }
    Context setContext(Context context) {
        const Context previous = current().context;
        frames.back().context = context;
        return previous;
    }

    // A handler can request immediate redispatch after changing the stack.
    // Copy the active frame because the handler may remove it.
    template<class Invoke>
    void tick(Invoke invoke) {
        do {
            repeat = false;
            const Frame active = current();
            invoke(active.handler, active.context);
        } while (repeat);
    }

    void redispatch() { repeat = true; }

private:
    Handler idleHandler;
    std::vector<Frame> frames;
    bool repeat = false;
};

} // namespace spectrobes
