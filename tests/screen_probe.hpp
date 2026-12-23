// Shared by the comparisons of the screens' pictures: a host that reads the
// emulated memory, writes to its own buffers and records the other calls.
#pragma once

#ifdef REFERENCE_TEST
#include <cstring>

#include "../game/console/screen_host.hpp"

namespace screen_test {
constexpr uint32_t ramBase = 0x02000000, bufferBase = 0x02320000;

struct Engine {
    const uint8_t* ram;  // 4 MB from 02000000, before the original runs
    uint8_t* buffers;    // From `bufferBase`
    uint32_t* out;
    int count = 0;
    uint32_t next = bufferBase;

    template <class... Args>
    void log(Args... args) { ((out[count++] = uint32_t(args)), ...); }
    template <class T>
    T read(uint32_t at) const {
        T value;
        std::memcpy(&value, ram + (at - ramBase), sizeof value);
        return value;
    }

    spectrobes::screens::ScreenHost host() {
        using Host = spectrobes::screens::ScreenHost;
        Host h;
        const auto text = [this](const Host::Text& t) { log(t.mode, t.columns, t.rows, t.x, t.y); };
        h.buffer = [this](unsigned bytes, uint32_t tag) {
            const uint32_t at = next;
            next += (bytes + 31) & ~31u;
            log(1, bytes, tag);
            std::memset(buffers + (at - bufferBase), 0, bytes);
            return at;
        };
        h.write = [this](uint32_t at, const uint16_t* values, unsigned n) {
            if (at - bufferBase < 0x8000) std::memcpy(buffers + (at - bufferBase), values, 2 * n);
            else log(40, at, n);  // not a buffer of this case
        };
        h.copy = [this](uint32_t at, uint32_t from, unsigned bytes) {
            log(3, from, at, bytes);
            std::memcpy(buffers + (at - bufferBase), ram + (from - ramBase), bytes);
        };
        h.font = [this](unsigned font) { log(4, font); };
        h.ink = [this](unsigned a, unsigned b) { log(5, a, b); };
        h.text = [this, text](uint32_t at, uint32_t from, const Host::Text& t) { log(10, at, from), text(t); };
        h.message = [this, text](uint32_t at, unsigned id, const Host::Text& t) { log(11, at, id), text(t); };
        h.insertItem = [this](uint16_t item, unsigned field) { log(12, item, field); };
        h.insertNumber = [this](const uint16_t* digits, unsigned n) {
            log(13);
            for (unsigned i = 0; i < n; ++i) log(digits[i]);
        };
        h.wait = [this] { log(6); };
        h.upload = [this](uint32_t from, uint32_t to, unsigned bytes) { log(7, from, to, bytes); };
        h.queue = [this](uint32_t from, uint32_t to, unsigned bytes) { log(8, from, to, bytes); };
        h.sound = [this](unsigned bank, unsigned sound) { log(16, bank, sound); };
        h.half = [this](uint32_t at) { return read<uint16_t>(at); };
        h.word = [this](uint32_t at) { return read<uint32_t>(at); };
        return h;
    }
};

// Copies the fields of a state between its bytes and the native structure.
struct Codec {
    uint8_t* bytes;
    bool save;
    template <class T>
    void operator()(unsigned at, T& field) const {
        if (save) std::memcpy(bytes + at, &field, sizeof field);
        else std::memcpy(&field, bytes + at, sizeof field);
    }
};

template <class List>
int copyPlacements(const List& list, int* out) {
    int count = 0;
    for (const auto& p : list) {
        for (int value : {int(p.kind), int(p.layer), int(p.x), int(p.y), int(p.record), int(p.placing), int(p.data)}) *out++ = value;
        ++count;
    }
    return count;
}

template <class Item, class Run>
bool with(uint8_t* bytes, Run&& run) {
    Item item;
    std::memcpy(&item, bytes, sizeof item);
    const bool known = run(item);
    std::memcpy(bytes, &item, sizeof item);
    return known;
}
} // namespace screen_test
#endif
