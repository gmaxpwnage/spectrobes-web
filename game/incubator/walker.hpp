#pragma once

#include <algorithm>
#include <array>
#include <cstdlib>
#include <optional>

#include "../core/angles.hpp"
#include "../core/geometry.hpp"
#include "../core/random.hpp"

// How the two Spectrobes of a chamber walk about, look for minerals and show
// their feelings (ASUE, ARM9 overlay 2, 0209A4A8). Lengths are in 1/4096.
namespace spectrobes::incubator {

// A mineral on the ground. Both Spectrobes see the same five.
struct Plate {
    bool present = false;
    std::optional<uint8_t> eater;
    Vector3 position{};
    int32_t radius = 0;
};

struct Walker {
    // 0 to 4 rate a mineral. Feelings 1 to 3 are also the general mood.
    enum Feeling : uint8_t { cannotEvolve = 0, wantsToEvolve = 5, chosen = 6, calm = 7 };
    enum Priority : uint8_t { usual = 0, reminder = 1, evolution = 2, touched = 4, food = 8 };
    enum class Motion { stand, walk, turn, eat };

    static constexpr int32_t border = 48 << 12, middle = 16 << 12;

    uint8_t side = 0; // 0 lives on the left half, 1 on the right.
    uint8_t mood = 2;
    Vector3 position{}, goal{};
    int32_t radius = 0;
    uint16_t heading = 0;
    Feeling feeling = calm;

    // 0209A5B8
    static Walker enter(uint8_t side, uint8_t mood, Vector3 position, int32_t radius) {
        Walker walker;
        walker.side = side;
        walker.mood = mood;
        position.x += side ? 32 << 12 : -(32 << 12);
        walker.position = walker.goal = position;
        walker.radius = radius;
        walker.feeling = Feeling(mood);
        return walker;
    }

    // 0209A45C. Food and a touch keep it busy for a while.
    void express(uint8_t what, Priority why) {
        if (why < nextPriority) return;
        nextFeeling = Feeling(what);
        nextPriority = why;
        if (why == food || (why == touched && busy < 0)) busy = 300;
    }

    // 0209C01C. Standing and eating go on until their animation has ended.
    void animationEnded() { ended = true; }
    void animationRuns() { ended = false; }  // 0209A43C, in every other frame
    uint8_t urgency() const { return priority; }

    Motion motion() const {
        return busy > 0 ? Motion::eat : walking ? Motion::walk : turning ? Motion::turn : Motion::stand;
    }

    // Once per frame. Flag 318 allows grown Spectrobes to evolve.
    void update(const Walker* other, std::array<Plate, 5>& plates, bool canEvolve, bool evolutionAllowed,
                Random& random, const AngleTables& tables) {
        feel(canEvolve, evolutionAllowed);
        if (busy > 0) {
            if (--busy) return;
            if (!ended) {
                busy = 1;
                return;
            }
            ended = false;
            if (!seek(plates, tables)) wander(random, tables);
            return;
        }
        if (turning || walking) {
            if (target && !reachable(plates[*target])) forget();
            if (turning) turn(tables);
            if (walking) walk(other, random, tables);
            if (!turning && !walking) {
                wait = int16_t(random.below(30) + 30);
                evading = false;
            }
            if (target && touches(plates[*target].position, plates[*target].radius)) eat(plates[*target]);
        } else if (hungry) {
            if (target) eat(plates[*target]);
            target.reset();
            hungry = false;
        } else {
            stand();
        }
        if (turning || walking || standing || evading || hungry) return;
        if (!seek(plates, tables)) wander(random, tables);
    }

private:
    bool turning = false, walking = false, standing = true, evading = false, hungry = false;
    bool ended = false, endedBefore = true;
    std::optional<uint8_t> target;
    uint16_t course = 0; // The heading to turn to.
    int16_t busy = -1, wait = 0, shown = 300;
    Feeling nextFeeling = calm;
    uint8_t priority = reminder, nextPriority = usual;

    static int32_t distance(Vector3 a, Vector3 b) {
        const int64_t x = a.x - b.x, y = a.y - b.y, z = a.z - b.z;
        const auto radicand = uint64_t(x * x + y * y + z * z) * 4;
        auto root = uint64_t(std::sqrt(double(radicand)));
        if (root * root > radicand) --root;
        return int32_t((root + 1) / 2);
    }
    bool touches(Vector3 place, int32_t size) const { return distance(position, place) <= radius + size; }

    void aim(const AngleTables& tables) {
        if (distance(goal, position) > 0) course = tables.direction(goal.x - position.x, goal.z - position.z);
    }

    // 02099918. After fifteen calm seconds the mood shows for a moment.
    void feel(bool canEvolve, bool evolutionAllowed) {
        if (feeling == calm && busy <= 0 && --busy < -900 && !nextPriority) {
            nextFeeling = calm;
            feeling = Feeling(mood);
            priority = reminder;
            shown = 150;
            busy = -1;
        }
        if (canEvolve && nextPriority <= evolution) {
            nextFeeling = mood > 1 && evolutionAllowed ? wantsToEvolve : cannotEvolve;
            nextPriority = evolution;
        }
        if (nextPriority > priority || (nextPriority == priority && nextPriority > evolution)) return showNext();
        if (shown <= 0) return;
        if (shown != forever) --shown;
        if (shown > 0) return;
        nextFeeling = calm;
        nextPriority = usual;
        showNext();
    }
    static constexpr int16_t forever = 0x7FFF;
    void showNext() { // 020998C8
        priority = nextPriority;
        feeling = nextFeeling;
        nextPriority = usual;
        nextFeeling = calm;
        shown = priority == usual ? 0 : priority == evolution ? forever : 300;
    }

