#pragma once

#include "../game/core/object_list.hpp"
#include <cassert>

namespace object_test {
using List = spectrobes::ObjectList<unsigned>;

inline void testObjects() {
    List list(3);
    auto parent = list.insert(1);
    auto child = list.insert(2, 0, parent);
    assert(list.find(parent)->children == 1);
    unsigned order = 0;
    auto tick = [&] {
        list.tick([&](auto& object) {
            order = order * 10 + object.kind;
            if (object.kind == 2) list.insert(3, 1);
            return object.kind != 2;
        }, [](auto&) {}, [](auto&) {});
    };
    tick();
    assert(!list.find(child) && order == 21);
    tick();
    assert(!list.find(parent)->children && order == 2131);
    auto replacement = list.insert(4);
    assert(replacement != child && !list.find(child) && list.find(replacement));
}

#ifdef REFERENCE_TEST
extern "C" void objectReplay(const int* p, unsigned* out) {
    List list(32);
    unsigned serial = 0;
    for (int frame = 0; frame < 64; ++frame) {
        const unsigned paused = *p++, remove = *p++;
        for (int i = 0; i < 2; ++i) {
            const auto id = list.insert(++serial, *p++);
            *out++ = id;
            if (auto* obj = list.find(id)) obj->paused = (paused >> i) & 1;
        }
        unsigned trace = 0;
        auto mark = [&](unsigned kind, int phase) { trace = trace * 257 + kind*4 + phase; };
        list.tick([&](auto& obj) {
            mark(obj.kind, 1);
            return !(remove & (1u << (obj.kind % 16)));
        }, [&](auto& obj) { mark(obj.kind, 2); }, [&](auto& obj) { mark(obj.kind, 3); });
        *out++ = trace;
    }
}
#endif
} // namespace object_test
