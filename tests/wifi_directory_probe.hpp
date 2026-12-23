#pragma once
#include "../game/wifi/wifi_directory.hpp"
#include <cassert>

namespace wifi_directory_test {
using Directory = spectrobes::WifiDirectory;
struct Host {
    int* events;
    const int* args;
    void next() { *events++ = 1; }
    bool list(int n) { assert(n == 100); *events++ = 2; return args[0]; }
    bool countEntries() { *events++ = 3; return args[0]; }
    int error() { *events++ = 4; return args[1]; }
    void empty() { *events++ = 5; }
    void filter() { *events++ = 6; }
    bool stop() { *events++ = 7; return args[0]; }
    int result() { return args[2]; }
    void halt() { *events++ = 8; }
    bool open() { *events++ = 9; return args[0]; }
};
inline void testDirectory() {
    std::array<uint8_t, 201> bytes{};
    bytes.fill(1);
    bytes[200] = 0;
    assert(!Directory::same(bytes.data(), 201, bytes.data(), 201));
    bytes[199] = 0;
    assert(Directory::same(bytes.data(), 201, bytes.data(), 201));
}
#ifdef REFERENCE_TEST
extern "C" int wifiDirectory(int action, const int* v, int* out) {
    Directory d{v[0], bool(v[1]), bool(v[2]), bool(v[3]), bool(v[4])};
    Host host{out + 6, v + 5};
    out[0] = d.run(Directory::Step(action), host);
    out[1] = d.count;
    out[2] = d.opened;
    out[3] = d.failed;
    out[4] = d.complete;
    out[5] = d.stopped;
    return int(host.events - out);
}
extern "C" int wifiDirectoryFind(int count, const uint8_t* entries, const uint8_t* name) {
    Directory d;
    d.count = count;
    return d.find(entries, 17600, name, 201);
}
#endif
} // namespace wifi_directory_test
