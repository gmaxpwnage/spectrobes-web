#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <vector>

namespace spectrobes::sprites {

// The third list alongside windows and sprites in overlays 7 and 8.
// Each frame selects a source for a short sequence of halfword writes.
struct Transfer {
    uint32_t active = 0, update = 0x0201C688, script = 0, field0C = 0;
    uint32_t source = 0, target = 0;
    uint16_t field18 = 0, reserved = 0;
    uint32_t field1C = 0;
    uint16_t wait = 0;
    uint8_t flags = 0, field23 = 0, count = 0;
    std::array<uint8_t, 27> work{};
};

// 0201C5B8 after allocation. The halfword at +26 is never initialized.
inline void initializeTransfers(std::vector<Transfer>& list, uint16_t& counter) {
    for (Transfer& t : list) {
        const auto reserved = t.reserved;
        t = Transfer{};
        t.reserved = reserved;
    }
    counter = 0;
}

struct TransferHost {
    std::function<uint32_t(uint32_t)> read;
    std::function<void(uint32_t, Transfer&)> update;
    std::function<bool(uint32_t, Transfer&)> command;
};

// 0201C490. A high-bit word is itself the first argument of 0201C68C.
// Explicit commands start with the script cursor already past the opcode.
inline void runTransfers(std::vector<Transfer>& list, const TransferHost& host) {
    for (Transfer& t : list) {
        if (!t.active || (t.flags & 1)) continue;
        if (t.update != 0x0201C688) host.update(t.update, t);
        if (--t.wait) continue;
        for (;;) {
            const uint32_t word = host.read(t.script);
            if (word & 0x80000000u) {
                t.wait = uint16_t(word);
            } else {
                t.script += 4;
                if (word == 0x0201C688) continue; // bx lr returns the nonzero list pointer
                if (word != 0x0201C68C) {
                    if (host.command(word, t)) continue;
                    break;
                }
                t.wait = uint16_t(host.read(t.script));
            }
            t.source = host.read(t.script + 4);
            t.script += 8;
            break;
        }
    }
}

// 0201C400 copies forward one halfword at a time, including on overlap.
inline void drawTransfers(const std::vector<Transfer>& list,
                          const std::function<uint16_t(uint32_t)>& read,
                          const std::function<void(uint32_t, uint16_t)>& write) {
    for (const auto& t : list) {
        if (!t.active || (t.flags & 1) || !t.source) continue;
        for (uint32_t i = 0; i < t.count; ++i)
            write(t.target + 2 * i, read(t.source + 2 * i));
    }
}

// 0201C54C
inline void settleTransfers(std::vector<Transfer>& list) {
    for (auto& t : list) {
        if (!t.active) continue;
        if (t.flags & 2) t.active = 0;
        t.flags &= 0xFC;
    }
}

} // namespace spectrobes::sprites
