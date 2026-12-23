#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// Seq_Launcher, overlay 10. The resident services own allocation, decoding
// and the actual transfers. The launcher specifies their order and layout.
struct LauncherResources {
    struct Layer {
        uint16_t control;
        int characterBase, mapBase, tileOffset, extended, priority;
    };
    static constexpr Layer layer(int screen, int index, uint16_t previous) {
        const bool second = index == 1;
        unsigned control = second ? 0x190 : 4;
        if (screen == 0 && index < 2) control |= 0x2000;
        return {uint16_t((previous & 0x43) | control), int(second), int(second),
                second ? 4 : 1, int(screen == 0 || index >= 2), index};
    }

    struct Display {
        int brightness = -16;
        int enabled = 0x13;
        int palette = 31;
        std::array<Layer, 4> layers{};
    };
    std::array<Display, 2> displays{};
    static constexpr int firstTrackDelay = 30, clock = 240;
    static constexpr int queueSize = 32, spriteCapacity = 64, poolSize = 16384;
    static constexpr std::array<uint32_t, 3> phases{0x02096B38, 0x02096678, 0x02096B6C};

    // 020965F0. Queue entries of kind 4 occur twice, one per text surface.
    enum class Kind { archive, files, resource, sprites, text };
    template<class Host>
    static void notify(int event, Kind kind, uint32_t handle, Host& host) {
        if (event == 1 && unsigned(kind) <= unsigned(Kind::text))
            host.release(kind, handle);
    }

    // 02095EB4. The graphic has three sections relative to its inner header.
    template<class Host>
    void setup(Host& host) {
        host.resetVideo();
        for (int screen = 0; screen < 2; ++screen) {
            auto& display = displays[screen];
            display.enabled = screen ? 7 : 0x13;
            for (int i = 0; i < 4; ++i)
                display.layers[i] = layer(screen, i, host.control(screen, i));
            host.configure(screen, display);
        }
        host.queue(queueSize);
        const auto archive = host.archive();
        host.track(Kind::archive, archive);
        const auto files = host.files();
        const auto resource = host.load(files, 0x02096F50);
        host.track(Kind::files, files);
        host.track(Kind::resource, resource);

        const uint32_t base = host.word(resource + 8) + 32;
        const uint32_t tiles = base + host.word(base + 8);
        const uint32_t colors = base + host.word(base + 16);
        const uint32_t map = base + host.word(base + 24);
        const uint32_t header = host.word(tiles);
        const int bytes = int(header >> 8) - ((header & 0xF0) ? 0 : 4);
        for (int screen = 0; screen < 2; ++screen) {
            host.colors(screen, colors, 0);
            host.colors(screen, colors, 1);
            host.tiles(screen, tiles, 4, bytes);
            const auto background = host.map(screen, map, screen == 0 ? 4 : 2);
            if (screen == 0) host.scroll(background, 0, -8);
        }
        host.track(Kind::sprites, host.sprites(poolSize, spriteCapacity));
        const auto first = host.text(0, files, 0x0206E818, 32, 24);
        const auto second = host.text(1, files, 0x0206E818, 32, 24);
        host.track(Kind::text, first);
        host.track(Kind::text, second);
        host.clearPhases();
        for (auto phase : phases) host.phase(phase);
    }
};

} // namespace spectrobes
