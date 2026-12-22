// ASUE overlay 11. Directory tasks use scene+0x193C and a shared completion
// flag. Library calls are supplied by the host. No network is required.
#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

struct WifiDirectory {
    static constexpr int capacity = 100, stride = 176;
    int count = 0;
    bool opened = false, failed = false;
    bool complete = false, stopped = false;
    enum class Step { list, waitList, countEntries, filter, waitStop, stop, waitOpen, open };

    // 020A5EF4 accepts equal strings only if both terminate before byte 200.
    // Entries are 176 bytes apart, so the original can read into the next.
    static bool same(const uint8_t* a, unsigned size, const uint8_t* b, unsigned length) {
        for (unsigned i = 0; i < 200 && i < size && i < length; ++i) {
            if (a[i] != b[i]) return false;
            if (!a[i]) return true;
        }
        return false;
    }
    // 020A5E7C. The last word in a matching entry is its result.
    int32_t find(const uint8_t* records, unsigned size, const uint8_t* name, unsigned length) const {
        for (int i = 0; i < count && i < capacity; ++i) {
            unsigned offset = i * stride;
            if (offset + stride > size) break;
            if (same(records + offset, size - offset, name, length)) {
                auto p = records + offset + stride - 4;
                return int32_t(p[0] | p[1] << 8 | p[2] << 16 | uint32_t(p[3]) << 24);
            }
        }
        return -1;
    }

    template<class Host>
    int run(Step step, Host& host) {
        switch (step) {
        case Step::list: // 020A5AAC
        case Step::countEntries: // 020A5B9C
            complete = false;
            if (!(step == Step::list ? host.list(capacity) : host.countEntries())) {
                failed = true;
                return 1;
            }
            host.next();
            return 2;
        case Step::waitList: // 020A5B0C
            if (complete) {
                if (host.error()) failed = true;
                host.next();
                if (count > capacity) count = capacity;
                if (count == 0) host.empty();
            }
            break;
        case Step::filter: // 020A5C00
            host.filter();
            host.next();
            break;
        case Step::waitStop: // 020A5C2C
            if (stopped) {
                opened = false;
                host.next();
            }
            break;
        case Step::stop: // 020A5C70
            stopped = false;
            if (!host.stop()) return 1;
            host.next();
            break;
        case Step::waitOpen: // 020A5CC4
            if (complete) {
                host.next();
                host.error();
                // The callback result overrides the library error flag.
                opened = host.result() == 0;
                failed = !opened;
            }
            break;
        case Step::open: // 020A5D60
            if (opened) host.halt();
            complete = false;
            if (!host.open()) {
                failed = true;
                return 1;
            }
            host.next();
            break;
        }
        return 0;
    }
};

} // namespace spectrobes
