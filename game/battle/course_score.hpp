#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

// The score for a course of battles in layers, "Seq_BtlScore" in the game
// (ASUE, ARM9 overlay 8, scene 020A8754).
namespace spectrobes::battle {

// From save+0x1B70. It starts empty with each course, apart from the records.
struct Course {
    static constexpr unsigned courses = 7;

    uint8_t members = 0; // How many Spectrobes started.
    uint8_t layers = 0, minutes = 0, seconds = 0;
    uint32_t damageDealt = 0, damageTaken = 0;
    uint8_t number = 0;
    std::array<uint8_t, courses> bestLayers{};
    std::array<uint32_t, courses> bestScores{};

    // 020B1628
    uint8_t size() const {
        static constexpr std::array<uint8_t, courses> sizes{30, 50, 55, 60, 65, 70, 70};
        return sizes[course()];
    }
    uint8_t course() const { return number < courses ? number : 0; }

    struct Battle {
        uint8_t minutes = 0, seconds = 0;
        uint32_t damageDealt = 0, damageTaken = 0;
        bool won = false;
    };
    // 020A9114, after every battle.
    void add(const Battle& battle) {
        if (battle.won) ++layers;
        seconds = uint8_t(seconds + battle.seconds);
        if (seconds >= 60) {
            if (minutes >= 99) seconds = 59;
            else seconds = uint8_t(seconds - 60), ++minutes;
        }
        minutes = std::min<uint8_t>(uint8_t(minutes + battle.minutes), 99);
        damageDealt += battle.damageDealt;
        damageTaken += battle.damageTaken;
    }
};

class CourseScore {
public:
    // The lines of the score in the order in which they count up. The last three are taken off.
    enum Line : uint8_t { layers, time, damageDealt, completion, damageTaken, fallen, defeat, lines };
    enum class Step : uint8_t { opening, climbing, revealing, counting, pausing, beforeTotal, total, reading, complete, leaving, closed };
    enum class Event : uint8_t { tick, marker, label, fanfare, bestLayers, bestScore, complete };

    static constexpr unsigned tick = 1000; // Points per frame.

    // 020A9268. `standing` is the number of Spectrobes that can still fight.
    CourseScore(const Course& course, unsigned standing, bool won) : record(course) {
        points = {layerPoints(course.layers), timePoints(course), std::min(eighth(course.damageDealt), 30000u),
                  course.layers == course.size() ? completionPoints(course.size()) : 0, eighth(course.damageTaken),
                  (course.members > standing ? course.members - standing : 0) * 500, won ? 0u : 10000u};
        const unsigned earned = points[layers] + points[time] + points[damageDealt] + points[completion];
        const unsigned lost = points[damageTaken] + points[fallen] + points[defeat];
        sum = earned > lost ? earned - lost : 0;
        climb = course.layers * 79 / course.size() + 1;
    }

    // 020A9668. Every layer counts more the higher it is.
    static unsigned layerPoints(unsigned layers) {
        unsigned points = 0;
        for (unsigned layer = 1; layer <= layers; ++layer)
            points += layer <= 20 ? 50 : layer <= 40 ? 75 : layer <= 55 ? 100 : 200;
        return points;
    }
    // 020A95D8. The seconds up to 5000 are shared out among the layers that are missing.
    static unsigned timePoints(const Course& course) {
        const unsigned left = 5000 - std::min(course.minutes * 60u + course.seconds, 5000u);
        const unsigned shares = course.size() + 1u - course.layers;
        return (left + shares - 1) / shares * 10;
    }
    // 020A9514
    static unsigned completionPoints(unsigned size) {
        return size == 30 ? 5000 : size == 50 ? 6000 : size == 55 ? 7000 : size == 60 ? 8000 : size == 65 ? 9000 : 10000;
    }

    Step step() const { return current; }
    Line line() const { return counted; } // Those before it are shown in full.
    unsigned target(Line line) const { return points[line]; }
    unsigned shown(Line line) const { return counts[line]; }
    unsigned total() const { return sum; }
    unsigned shownTotal() const { return totalCount; }
    // How much of the picture is still dark, 16 to 0.
    unsigned darkness() const { return dark; }
    // The figure climbs along the course on the upper screen.
    unsigned climbed() const { return climbedSteps; }
    int x() const { return 9 + 3 * int(climbedSteps); }
    int y() const { return 167 - int(climbedSteps); }
    unsigned layerReached() const { return reached; }
    // With the new best results. The scene saves them when it closes (020A922C).
    const Course& course() const { return record; }

