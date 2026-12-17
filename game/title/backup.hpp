#pragma once

#include <array>
#include <cstdint>

namespace spectrobes::title {

// 0209AEC0 tests the saved roster against a new game's two records.
// Names come from the current overlay's text data at 020CC9C0 and 020CC9E0.
struct BackupRoster {
    using Record = std::array<uint8_t, 64>;
    using Name = std::array<uint16_t, 7>;
    using Names = std::array<Name, 2>;
    std::array<Record, 256> records{};

    // 02012750, 02012D80. Probe every fifteenth slot, then search
    // backwards to the last occupied one. Holes matter in damaged saves.
    unsigned size() const {
        constexpr unsigned last = 255, stride = last / 16;
        unsigned slot = 0;
        while (slot < last && !empty(records[slot])) slot += stride;
        while (slot && empty(records[slot])) --slot;
        return empty(records[slot]) ? 0 : slot + 1;
    }

    bool needsPrompt(const Names& names) const {
        return size() != 2 ||
               !matches(records[0], {104, 140, 140, 0, 155, 0, 95, 0}, 10, 2, names[0]) ||
               !matches(records[1], {112, 120, 120, 0, 125, 0, 101, 0}, 8, 3, names[1]);
    }

private:
    // 02013970. An empty entry starts its name with the end marker.
    static bool empty(const Record& record) {
        static constexpr Record blank = [] {
            Record value{};
            value[32] = value[33] = 0xff;
            return value;
        }();
        return record == blank;
    }

    // 0209B174, 0209B230. Constructing a temporary record in the original
    // copies several fields from the save itself. Compare only fields that
    // can affect the result. Read little-endian words without native packing.
    static bool matches(const Record& record, const std::array<uint16_t, 8>& stats,
                        uint8_t level, uint8_t type, const Name& name) {
        auto word = [&](unsigned offset) {
            return record[offset] | (record[offset + 1] << 8);
        };
        for (unsigned i = 0; i < stats.size(); ++i)
            if (word(i * 2) != stats[i]) return false;
        if (record[16] || record[17] != level || (record[18] & 14) ||
            record[19] != type || word(20) != 1800 || word(22)) return false;
        for (unsigned i = 0; i < 16; ++i) {
            const int expected = i < name.size() ? name[i] : 0xffff;
            if (word(32 + 2 * i) != expected) return false;
        }
        return true;
    }
};

} // namespace spectrobes::title
