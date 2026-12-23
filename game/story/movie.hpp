#pragma once

#include "../core/scene_manager.hpp"
#include "../core/location.hpp"
#include <cstdlib>

namespace spectrobes::movie {

enum class Handler { none, begin, update, close };
enum class Target { none, planetSelect, map, title, fallback };
enum class Task { idle, fadeOut, play, fadeIn };

// 020B03F4. The next word after the three callbacks belongs to another scene.
constexpr Handler route(uint32_t step) {
    if (step == shutdownStep || step == 2) return Handler::close;
    if (step == 1) return Handler::update;
    return step == 0 ? Handler::begin : Handler::none;
}

// 020B0C0C
constexpr const char* file(uint16_t scene) {
    if (scene == 0) return "Apl_Kan/AviOpeningMn_25.vx";
    if (scene == 17) return "Apl_Kan/AviDemoMn_25.vx";
    return "Apl_Kan/AviInGameMn_25.vx";
}

// 020B0494 and 020A13A4. Only the in-game return from scene 20
// replaces the saved map position and facing direction.
inline Target leave(Location& location) {
    switch (location.scene) {
        case 0: return Target::planetSelect;
        case 17: return Target::title;
        case 20:
            location.position = {0xf333, 0, -253952};
            location.heading = 0x7ff8;
            location.flags = 256;
            location.enter(14);
            return Target::map;
        default: return Target::fallback;
    }
}

struct Playback {
    static constexpr unsigned samples = 128, prebuffer = 4;
    unsigned channels = 1, blocksPerFrame = 0, capacity = 0;
    uint32_t frames = 0, writeSample = 0;
    uint64_t written = 0;
    bool playing = false, skipped = false, ended = false;

    // 020B0CC4. The decoder supplies the video rate in 16.16 format.
    void begin(unsigned tracks, uint32_t sampleRate, uint32_t videoRate) {
        *this = {};
        channels = tracks;
        blocksPerFrame = uint32_t((uint64_t(sampleRate) << 16) / (uint64_t(videoRate) * samples)) + 1;
        capacity = (prebuffer + 1) * blocksPerFrame;
    }

    // 020B0868 (mono) and 020B056C (stereo). The host provides the
    // decoder and device clocks. Let it wait for a free block or a frame
    // boundary instead of polling a hardware interrupt flag in a busy loop.
    template<class Host>
    bool advance(Host& host) {
        if (!host.available()) {
            if (ended) return false;
            ended = true;
            return true;
        }
        host.decode();
        ++frames;
        const unsigned blocks = host.audioBlocks();
        for (unsigned block = 0; block < blocks; ++block) {
            if (playing && written - host.consumed() == capacity) host.waitForSpace();
            for (unsigned channel = 0; channel < channels; ++channel)
                host.readAudio(channel, writeSample);
            for (unsigned channel = 0; channel < channels; ++channel)
                host.flushAudio(channel, writeSample);
            writeSample += samples;
            if (writeSample == capacity * samples) writeSample = 0;
            ++written;
        }
        if (frames < prebuffer) return false;
        if (!playing) {
            host.startAudio(channels);
            playing = true;
        }
        const int32_t buffered = int32_t(written - host.consumed());
        if (buffered <= int32_t(3 * blocksPerFrame) && !skipped) {
            host.skipVideo();
            skipped = true;
        } else {
            host.waitForFrame();
            host.present();
            skipped = false;
        }
        return false;
    }
};

struct Scene {
    SceneStack<Task, int> tasks{Task::idle};
    Playback stream;
    int top = 16, bottom = 16;
    bool finished = false;

    // 020B0B34. Fade in, play, then fade out in stack order.
    void begin(unsigned channels, uint32_t sampleRate, uint32_t videoRate) {
        tasks.reset();
        for (auto task : {Task::fadeOut, Task::play, Task::fadeIn}) tasks.push({0, task, 0});
        stream.begin(channels, sampleRate, videoRate);
        top = bottom = 16;
        finished = false;
    }

    // 020B0434. Input and the local task run before decoding. Playback
    // continues during both fades. The last packet can pop a second task
    // on the same frame as a skip request.
    template<class Host>
    Target tick(Location& location, uint16_t pressed, Host& host) {
        switch (tasks.current().handler) {
            case Task::fadeIn: fade(true); break;
            case Task::fadeOut: fade(false); break;
            case Task::play:
                if (location.scene == 17 && (pressed & 9)) startFade();
                break;
            case Task::idle: break;
        }
        if (stream.advance(host)) startFade();
        if (tasks.atRoot()) finished = true;
        if (finished) return leave(location);
        host.draw();
        return Target::none;
    }

private:
    void startFade() {
        top = bottom = 1;
        tasks.pop();
    }

    // 020B1180 and 020B1084. Completion tests the old top brightness,
    // even when the other display has not reached its endpoint yet.
    void fade(bool inward) {
        const int old = top;
        auto step = [inward](int value) {
            const int delta = inward ? (value < 0) - (value > 0) : (value >= 0 ? 1 : -1);
            return std::clamp(value + delta, -16, 16);
        };
        top = step(top);
        bottom = step(bottom);
        if (inward ? old == 0 : std::abs(old) >= 16) tasks.pop();
    }
};

} // namespace spectrobes::movie
