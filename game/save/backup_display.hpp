#pragma once

#include "backup_scene.hpp"
#include <algorithm>

namespace spectrobes {

// 020984BC, also used by the title dialogs and card reader. The five
// sprites mask the remaining portion of an 80-pixel bar, right to left.
struct SaveProgress {
    struct Piece {
        int x = 512; // An unused piece is parked offscreen.
        int script = 0;
        bool restart = false;
    };
    std::array<Piece, 5> pieces{};

    void update(uint32_t completed, uint32_t total, int origin) {
        if (completed > total) completed = total ? total - 1 : 0;
        if (completed > 0x7fffffff) completed = 0;
        int remaining = 80 - int(total ? 80u * completed / total : 0);
        for (auto& piece : pieces) {
            piece.x = 512;
            piece.restart = false;
        }
        int right = origin + 32, i = 0;
        auto place = [&](int width, int script) {
            right -= width;
            pieces[i++] = {right, script, true};
            remaining -= width;
        };
        while (remaining >= 32) place(32, 0);
        if (remaining >= 16) place(16, 9);
        if (remaining >= 8) place(8, 8);
        if (remaining) place(8, remaining);
    }
};

// 020AAC80, 020AABE0 and 020ABC98. The display buffers and ownership
// registers have different lifetimes. Only bit 15 of EXMEMCNT is restored.
struct BackupContext {
    using Callbacks = std::array<uint32_t, 3>;
    using Resident = std::array<uint8_t, 0x4a4>;
    struct Engine {
        uint32_t control;
        std::array<uint16_t, 4> backgrounds;
        uint16_t brightness;
    };
    static constexpr Engine main{0x11618, {0x2000, 0x2012, 0x2410, 0x2001}, 0x401f};
    static constexpr Engine sub{0x11210, {0x2000, 0x2412, 0x2000, 0x2000}, 0x401f};
    Resident original{};
    Callbacks callbacks{};
    uint16_t owner = 0;

    void enter(const Resident& state, const Callbacks& active, uint16_t& external, uint16_t& power) {
        original = state;
        callbacks = active;
        owner = external & 0x8000;
        external &= 0x7fff;
        power &= 0x7fff;
    }

    void leave(Resident& state, Callbacks& active, uint16_t& external) const {
        state = original;
        active = callbacks;
        external = (external & 0x7fff) | owner;
    }
};

struct BackupDisplay {
    // Script offsets from the overlay 6 data page at 020D0000. Slot 10 is only
    // allocated on screens that service the wireless connection.
    struct Sprite {
        int x, y;
        uint32_t script;
    };
    using Sprites = std::array<Sprite, 11>;
    static Sprites setup(int language, bool writing, bool link) {
        Sprites sprites{};
        sprites[0] = {128, 96, language < 2 ? 0x0C3Cu : 0x0C14u};
        sprites[1] = {128, 96, writing ? 0x0C9Cu : 0x0D0Cu};
        sprites[2] = {128, 96, 0x0CD4};
        sprites[3] = {80, 114, 0x0C64};
        for (int i = 4; i <= 8; ++i) sprites[i] = {80, 114, 0x0964};
        sprites[9] = {0, 144, 0x0994};
        if (link) sprites[10] = {240, 176, 0x0954};
        return sprites;
    }

    // 020AB1D4 sets bit zero in the flags of sprites hidden this frame.
    static unsigned hidden(const BackupScene& scene) {
        unsigned mask = scene.writing ? 0 : 0x1f8;
        if (!scene.started || scene.failed) mask |= 0x1fb;
        if (!scene.failed) mask |= 4;
        return mask;
    }

    int signal = 0, ticks = 0;
    // 020AB194 changes the animation only on a change in signal strength.
    uint32_t signalChange(int level) {
        static constexpr uint32_t scripts[] = {0x0954, 0x0934, 0x0924, 0x0A04};
        if (level == signal || unsigned(level) >= 4) return 0;
        signal = level;
        return scripts[level];
    }

    // 020AB5BC rotates the first eight 16-color banks in both buffers.
    using Palette = std::array<uint16_t, 128>;
    void animate(Palette& main, Palette& sub) {
        if (++ticks < 8) return;
        ticks = 0;
        for (auto* colors : {&main, &sub})
            std::rotate(colors->begin(), colors->end() - 16, colors->end());
    }
};

} // namespace spectrobes
