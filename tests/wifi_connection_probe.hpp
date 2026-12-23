#pragma once
#include "../game/wifi/wifi_connection.hpp"
#include <cassert>

namespace wifi_test {
using Connection = spectrobes::WifiConnection;
struct Host {
    const int* in;
    int* out;
    struct Error { int code, kind; };
    int reads = 0;
    void next() { *out++ = 1; }
    void clearError() { *out++ = 2; }
    int state() { *out++ = 3; return in[0]; }
    void cancel() { *out++ = 4; }
    int errorCode() { *out++ = 5; return in[1 + reads++]; }
    void close() { *out++ = 6; }
    bool ready() { *out++ = 7; return in[3] != 0; }
    void info() { *out++ = 8; }
    void process() { *out++ = 9; }
    bool complete() { *out++ = 10; return in[3] != 0; }
    Error error() { *out++ = 11; return {in[1], in[4]}; }
    void halt() { *out++ = 12; }
    void prepare() { *out++ = 13; }
    void mode(int n) { assert(n == 2); *out++ = 14; }
    void start() { *out++ = 15; }
    void clearBuffer(int n) { assert(n == 1792); *out++ = 16; }
    int initialize() { *out++ = 17; return in[0]; }
    void callbacks(int a, int b) { assert(a == 0x02096178 && b == 0x02096140); *out++ = 18; }
};

inline void testWifi() {
    assert(spectrobes::wifiMessage(-51103, 0) == 7);
    assert(spectrobes::wifiMessage(31001, 0) == 12);
    assert(spectrobes::wifiMessage(31001, 3) == 10);
    int in[] = {3, 0, 0, 0, 0}, out[16]{};
    Host host{in, out};
    Connection c;
    int status = c.run(Connection::Step::initialize, host);
    assert(status == 1 && c.failed == 1 && c.message == 0x020F4044);
    c.reset();
    assert(c.message == 0 && c.failed == 1);
}

#ifdef REFERENCE_TEST
extern "C" int wifiMessage(int code, int mode) { return spectrobes::wifiMessage(code, mode); }
extern "C" int wifiStep(int step, const int* in, int* out) {
    Connection c{in[5], in[6], in[7], uint32_t(in[8]), in[9], in[10], in[11], in[12]};
    Host host{in, out + 9};
    if (step == 11) c.reset(), out[0] = 0;
    else out[0] = c.run(Connection::Step(step), host);
    int i = 1;
    for (int x : {c.initialized, c.failed, c.detail, int(c.message), c.connected, c.uploading, c.active, c.closing})
        out[i++] = x;
    return int(host.out - out);
}
#endif
} // namespace wifi_test
