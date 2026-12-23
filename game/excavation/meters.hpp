#pragma once

#include "../core/random.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

// The gauges beside the excavation field (ASUE, ARM9 overlay 5) and the
// rating given at the end. Sounds is any type with play(track, sound) and
// stop(track).
namespace spectrobes::excavation {

constexpr unsigned brokenDamage = 15;

// 020B086C. Experience needed for each level above the first.
constexpr std::array<uint16_t, 6> levelExperience{1500, 5000, 12000, 30000, 50000, 65535};
constexpr unsigned experienceLimit = 60000;

// 0209F7D0
inline unsigned excavationLevel(uint16_t experience) {
    unsigned level = 0;
    while (level < levelExperience.size() && experience >= levelExperience[level]) ++level;
    return level;
}

// 020A124C. Scraping the exposed find raises the pressure. High pressure
// can crack it, which also releases the pressure.
struct PressureGauge {
    static constexpr int limit = 0x3F00, warningLevel = 9984;
    static constexpr int alarmTrack = 4, alarmSound = 135, crackSound = 136;

    int16_t value = 0, shown = 0;
    bool alarm = false;
    uint16_t ticks = 0;

    // Returns true when the find cracks.
    template<class Sounds>
    bool update(bool canCrack, unsigned level, Random& random, Sounds& sounds) {
        if (value >= limit) value = limit - 1;
        if (value >= warningLevel && !alarm) {
            sounds.play(alarmTrack, alarmSound);
            alarm = true;
        }
        if (value < warningLevel && alarm) {
            sounds.stop(alarmTrack);
            alarm = false;
        }
        bool cracked = false;
        if (canCrack && ++ticks >= 4) {
            ticks = 0;
            if (crackChance(level) > random.below(100)) {
                sounds.stop(alarmTrack);
                sounds.play(alarmTrack, crackSound);
                value = shown = 0;
                cracked = true;
            }
        }
        // The bar rises at once and falls by two pixels per tick.
        shown = int16_t(std::max<int>(value, shown - 512));
        return cracked;
    }

    // Percent chance for every fourth tick, from 020B28E4 and 020B1858.
    // Experience makes the excavator more careful.
    unsigned crackChance(unsigned level) const {
        static constexpr int steps[9] = {1280, 2560, 3840, 5888, 7936, 9984, 12032, 14080, 16128};
        static constexpr uint8_t chances[6][9] = {
            {0, 0, 0, 3, 10, 15, 30, 50, 95}, {0, 0, 0, 0, 5, 10, 25, 45, 85},
            {0, 0, 0, 0, 0, 5, 20, 45, 85},   {0, 0, 0, 0, 0, 0, 15, 40, 80},
            {0, 0, 0, 0, 0, 0, 10, 30, 75},   {0, 0, 0, 0, 0, 0, 5, 30, 70}};
        return chances[level][std::upper_bound(steps, steps + 8, int(value)) - steps];
    }

    // The bar has three short segments and six long ones (020B1AD8).
    static constexpr std::array<int, 11> segmentStarts{0, 5, 10, 15, 23, 31, 39, 47, 55, 63, 1540};

    unsigned segment() const {
        const int pixels = shown / 256;
        unsigned last = 0;
        while (last < 8 && pixels >= segmentStarts[last + 1]) ++last;
        return last;
    }

    // Filled pixels in each segment. A full one shows its last frame, which
    // is one less than its width.
    std::array<int, 9> segments() const {
        std::array<int, 9> filled{};
        const unsigned last = segment();
        for (unsigned i = 0; i < last; ++i) filled[i] = segmentStarts[i + 1] - segmentStarts[i] - 1;
        filled[last] = shown / 256 - segmentStarts[last];
        return filled;
    }

    // The face grows more worried along the bar (020B1844).
    unsigned face() const {
        static constexpr uint8_t faces[9] = {0, 1, 1, 2, 2, 2, 3, 3, 3};
        return faces[segment()];
    }
};

// 020A10F4. The bar loses 53 pixels over ten points of damage.
struct DamageGauge {
    uint16_t damage = 0, shown = 0;
    bool repaired = false;

    bool broken() const { return damage == brokenDamage; }
    void set(unsigned value) {
        damage = uint16_t(value);
        shown = uint16_t(value * 53 / 10);
    }

    void update() {
        if (repaired && damage) --damage;
        repaired = false;
        const int target = damage * 53 / 10;
        shown += target > shown ? 1 : target < shown ? -1 : 0;
    }

