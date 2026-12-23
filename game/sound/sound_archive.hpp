// The archive of all sounds (Sound/sound_data.sdat): songs, sets of effects, banks of instruments, waves and streams.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "sound_driver.hpp"

namespace spectrobes::sound {

struct Song {
    Bytes data;                         // the file, and where its commands begin
    uint32_t base = 0, offset = 0;
    unsigned bank = 0, volume = 127, channelPriority = 64, playerPriority = 64, player = 0;
    explicit operator bool() const { return data.data; }
};
struct StreamInfo {
    Bytes file;
    unsigned volume = 127, priority = 64, player = 0;
    bool mono = false;
};

class Archive {
    Bytes all, info, files, waves;
    enum Kind { songs, effects, banks, waveFiles, players, groups, streamPlayers, streams };
    std::array<std::unique_ptr<Bank>, 16> loaded;

    Bytes entry(Kind kind, unsigned number) const {
        const uint32_t list = info.word(8 + 4 * size_t(kind));
        if (!info.contains(list, 4) || number >= info.word(list)) return {};
        const uint32_t at = info.word(list + 4 + 4 * size_t(number));
        return at && info.contains(at, 4) ? info.slice(at, info.size - at) : Bytes{};
    }
    Bytes file(unsigned number) const {
        const size_t row = 12 + 16 * size_t(number);
        return files.contains(row, 8) ? all.slice(files.word(row), files.word(row + 4)) : Bytes{};
    }
public:
    explicit Archive(Bytes data) : all(data), info(all.slice(all.word(24), all.word(28))), files(all.slice(all.word(32), all.word(36))) {}

    Song song(unsigned number) const {
        const auto e = entry(songs, number);
        if (!e.data || e.size < 12) return {};
        const auto f = file(e.half(0));
        return {f, f.word(0x18), 0, e.half(4), e.data[6], e.data[7], e.data[8], e.data[9]};
    }
    Song effect(unsigned set, unsigned number) const {
        const auto e = entry(effects, set);
        if (!e.data) return {};
        const auto f = file(e.half(0));
        const size_t row = 0x20 + 12 * size_t(number);
        if (!f.contains(row, 12) || number >= f.word(0x1C) || f.word(row) == ~0u) return {};
        return {f, f.word(0x18), f.word(row), f.half(row + 4), f.data[row + 6], f.data[row + 7], f.data[row + 8], f.data[row + 9]};
    }
    unsigned effectCount(unsigned set) const {
        const auto e = entry(effects, set);
        return e.data ? file(e.half(0)).word(0x1C) : 0;
    }
    const Bank* bank(unsigned number) {
        if (number >= loaded.size()) return nullptr;
        auto& b = loaded[number];
        if (!b) {
            const auto e = entry(banks, number);
            if (e.size < 12) return nullptr;
            b = std::make_unique<Bank>();
            b->file = file(e.half(0));
            for (size_t i = 0; i < 4; ++i)
                if (const auto w = entry(waveFiles, e.half(4 + 2 * i)); w.data) b->archives[i] = file(w.half(0));
        }
        return b.get();
    }
    unsigned channelsOf(unsigned player) const {  // the channels it may use, or 0 for all
        const auto e = entry(players, player);
        return e.size >= 4 ? e.half(2) : 0;
    }
    StreamInfo stream(unsigned number) const {
        const auto e = entry(streams, number);
        if (e.size < 8) return {};
        return {file(e.half(0)), e.data[4], e.data[5], e.data[6], (e.data[7] & 1) != 0};
    }
};

} // namespace spectrobes::sound