    // Once per frame. `tapped` is the pen or A, `show` takes an `Event` and the number of a marker or label.
    template <class Show>
    void update(bool tapped, Show&& show) {
        switch (current) {
        case Step::opening: // 020A82B4
            if (lighten()) {
                current = Step::climbing;
                show(Event::marker, 0u);
                ++frame;
            }
            break;
        case Step::climbing: // 020A8108
            climbOn(show);
            break;
        case Step::revealing: // 020A80AC
            if (lighten()) current = Step::counting;
            break;
        case Step::counting: // 020A7EC0 and the ones for the other lines
            show(Event::tick, 0u);
            if (countUp(counts[counted], points[counted])) {
                wait = counted == defeat ? 120 : 60;
                current = counted == defeat ? Step::beforeTotal : Step::pausing;
            }
            break;
        case Step::pausing: // 020A7F5C
            if (waited(tapped)) current = Step::counting, counted = Line(counted + 1);
            break;
        case Step::beforeTotal: // 020A7AC0
            if (wait == 60) show(Event::fanfare, 0u);
            if (waited(false)) current = Step::total;
            break;
        case Step::total: // 020A79B4
            show(Event::tick, 0u);
            // A score of zero ends here and cannot set a record, not even for the layers.
            if (!countUp(totalCount, sum)) break;
            if (sum) keepRecords(show);
            current = Step::reading;
            break;
        case Step::reading: // 020A790C
            if (!tapped) break;
            if (record.layers == record.size()) {
                show(Event::complete, 0u);
                wait = 240;
                current = Step::complete;
            } else {
                wait = 30;
                current = Step::leaving;
            }
            break;
        case Step::complete: // 020A78A0
            if (wait) --wait;
            if (!wait && tapped) current = Step::leaving;
            break;
        case Step::leaving: // 020A7838
            if (waited(tapped)) current = Step::closed;
            break;
        case Step::closed: break;
        }
    }

private:
    Course record;
    std::array<unsigned, lines> points{}, counts{};
    unsigned sum = 0, totalCount = 0;
    Step current = Step::opening;
    Line counted = layers;
    static constexpr unsigned allLabels = 55;
    unsigned climb = 0, climbedSteps = 0, reached = 0, markers = 0, labels = 0;
    unsigned dark = 16, darkFrames = 0, frame = 0, wait = 0;

    static unsigned eighth(uint32_t damage) { return damage / 8 + (damage % 8 != 0); }

    static bool countUp(unsigned& count, unsigned target) {
        count = std::min(count + tick, target);
        return count == target;
    }
    bool waited(bool tapped) {
        if (tapped) wait = 1;
        if (!wait) return true;
        --wait;
        return false;
    }
    // One step in three frames.
    bool lighten() {
        if (++darkFrames < 3) return false;
        darkFrames = 0;
        return !--dark;
    }

    // 020B2E1C. The labels stand in ten columns. Each has one more than the
    // column before and fills up within 32 frames.
    static unsigned labelFrame(unsigned label) {
        unsigned column = 0;
        while (label > column) label -= ++column;
        return 32 * column + (label == column ? 32 : 32 / (column + 1) * (label + 1));
    }

    template <class Show>
    void climbOn(Show&& show) {
        if (climbedSteps >= climb) {
            dark = 16;
            reached = record.layers;
            current = Step::revealing;
            return;
        }
        if (frame % 4 == 0) reached = ++climbedSteps * record.size() / 80;
        if (frame % 32 == 0) show(Event::marker, ++markers);
        if (labels < allLabels && frame == labelFrame(labels)) show(Event::label, labels++);
        ++frame;
    }

    // 020A7A14
    template <class Show>
    void keepRecords(Show&& show) {
        auto& bestLayers = record.bestLayers[record.course()];
        auto& bestScore = record.bestScores[record.course()];
        if (record.layers > bestLayers) bestLayers = record.layers, show(Event::bestLayers, 0u);
        if (sum > bestScore) bestScore = sum, show(Event::bestScore, 0u);
    }
};

} // namespace spectrobes::battle
