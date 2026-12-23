// The script stack of the ARM9 (02011B44 to 02011D90).
#pragma once

#include <cassert>
#include <vector>

#include "../game/core/script_stack.hpp"

namespace script_stack_test {
using spectrobes::ScriptStack;

// A callback asks for one move and has a result.
struct Entry { int move; uint32_t script; int result; };
inline void move(ScriptStack& stack, int kind, uint32_t script) {
    switch (kind) {
    case 1: stack.next(); break;
    case 2: stack.jump(script); break;
    case 3: stack.call(script); break;
    case 4: stack.insert(script); break;
    case 5: stack.drop(); break;
    }
}
struct Host {
    ScriptStack& stack;
    const Entry* entries;  // `width` for each script
    unsigned width;
    std::vector<int> seen;
    int callback(uint32_t script, uint16_t step) {
        seen.push_back(int(script * width + step));
        const Entry& entry = entries[script * width + step];
        move(stack, entry.move, entry.script);
        return entry.result;
    }
};
inline void testScriptStack() {
    ScriptStack stack;
    // Script 0 calls script 1 and then ends; script 1 waits for a frame.
    const Entry entries[]{{1, 0, 2}, {0, 0, 1}, {1, 0, 0}, {0, 0, 1}};
    Host host{stack, entries, 2, {}};
    assert(!stack.run(host));
    stack.jump(0), stack.call(1);
    assert(stack.run(host) && stack.level == 1 && stack.run(host) && stack.level == 0 && !stack.run(host));
    assert((host.seen == std::vector<int>{2, 3, 0, 1}));
    stack.insert(1);
    assert(stack.level == 1 && stack.levels[0].script == 1 && stack.levels[1].step == 1);
}
} // namespace script_stack_test

#ifdef REFERENCE_TEST
// state: the levels as script and step, then the level, what ran last (2), whether it moved and whether the game halts
extern "C" int scriptStack(int kind, int script, const int* entries, int width, int* state, int* seen) {
    using namespace script_stack_test;
    ScriptStack stack;
    int* at = state;
    for (auto& level : stack.levels) level.script = uint32_t(*at++), level.step = uint16_t(*at++);
    stack.level = uint16_t(at[0]), stack.shownLevel = uint16_t(at[1]), stack.shownStep = uint16_t(at[2]), stack.moved = at[3];
    std::vector<Entry> all;
    for (int i = 0; entries[3 * i] >= 0; ++i) all.push_back({entries[3 * i], uint32_t(entries[3 * i + 1]), entries[3 * i + 2]});
    Host host{stack, all.data(), unsigned(width), {}};
    int result = 0;
    if (kind == 0) result = stack.run(host);
    else move(stack, kind, uint32_t(script));
    at = state;
    for (const auto& level : stack.levels) *at++ = int(level.script), *at++ = level.step;
    at[0] = stack.level, at[1] = stack.shownLevel, at[2] = stack.shownStep, at[3] = stack.moved, at[4] = stack.overflow;
    for (int value : host.seen) *seen++ = value;
    *seen = -1;
    return result;
}
#endif
