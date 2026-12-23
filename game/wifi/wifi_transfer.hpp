#pragma once

#include "wifi_connection.hpp"

namespace spectrobes {

// ASUE overlay 11. The library's heap is separate from the form body.
// Slots hold opaque handles. Only the service owns the actual allocations.
struct WifiBuffers {
    std::array<uint32_t, 512> slots{};

    void reset() { slots.fill(0); } // 020A6F64

    // 020A6988. A full table still returns the allocation.
    template<class Host>
    uint32_t allocate(uint32_t size, Host& host) {
        const auto saved = host.lock();
        const auto handle = host.allocate(3, size + 1);
        for (auto& slot : slots) {
            if (slot) continue;
            slot = handle;
            break;
        }
        host.unlock(saved);
        return handle;
    }

    // 020A6908. Only the first matching entry is cleared.
    template<class Host>
    void release(uint32_t handle, Host& host) {
        if (!handle) return host.halt();
        for (auto& slot : slots) {
            if (slot != handle) continue;
            slot = 0;
            break;
        }
        const auto saved = host.lock();
        host.free(3, handle);
        host.unlock(saved);
    }

    template<class Host>
    void releaseAll(Host& host) { // 020A6EFC
        for (auto& slot : slots) {
            if (slot) host.free(3, slot);
            slot = 0;
        }
    }
};

struct WifiTransfer {
    // The reply handler publishes its result at 020F8084.
    enum Status { pending, success, failed, refused };
    int status = pending;
    uint16_t code = 0;
    uint8_t category = 0;
    int reason = 0;
    uint32_t request = 0, body = 0;

    // 020A5FE4. On a transport error the scene asks the library again
    // for the diagnostic pair, even if the reply handler stored an error.
    template<class Host>
    int poll(WifiConnection& scene, Host& host) {
        if (status == pending) return 0;
        if (status == failed) {
            auto error = host.error();
            scene.detail = int32_t(0u - uint32_t(error.code));
            reason = error.kind;
            category = failed;
            scene.failed = 1;
            host.report();
            host.cancelRequest(request);
        } else if (status == refused) {
            category = refused;
            scene.detail = code;
            scene.failed = 1;
            host.report();
        }
        host.next();
        return 0;
    }

    // 020A5F40 and 020A5F78 are separate scheduler entries.
    template<class Host>
    int wait(WifiConnection& scene, Host& host) {
        if (status != pending) {
            scene.uploading = 0;
            host.next();
        }
        return 0;
    }

    template<class Host>
    int cleanup(WifiConnection& scene, WifiBuffers& buffers, Host& host) {
        if (!scene.uploading) return 1;
        status = pending;
        host.disconnect();
        host.free(0, body);
        host.releaseParty();
        host.releaseItems();
        buffers.releaseAll(host);
        host.next();
        return 0;
    }
};

} // namespace spectrobes
