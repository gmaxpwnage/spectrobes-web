#pragma once

#include "../game/wifi/wifi_transfer.hpp"
#include <cassert>
#include <cstring>

namespace transfer_wifi_test {
struct Host {
    int* out;
    struct Error { int code, kind; };
    void log(int event, int a = 0, int b = 0) { *out++ = event; *out++ = a; *out++ = b; }
    uint32_t lock() { log(1); return 27; }
    void unlock(uint32_t saved) { log(2, saved); }
    uint32_t allocate(int heap, uint32_t size) { log(3, heap, size); return 0x02301230; }
    void free(int heap, uint32_t handle) { log(4, heap, handle); }
    void halt() { log(5); }
    void next() { log(6); }
    void disconnect() { log(7); }
    void releaseParty() { log(8); }
    void releaseItems() { log(9); }
    Error error() { log(10); return {-20101, 6}; }
    void report() { log(11); }
    void cancelRequest(uint32_t request) { log(12, request); }
};

inline void testWifiTransfer() {
    int out[32]{};
    Host host{out};
    spectrobes::WifiBuffers buffers;
    auto handle = buffers.allocate(4, host);
    assert(handle && buffers.slots[0] == handle);
    buffers.release(handle, host);
    assert(!buffers.slots[0]);
    spectrobes::WifiTransfer t;
    spectrobes::WifiConnection scene;
    t.status = t.failed;
    t.poll(scene, host);
    assert(scene.failed && scene.detail == 20101 && t.reason == 6);
}

#ifdef REFERENCE_TEST
extern "C" int wifiTransfer(int action, int arg, int* v, uint32_t* slots, int* out) {
    spectrobes::WifiBuffers buffers;
    std::memcpy(buffers.slots.data(), slots, sizeof(buffers.slots));
    spectrobes::WifiConnection scene;
    scene.failed = v[0];
    scene.detail = v[1];
    scene.uploading = v[2];
    spectrobes::WifiTransfer t{v[3], uint16_t(v[4]), uint8_t(v[5]), v[6], uint32_t(v[7]), uint32_t(v[8])};
    Host host{out};
    int result = 0;
    switch (action) {
    case 0: result = buffers.allocate(arg, host); break;
    case 1: buffers.release(arg, host); break;
    case 2: buffers.releaseAll(host); break;
    case 3: buffers.reset(); break;
    case 4: result = t.poll(scene, host); break;
    case 5: result = t.wait(scene, host); break;
    case 6: result = t.cleanup(scene, buffers, host); break;
    }
    std::memcpy(slots, buffers.slots.data(), sizeof(buffers.slots));
    int i = 0;
    for (int n : {scene.failed, scene.detail, scene.uploading, t.status, int(t.code), int(t.category), t.reason, result})
        v[i++] = n;
    return int(host.out - out);
}
#endif
} // namespace transfer_wifi_test
