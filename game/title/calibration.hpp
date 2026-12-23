#pragma once

#include "../sound/microphone.hpp"
#include "menu_input.hpp"

namespace spectrobes::title {

struct Calibration {
    enum Phase : uint8_t { initialize, start, listen, stop, idle };
    Phase phase = initialize;
    MicrophoneMeter meter;
    VoiceSamples samples{};
    bool visible = false;

    // Each sprite masks part of the unfilled end of the bar. A final
    // fragment smaller than eight pixels selects a partial tile.
    struct Mask { int x = 512, width = 0; };
    std::array<Mask, 8> masks{};

    // 0209C94C
    void draw() {
        masks.fill({});
        unsigned slot = 0;
        int right = 224;
        int remaining = 192 - meter.level;
        while (remaining > 0 && slot < masks.size()) {
            const int tile = remaining >= 32 ? 32 : remaining >= 16 ? 16 : 8;
            right -= tile;
            masks[slot++] = {right, std::min(tile, remaining)};
            remaining -= tile;
        }
    }

    // 0209CD04, 0209CC6C, 0209C94C, 0209C920. The stop service
    // waits for the capture device to finish before returning.
    template<class Service>
    void tick(unsigned gain, Service& service) {
        switch (phase) {
            case initialize:
                service(Action::setupMic);
                service(Action::setGain, gain);
                phase = idle;
                break;
            case start:
                samples.fill(0);
                service(Action::startMic, 256, 0x105d);
                meter.next = 0;
                meter.peaks.fill(0);
                phase = listen;
                break;
            case listen: {
                const int amplitude = meter.peak(samples);
                meter.push(amplitude >= 1024 ? amplitude : 0);
                draw();
                break;
            }
            case stop:
                service(Action::stopMic);
                phase = idle;
                break;
            case idle: break;
        }
    }

    template<class Service>
    void toggle(Service& service) {
        visible = phase != listen;
        phase = visible ? start : stop;
        if (!visible) masks.fill({});
        service(visible ? Action::showMeter : Action::hideMeter);
    }
};

} // namespace spectrobes::title