    // 02099C70. The other one was faster.
    bool reachable(const Plate& plate) const { return plate.present && (!plate.eater || *plate.eater == side); }
    void forget() {
        turning = walking = hungry = false;
        target.reset();
    }
    void eat(Plate& plate) {
        if (plate.eater) return;
        plate.eater = side;
        forget();
    }

    // 02099D00. Goes to the nearest mineral that nobody eats.
    bool seek(const std::array<Plate, 5>& plates, const AngleTables& tables) {
        int32_t nearest = INT32_MAX;
        std::optional<uint8_t> best;
        for (unsigned i = 0; i < plates.size(); ++i) {
            if (!plates[i].present || plates[i].eater) continue;
            const auto length = distance(position, plates[i].position);
            if (length < nearest) nearest = length, best = uint8_t(i);
        }
        if (!best) return false;
        goal = plates[*best].position;
        course = tables.direction(goal.x - position.x, goal.z - position.z);
        wait = 10;
        turning = walking = standing = hungry = true;
        target = best;
        return true;
    }

    // 0209A21C. Half of the time it only turns around.
    void wander(Random& random, const AngleTables& tables) {
        wait = 0;
        const int32_t length = random.below(2) ? random.below(0x8000) * 2 + 0x10000 : 0;
        const unsigned quarter = (random.below(4) + 2) % 4;
        course = uint16_t(quarter * 0x4000 - 0x2000 + random.below(0x4000));
        goal.x += alongX(course, length, tables);
        goal.z += alongZ(course, length, tables);
        goal.x = side ? std::clamp(goal.x, middle, border) : std::clamp(goal.x, -border, -middle);
        goal.z = std::clamp(goal.z, -border, border);
        aim(tables);
        turning = walking = standing = true;
    }
    static int32_t alongX(uint16_t angle, int32_t length, const AngleTables& tables) {
        return tables.sinCos[(angle >> 4) * 2] * length / 4096;
    }
    static int32_t alongZ(uint16_t angle, int32_t length, const AngleTables& tables) {
        return tables.sinCos[(angle >> 4) * 2 + 1] * length / 4096;
    }

    // 02099E90, with 0209942C for the other one in the way
    void turn(const AngleTables& tables) {
        const int difference = heading - course;
        if (difference) {
            const int step = std::min(std::abs(difference), 512);
            const bool down = difference > 0 ? difference < 0x8000 : difference <= -0x8000;
            heading = uint16_t(down ? heading - step : heading + step);
        } else if (distance(goal, position) <= 256) {
            turning = false;
        } else {
            course = tables.direction(goal.x - position.x, goal.z - position.z);
        }
    }

    // Only moves in the direction of the goal, so it waits while it looks away.
    void walk(const Walker* other, Random& random, const AngleTables& tables) {
        const auto before = position;
        const int32_t left = distance(goal, position);
        const int32_t step = std::min(left, 2048);
        auto limited = [](int32_t missing, int32_t possible) {
            if (std::abs(missing) <= std::abs(possible)) return missing;
            return (missing < 0) == (possible < 0) ? possible : 0;
        };
        position.x += limited(goal.x - position.x, alongX(heading, step, tables));
        position.z += limited(goal.z - position.z, alongZ(heading, step, tables));
        position.y = goal.y;
        if (!evading && other && other->touches(position, radius)) {
            position = before;
            evade(*other, random, tables);
            return;
        }
        if (distance(goal, position) > 64) {
            if (left >= 2048 || ++wait <= 16) return; // Too close to turn around for.
        }
        goal = position;
        walking = false;
    }

    // 02099B0C. Away from the other one.
    void evade(const Walker& other, Random& random, const AngleTables& tables) {
        const int32_t length = random.below(0x8000) + 0x8000;
        Vector3 away{position.x - other.position.x, position.y - other.position.y, position.z - other.position.z};
        if (!away.x && !away.y && !away.z) away.x = side ? 4096 : -4096;
        away = normalizedVector(away);
        auto along = [&](int32_t from, int32_t part) { return from + int32_t(int64_t(part) * length >> 12); };
        goal = {std::clamp(along(position.x, away.x), -border, border), along(position.y, away.y),
                std::clamp(along(position.z, away.z), -border, border)};
        aim(tables);
        wait = 0;
        hungry = false;
        target.reset();
        turning = walking = evading = true;
    }

    // 02099DF8. Waits, and then lets the animation end twice.
    void stand() {
        if (wait > 0) {
            --wait;
            return;
        }
        if (!ended) return;
        ended = false;
        if (endedBefore) standing = false;
        endedBefore = !endedBefore;
    }
};

} // namespace spectrobes::incubator