    // Missing pixels in each of the ten cells. A cell missing all 8 is hidden.
    std::array<int, 10> cells() const {
        std::array<int, 10> missing{};
        for (int i = 0; i < 10; ++i) missing[i] = std::clamp(shown - 8 * i, 0, 8);
        return missing;
    }
};

// 020A0F40
struct CleaningGauge {
    uint16_t percent = 0;
    bool canFinish = false;

    // Returns true when the finish button appears. It stays from then on.
    template<class Sounds>
    bool update(Sounds& sounds) {
        if (canFinish || percent < 95) return false;
        canFinish = true;
        sounds.play(5, 131);
        return true;
    }

    std::array<int, 3> digits() const { return {percent / 100, percent / 10 % 10, percent % 10}; }

    unsigned rank() const {
        unsigned rank = 0;
        for (int step : {40, 60, 80, 100}) rank += percent > step;
        return rank;
    }
};

// 02096C24. Holding L or R looks through the rock. The field fades for 16
// ticks, and every tick after that counts against the rating.
struct Scanner {
    enum class Prompt : uint16_t { none, open, shown, close };

    uint16_t fade = 0;
    uint32_t ticksUsed = 0;
    Prompt prompt = Prompt::none;
    bool promptVisible = false;

    // Returns the opacity of the rock for this tick, out of 31.
    template<class Sounds>
    unsigned update(bool held, Sounds& sounds) {
        if (!held) {
            if (fade) sounds.stop(2);
            prompt = Prompt::close;
            fade = 0;
            return 31;
        }
        if (!fade) sounds.play(2, 124);
        if (fade >= 16) {
            ++ticksUsed;
            return 24;
        }
        if (++fade == 16) prompt = Prompt::open;
        return 31;
    }

    // 020A0188 applies the request when it updates the sprites.
    void updatePrompt() {
        if (prompt == Prompt::open) {
            prompt = Prompt::shown;
            promptVisible = true;
        } else if (prompt == Prompt::close) {
            prompt = Prompt::none;
            promptVisible = false;
        }
    }
};

// 020A0E00. A negative count stands for an unlimited tool.
struct RemainingUses {
    bool unlimited;
    int tens, ones;

    explicit RemainingUses(int count)
        : unlimited(count == -1), tens(count / 10), ones(count % 10) {}
};

// 020A18F8. Experience for one excavation. The vibrating tools 3 and 5 decide
// the result by chance and teach nothing.
struct Rating {
    unsigned damage, minutes, seconds, scanTicks, percent, lastTool, activeTool;

    unsigned experience() const {
        if (lastTool == 3 || activeTool == 5) return 0;
        if (damage == brokenDamage) return 1;
        const unsigned time = minutes * 60 + seconds;
        int points = 1;
        points += damage == 0 ? 8 : damage == 1 ? 4 : damage < 5 ? 2 : 0;
        points += time < 10 ? 12 : time < 30 ? 8 : time < 60 ? 4 : time < 120 ? 0 : -10;
        points += scanTicks < 1 ? 8 : scanTicks < 301 ? 4 : scanTicks < 1801 ? 0
                : scanTicks < 3601 ? -4 : scanTicks < 32767 ? -8 : 0; // The table ends there.
        points += percent < 97 ? 0 : percent < 99 ? 2 : percent < 100 ? 5 : 8;
        return unsigned(std::max(points, 1));
    }

    // 0209EA38. The sum has 16 bits before the limit applies.
    static uint16_t add(uint16_t total, unsigned earned) {
        return uint16_t(std::min<unsigned>(uint16_t(total + earned), experienceLimit));
    }
};

// 0209F9C4. The quality of a fossil depends on its damage, and a custom
// part breaks with it.
struct FossilQuality {
    bool hasPart = false;
    int partIndex = 0, quality = 0;

    void grade(unsigned damage, unsigned lastTool, unsigned activeTool) {
        if (lastTool == 3 || activeTool == 5) {
            hasPart = false;
            quality = 0;
            return;
        }
        // 020B26F0. Code 1 gives part 0, or part 1 after two points of damage.
        // Code 0 gives part 1 and loses it at that point.
        if (hasPart) {
            if (damage < 2) partIndex = partIndex ? 0 : 1;
            else if (partIndex && damage < 5) partIndex = 1;
            else hasPart = false;
        }
        quality = damage == 0 ? 80 : damage == 1 ? 50 : damage < 5 ? 25 : 0;
    }
};

} // namespace spectrobes::excavation
