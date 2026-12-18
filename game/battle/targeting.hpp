#pragma once

#include "unit.hpp"
#include "combat.hpp"

namespace spectrobes::battle {

struct Targeting {
    const std::vector<Unit>& units;
    const Combat& combat;
    MovementTables tables;

    int hp(unsigned index) const {
        if (index >= units.size()) return 0;
        if (index < 6) return combat.teams[index / 3].hp[index % 3];
        return units[index].extraHp;
    }

    // 0209F0A4. An explicit slot accepts a coincident target.
    void select(Unit& unit, unsigned slot) const {
        reset(unit);
        const unsigned index = opponent(unit) + slot;
        if (index >= units.size() || !units[index].present || !hp(index)) return;
        const auto delta = offset(unit, units[index]);
        capture(unit, index, range(delta), bearing(delta));
    }

    // 0209F18C, 0209F1A8. Both boundaries are strict. A tie keeps
    // the earlier slot. Subtract in both directions across the angle wrap.
    void nearest(Unit& unit, uint16_t arc, int minimum = 0) const {
        search(unit, opponent(unit), arc, minimum, false);
    }

    // 020BB2C0. Check partners in descending slot order. Even a
    // closer leader is ignored when a partner is in the attack arc.
    void preferPartners(Unit& unit, uint16_t arc, int minimum = 0) const {
        reset(unit);
        const auto facing = uint16_t(unit.rotation[0].angle >> 12);
        for (int slot = 2; slot >= 0; --slot) {
            if (slot == 0 && unit.aim.index >= 0) break;
            const auto index = opponent(unit) + slot;
            if (index >= units.size() || !units[index].present || !hp(index)) continue;
            const auto delta = offset(unit, units[index]);
            const auto angle = bearing(delta);
            if (uint16_t(angle - facing) >= arc && uint16_t(facing - angle) >= arc) continue;
            const int d = range(delta);
            if (d < unit.aim.distance && d > minimum) capture(unit, index, d, angle);
        }
    }

    // 020BE780
    void faceLeader(Unit& unit) const {
        reset(unit);
        const auto index = unit.side * 3;
        if (index >= units.size() || !units[index].present || !hp(index)) return;
        const auto delta = offset(unit, units[index]);
        capture(unit, index, range(delta), bearing(delta));
        unit.direction = unit.rotation[0].angle = unit.aim.bearing;
    }

    // 020AADF8, 020AA0E8. The original pointer stops advancing at
    // the requesting slot. Only earlier teammates are considered.
    void earlierTeammate(Unit& unit) const {
        search(unit, unit.side ? 3 : 0, 24576, 0, true);
    }

private:
    void search(Unit& unit, unsigned first, uint16_t arc, int minimum, bool allies) const {
        reset(unit);
        const auto facing = uint16_t(unit.rotation[0].angle >> 12);
        for (unsigned index = first; index < first + 3 && index < units.size(); ++index) {
            if (allies && units[index].slot == unit.slot) break;
            if (!units[index].present || !hp(index)) continue;
            const auto delta = offset(unit, units[index]);
            const auto angle = bearing(delta);
            if (uint16_t(angle - facing) >= arc && uint16_t(facing - angle) >= arc) continue;
            const int d = range(delta);
            if (d < unit.aim.distance && d > minimum) capture(unit, index, d, angle);
        }
    }

public:
    // 0209F004, 0209E310. The wait command checks the live separation,
    // not the snapshot. A missing or defeated target can still time out.
    bool inReach(const Unit& unit, int health, int padding) const {
        const unsigned index = unsigned(unit.aim.index);
        if (index >= units.size()) return false;
        const auto& other = units[index];
        const int d = hp(index) && health
            ? range(offset(unit, other)) : 0x7ff00000;
        return d <= int32_t(uint32_t(unit.radius) + other.radius + (uint32_t(padding) << 12));
    }

private:
    static unsigned opponent(const Unit& unit) { return unit.side ? 0 : 3; }

    static Point offset(const Unit& from, const Unit& to) {
        return {to.center.x - from.center.x, to.center.y - from.center.y};
    }

    static int range(Point delta) {
        return distance(fixedProduct(delta.x, delta.x) + fixedProduct(delta.y, delta.y));
    }

    int bearing(Point delta) const { return tables.direction(delta.x, delta.y) << 6; }

    static void reset(Unit& unit) {
        unit.aim.index = -1;
        unit.aim.distance = 0x7fffffff;
        unit.aim.bearing = unit.rotation[0].angle;
    }

    void capture(Unit& unit, unsigned index, int d, int angle) const {
        const auto& target = units[index];
        unit.aim = {int(index), d, (angle << 12) + 2048, target.center, target.altitude};
    }
};

} // namespace spectrobes::battle
