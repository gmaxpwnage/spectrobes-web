// ASUE overlay 11. The game polls an external connection library. These
// callbacks describe the scene-side writes and scheduler decisions only.
#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// 020A6F9C. Error categories select one of thirteen messages. The rounded
// hundreds and thousands pass through halfwords before the comparisons.
inline int wifiMessage(int32_t code, int mode) {
    const int64_t n = code < 0 ? -int64_t(code) : code;
    const auto hundred = uint16_t(n / 100 * 100);
    const auto thousand = uint16_t(n / 1000 * 1000);
    auto between = [&](int a, int b) { return n >= a && n <= b; };
    if (n == 20100 || between(20102, 20107) || n == 20109 || between(20111, 20999) ||
        between(52004, 52098) || between(52104, 52198) || between(52204, 52298) ||
        hundred == 52300 || hundred == 53000 || hundred == 53100 || hundred == 53200) return 0;
    if (n == 20101 || thousand == 23000) return 1;
    if (n == 20108) return 2;
    if (n == 20110) return 3;
    if (hundred == 51200) return 4;
    if (hundred == 50000) return 5;
    if (between(51099, 51102) || between(51104, 51198) || between(51300, 51398)) return 6;
    if (n == 51103) return 7;
    if (between(52000, 52003) || between(52100, 52103) || between(52200, 52203)) return 8;
    if (n == 80430) return 9;
    if (mode < 0 || mode > 2) return 10;
    return thousand == 31000 ? 12 : 11;
}

struct WifiConnection {
    // Relative to scene+0xA8.
    int initialized = 0, failed = 0, detail = 0;             // +10, +14, +18
    uint32_t message = 0;                                    // +24
    int connected = 0, uploading = 0, active = 0, closing = 0; // +28, +2C, +744, +748
    enum class Step { clear, wait, cancel, status, close, ready, info, poll, begin, initialize, advance };

    // 020A6ED4. Fields outside this set survive.
    void reset() { initialized = uploading = closing = 0; message = 0; }

    template<class Host>
    int run(Step step, Host& host) {
        switch (step) {
        case Step::clear: // 020A6B64
            failed = detail = 0;
            host.clearError();
            host.next();
            return 2;
        case Step::wait: { // 020A6B90
            unsigned state = host.state();
            if (state <= 5 && state != 2) host.next();
            return 0;
        }
        case Step::cancel: // 020A6BD0
            host.cancel();
            host.next();
            return 2;
        case Step::status: { // 020A6BEC
            unsigned state = host.state();
            host.errorCode();
            if (state > 4 || state == 2) return 0;
            if (state == 3) closing = 1;
            const int code = host.errorCode();
            active = 0;
            failed = code != 0;
            if (state >= 3 || !failed) host.next();
            return 0;
        }
        case Step::close: // 020A6CA4
            host.close();
            active = closing = 1;
            message = 0;
            host.next();
            return 0;
        case Step::ready: // 020A6CE0
            if (host.ready()) {
                host.clearError();
                connected = 0;
                host.next();
            }
            return 0;
        case Step::info: // 020A6D1C
            if (connected) host.info();
            host.next();
            return 2;
        case Step::poll: { // 020A6D50
            host.process();
            if (!host.complete()) return 0;
            const auto error = host.error();
            if (error.code) {
                failed = 1;
                if (error.kind == 6) connected = 1;
                return 1;
            }
            connected = 1;
            host.next();
            return 0;
        }
        case Step::begin: // 020A6DC4
            if (connected) host.halt();
            host.prepare();
            host.mode(2);
            host.start();
            host.next();
            return 0;
        case Step::initialize: { // 020A6E0C
            failed = 0;
            host.clearError();
            host.clearBuffer(1792);
            host.clearBuffer(1792);
            const int status = host.initialize();
            if (status == 0) initialized = 1;
            if (status == 3) {
                failed = 1;
                message = 0x020F4044;
                return 1;
            }
            host.callbacks(0x02096178, 0x02096140);
            break;
        }
        case Step::advance: // 020A6EBC
            host.next();
            return 2;
        }
        host.next();
        return 0;
    }
};

} // namespace spectrobes
