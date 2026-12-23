#pragma once

#include <cassert>
#include <cstring>
#include <type_traits>
#include "../game/graphics/transfer_list.hpp"

namespace transfer_test {
using namespace spectrobes::sprites;

inline void testTransfers() {
    std::vector<Transfer> list(2);
    auto& t = list[0];
    t.reserved = 123;
    uint16_t counter = 7;
    initializeTransfers(list, counter);
    assert(!counter && t.reserved == 123 && t.update == 0x0201C688);
    t.active = 1;
    t.wait = 1;
    t.count = 3;
    t.target = 4;
    const uint32_t words[] = {0x0201C688, 0x80000002, 2};
    TransferHost host;
    host.read = [&](uint32_t a) { return words[a / 4]; };
    runTransfers(list, host);
    assert(t.script == 12 && t.wait == 2 && t.source == 2);
    uint16_t buffer[] = {0, 42, 1, 2, 3};
    drawTransfers(list, [&](uint32_t a) { return buffer[a / 2]; },
                  [&](uint32_t a, uint16_t v) { buffer[a / 2] = v; });
    assert(buffer[4] == 42);
    t.flags = 0x83;
    list[1].flags = 3;
    settleTransfers(list);
    assert(!t.active && t.flags == 128 && list[1].flags == 3);
}
} // namespace transfer_test

#ifdef REFERENCE_TEST
extern "C" int transferRun(int op, uint8_t* records, int count, uint16_t* counter, uint32_t base,
                           uint32_t* words, uint16_t* buffer, uint32_t* events) {
    using namespace spectrobes::sprites;
    static_assert(sizeof(Transfer) == 64 && std::is_trivially_copyable_v<Transfer>);
    std::vector<Transfer> list(static_cast<std::size_t>(count));
    if (count) std::memcpy(list.data(), records, 64 * count);
    int n = 0;
    auto event = [&](uint32_t address, Transfer& t) {
        events[n++] = address;
        events[n++] = uint32_t(&t - list.data());
        events[n++] = t.script;
    };
    if (op == 0) initializeTransfers(list, *counter);
    if (op == 1) {
        TransferHost host;
        host.read = [&](uint32_t a) { return words[(a - base) / 4]; };
        host.update = event;
        host.command = [&](uint32_t a, Transfer& t) {
            event(a, t);
            return (a & 4) != 0;
        };
        runTransfers(list, host);
    }
    if (op == 2) {
        drawTransfers(list, [&](uint32_t a) { return buffer[(a - base) / 2]; },
                      [&](uint32_t a, uint16_t v) {
                          events[n++] = a;
                          events[n++] = v;
                          buffer[(a - base) / 2] = v;
                      });
    }
    if (op == 3) settleTransfers(list);
    if (count) std::memcpy(records, list.data(), 64 * count);
    return n;
}
#endif
