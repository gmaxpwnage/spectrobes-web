#pragma once

#include "roster.hpp"

// The 98 updates of single species in a battle (overlay 4, 020B6C40 to 020C0C94), most of them of the bosses. The
// command 0209D8A8 of a fighter's script installs one that runs before the movement, 0209D888 one that decides its turns.
namespace spectrobes::battle {

// The host has:
//   int16_t& hp(slot), Unit& member(slot), Techniques& work(slot) for the fighter's own team
//   fighting(), random() (0209E678), clock(), the frames since the start (02084558), and opponentFlags() (+0x312)
//   attachment() and detach() for the effect at +0x330, launch(Launch), which returns the new effect or none
//   script(address): the place in its script where it goes on; idle(): no further updates
//   duration(), firstEffect(), secondEffect(): the values of its script (+0x33C, +0x33E, +0x340)
template<class Host>
struct SpeciesControl {
    Unit& unit;
    Techniques& work;
    Targeting targeting;
    const Arena& arena;
    Turns& turns;
    Host& host;

    bool run(uint32_t tag) {
        auto& [spin, tilt, roll] = unit.rotation;
        switch (tag) {
        // Turns of the model
        case 0x020B73B0: case 0x020B9908: case 0x020BB468: spin.velocity = 0x2000000; break;
        case 0x020BCC40: spin.velocity = 0x3800000; break;
        case 0x020B7AE0: case 0x020B9304: spin.velocity = 0x4000000; break;
        case 0x020BC55C: case 0x020BC568: case 0x020BC574: spin.velocity = -0x4000000; break;
        case 0x020B8AC4: case 0x020B8ED4: spin.velocity += 0x2000000; break;
        case 0x020BA454: case 0x020BA6DC: tilt.velocity = -0x2000000; break;
        case 0x020BD058: roll.velocity = 0x3000000; break;
        case 0x020BCF40: roll.velocity = 0x4000000; break;
        case 0x020B76DC: spin.angle -= 0x2AA000; break;
        case 0x020BECB0: spin.angle = unit.direction = (unit.direction + 0x4BDA12) % turn; break;

        // An effect that it carries
        case 0x020B78A8: case 0x020B79B4: case 0x020B84A4: case 0x020B85A8:
        case 0x020B90CC: case 0x020B91D8: case 0x020B9AE8: case 0x020B9BE0: carry(); break;
        case 0x020B7FAC: case 0x020B80A4: case 0x020BA7B8: case 0x020BA8B0: carry(), spin.velocity = 0x2000000; break;

        // Jumps and dives, by a formula
        case 0x020C0038: case 0x020BFDEC: unit.offset.y -= 0x555; break;
        case 0x020BFF34: case 0x020BFCE8: unit.offset.y -= 0x1BA; break;
        case 0x020BE770: unit.offset.y += 0x600; break;
        case 0x020BE758: unit.offset.y -= 0x2666; break;
        case 0x020BECDC: unit.offset.y += 0x924; break;
        case 0x020BEC98: unit.offset.y -= 0x924; break;
        case 0x020BF984: tilt.angle += 0x1555555, unit.offset.y = 0x10000; break;
        case 0x020BFD00: case 0x020BFF4C: unit.offset.y = (wave(14) >> 12) - 0x8000; break;
        case 0x020BF694: unit.offset.y = wave(28) >> 13; break;
        case 0x020BF56C: unit.offset.y = (wave(22) >> 13) + (15 - work.previous) * 32768 / 15; break;
        case 0x020BF4E8: {
            const int height = wave(14) >> 16;
            unit.offset.y = work.ticks > 14 ? 0 : work.savedFacing - int(uint32_t(work.savedFacing) * uint32_t(height) >> 12);
            break;
        }

        // Movement
        case 0x020BE598: case 0x020BE484: case 0x020BE250: stop(); break;
        case 0x020BE5AC: unit.request(0x109), stop(); break;
        case 0x020BDFF8: unit.request(0x109); break;
        case 0x020BC314: {
            const int angle = uint16_t(unit.aim.bearing >> 12) >> 6;
            unit.velocity.x += fixedProduct(sin(angle), 256), unit.velocity.y += fixedProduct(sin(angle + 256), 256);
            break;
        }
        case 0x020BCA50:  // In a circle of 5 units
            unit.center = circle({work.savedFacing, work.returnFacing}, work.ticks, work.previous << 12);
            work.ticks += 0x1000, spin.velocity = 0x3800000;
            break;
        case 0x020BBE50: case 0x020BBF20: {  // In a circle that gets smaller or larger every fourth frame
            const bool inwards = tag == 0x020BBE50;
            if (work.phase++ >= 3) {
                work.phase = 0;
                if (!inwards) work.previous += 3;
                else if (work.previous >= 3) work.previous -= 3;
            }
            unit.center = circle({work.savedFacing, work.returnFacing}, work.ticks, work.previous << 12);
            work.ticks -= inwards ? 0x400 : 0x1000, spin.velocity = 0x3800000;
            break;
        }
        case 0x020BEEB8: case 0x020BEFF8: case 0x020BF138: seek(); break;
        case 0x020BFD68: case 0x020BFFB4: seek(), unit.thrust = 0x1000; break;
        case 0x020BF5EC: seek(), unit.thrust = 0xC00, unit.offset.y -= 0x444, ++work.ticks; break;
        case 0x020C0AC4: {  // Around the target to one side, turning quickly
            if (const Unit* target = goal()) {
                const auto [left, right] = gap(*target);
                if (left >= right) unit.direction -= (right << 12) / 16;
                unit.direction = (unit.direction + 0xFF00000) % turn;
            }
            spin.angle = (spin.angle + 0x2000000) % turn, unit.thrust = 640;
            break;
        }
        case 0x020C0954: {  // To the other side
            if (const Unit* target = goal()) {
                const auto [left, right] = gap(*target);
                if (left < right) unit.direction += (left << 12) / 16;
                unit.direction = (unit.direction + 0x100000) % turn;
            }
            spin.angle = (spin.angle + 0xE000000) % turn, unit.thrust = 640;
            break;
        }
        case 0x020C0694:  // Back home
            if (goal()) unit.direction = bearing(unit.aim.center);
            spin.angle = (spin.angle + 0x2000000) % turn, unit.thrust = 640;
            if (near(unit.aim.center, 0x8000)) stop(), unit.speed = 0;
            break;

        // Three that circle the arena together (their leader has the state)
        case 0x020B6D1C: case 0x020B6DC0: case 0x020B6E78: {
            const Techniques& first = host.work(0);
            const bool before = tag == 0x020B6E78;
            if (tag != 0x020B6D1C && !host.fighting()) break;
            if (before && first.ticks != 1 && first.ticks != 4) break;
            const int third = unit.slot * 0x5555;
            const int angle = first.phase != 2 ? first.previous + (before ? 0x4568 : 0x8000) : before ? first.previous + third : first.previous - third;
            face(bearing(ring(angle)));
            if (!before) unit.thrust = tag == 0x020B6D1C ? 0x800 : 0x300;
            break;
        }
        case 0x020B7264: face(bearing(ring(work.previous))), unit.thrust = 0x800, roll.velocity = 0x4800000; break;
        case 0x020B72C4:
            if (host.fighting()) work.previous += 256, face(bearing(ring(work.previous))), unit.thrust = 0x300;
            break;
        case 0x020B733C: if (host.fighting()) face(bearing(ring(work.previous, 140))); break;
        case 0x020B7484: case 0x020B76F4: {
            const Point home{unit.home.x, unit.home.z};
            if (near(home, 0x10000)) unit.request(0x108);
            face(bearing(home)), unit.thrust = 0x80;
            break;
        }
        case 0x020B775C: look(), face(int(uint32_t(unit.candidate.bearing) << 12)); break;  // Shifted twice in the original
        case 0x020B70FC: {
            work.previous += (host.random() & 511) + 0x800;
            const int angle = bearing(ring(work.previous));
            unit.direction = angle, spin.velocity = 0x4800000, unit.thrust = 0x4000, unit.speed = 0x6000;
            unit.velocity = {fixedProduct(sin(angle >> 18), unit.thrust), fixedProduct(sin((angle >> 18) + 256), unit.thrust)};
            break;
        }
        case 0x020B6F78: {  // The leader's turns: wait, attack, go round, wait, attack, go round
            static constexpr uint16_t moves[] = {0x108, 0x210, 0x109, 0x108, 0x211, 0x109};
            static constexpr uint16_t waits[] = {60, 90, 120}, rounds[] = {120, 180, 240};
            if (--work.stage) break;
            if (work.ticks < 6) {
                const unsigned step = work.ticks % 3, alive = work.phase < 3 ? work.phase : 2;
                if (!step) drop();
                unit.request(moves[work.ticks]);
                work.stage = step == 1 ? 480 : step ? rounds[alive] : waits[alive];
            }
            work.ticks = (work.ticks + 1) % 6;
            break;
        }
        case 0x020B6C40: {  // The others follow it
            static constexpr uint16_t moves[] = {0x109, 0x108, 0x210, 0x109, 0x108, 0x211};
            const uint16_t step = host.work(0).ticks;
            if (step == work.ticks) break;
            drop();
            work.ticks = step;
            if (step < 6) unit.request(moves[step]);
            break;
        }

        // Partners that stay in a circle until it is their turn
        case 0x020B74EC: case 0x020BB6E8: look(), face(unit.candidate.bearing); break;
        case 0x020BB474: {
            if (turns.current != unit.slot || !turns.granted) break;
            const int distance = host.random() % 20 + 50, before = int16_t(work.ticks);
            const int angle = uint16_t((before + host.random() % 6) << 12);
            work.ticks = unit.slot == 1 ? (before + 6 >= 16 ? before - 10 : before + 6) : (before < 6 ? before + 10 : before - 6);
            const Point place = circle({0x180000, 0x180000}, angle, distance * 4096);
            work.savedFacing = place.x, work.returnFacing = place.y;
            face(bearing(place)), unit.thrust = 0x10000, unit.friction = 0xE00;
            unit.request(0x109);
            break;
        }
        case 0x020BB64C:
            if (!near({work.savedFacing, work.returnFacing}, 0x1000)) {
                if (--unit.parameter) break;
            } else {
                --unit.parameter;
            }
            help(), endTurn();
            unit.thrust = 0, unit.friction = 0xF40;
            break;
        case 0x020BB860:
            if (turns.current != unit.slot || !turns.granted) break;
            endTurn(), look(), face(unit.candidate.bearing);
            unit.request(unit.aim.distance < 0x30000 ? host.secondEffect() : host.firstEffect());
            break;

        // A boss with three forms by its health
        case 0x020BD7A4:  // Goes on once it is healed
            if (host.hp(unit.slot) == unit.maxHp) unit.wait = 1, host.script(0x020E0FE0);
            break;
        case 0x020BD8B0: {
            const Launch fan = projectile(0x020F3040, 25, -0x800000, -0x3400000);
            if ((work.healthPhase & 3) < 2) {
                host.launch(fan, true);
            } else {
                host.launch(fan, false);
                aside(host.launch(fan, false), -0x1000000), aside(host.launch(fan, false), 0x1000000);
            }
            host.idle();
            break;
        }
        case 0x020BDA4C: rest(), stop(), decide(); break;
        case 0x020BDA78: turnToLeader(), unit.thrust = 0x100, rest(); break;
        case 0x020BDE14: {  // Its two partners float beside it
            if (!host.fighting()) break;
            const Unit& leader = host.member(0);
            const int side = unit.slot == 1 ? -0x20000 : 0x20000, angle = leader.rotation[0].angle >> 18;
            const int across = -targeting.tables.sine[(angle + 256) & 1023] >> 16;
            unit.center.x = approach(unit.center.x, leader.center.x + fixedProduct(across, side), 0x4000);
            unit.center.y = approach(unit.center.y, leader.center.y + fixedProduct(sin(angle), side), 0x4000);
            unit.offset.y = fixedProduct(sin(int(host.clock() << 8 >> 6) + 256), 0x4000) + 0x10000;
            spin.angle += 0x100000;
            if ((host.opponentFlags() & 2) && work.returnEffectShown) work.returnEffectShown = false, unit.request(0x210);
            break;
        }

        // A boss that orders its two partners to attack
        case 0x020BE3C8: unit.request(host.opponentFlags() & 2 ? 0x212 : 0x108); break;
        case 0x020BE264: turnToLeader(), unit.thrust = 0x120; break;
        case 0x020BE300:
            host.launch(projectile(host.opponentFlags() & 2 ? 0x020F1FA0 : 0x020F1DD8, 30, 0x3000000, -0x3000000), true);
            host.idle();
            break;
        case 0x020BE42C:
            if (++work.steps <= 1) break;
            work.steps = 0, ++work.rounds;
            unit.request(0x210), unit.wait = 30;
            break;
        case 0x020BE498:
            if (work.rounds & 1) turnTo(bearing({(arena.width / 2 + 256) << 12, (arena.depth / 2 + 256) << 12}) + 2048);
            else turnToLeader();
            unit.thrust = 0x80;
            break;
        case 0x020BE158:
            lookAt(0);
            if (!++work.steps) break;
            work.steps = 0;
            if (unit.candidate.distance < 0x30000) {
                unit.request(++work.rounds & 3 ? 0x211 : 0x210);
            } else {
                for (unsigned slot = 1; slot < 3; ++slot)
                    if (host.hp(slot) > 0) host.work(slot).returnEffectShown = true;
            }
            break;
        case 0x020BE5D8:  // Its partners fall with it
            for (unsigned slot = 1; slot < 3; ++slot) host.hp(slot) = 0, host.member(slot).request(0xF02);
            break;

        // A boss that spins through the arena
        case 0x020C0C44: if (host.fighting()) look(), face(unit.candidate.bearing); break;
        case 0x020C0BB0:
            if (!host.fighting()) break;
            if (!--unit.parameter) unit.request(0x108);
            look(), face(unit.candidate.bearing), unit.thrust = 0x80;
            break;
        case 0x020BEAA4: after(8, 0x020E65B8); break;
        case 0x020BEB3C: after(16, 0x020E68D8); break;
        case 0x020BEAE8: after(24, 0x020E6970); break;
        case 0x020C0B80: after(120, 0x020E288C); break;
        case 0x020C076C:
            if (!after(45, 0x020E5DE8)) break;
            for (const int sign : {-1, 1}) {
                const int yaw = sign * int(host.random() & 15) << 20;
                host.launch(projectile(0x020F0A40, int(host.random() % 10) * 8 + 32, yaw, 0), false);
            }
            break;
        case 0x020C0C94: {
            if (!host.fighting()) break;
            if (work.ticks) {
                --work.ticks;
                break;
            }
            static constexpr uint16_t moves[] = {0, 0x210, 0x213, 0x211, 0x217};
            const unsigned step = work.repetitions;
            if (!step) unit.request(unit.aim.distance < 0x20000 ? 0x214 : unit.aim.distance < 0x38000 ? 0x215 : 0x216);
            else if (step < 5) unit.request(moves[step]);
            if (step == 1 || step == 3 || step == 4) work.ticks = 15;
            work.repetitions = (step + 1) % 5;
            break;
        }
        default: return false;
        }
        return true;
    }

private:
    static constexpr int turn = 1 << 28;

    int sin(int angle) const { return targeting.tables.sin(angle); }
    static int approach(int value, int goal, int step) {
        return value < goal ? std::min(value + step, goal) : std::max(value - step, goal);
    }
    static Launch projectile(uint32_t definition, int distance, int yaw, int pitch) {
        Launch launch{definition};
        launch.distance = distance * 4096, launch.angles = {pitch, 0, yaw};
        return launch;
    }

    Point circle(Point center, int angle, int radius) const {
        return {center.x + fixedProduct(sin(angle >> 6), radius), center.y + fixedProduct(sin((angle >> 6) + 256), radius)};
    }
    Point ring(uint16_t angle, int radius = 120) const { return circle({416 * 4096, 416 * 4096}, angle, radius * 4096); }
    int bearing(Point place) const {
        return targeting.tables.direction(place.x - unit.center.x, place.y - unit.center.y) << 18;
    }
    // 0209F3A4
    bool near(Point place, int radius) const {
        const int dx = place.x - unit.center.x, dz = place.y - unit.center.y;
        return fixedProduct(dx, dx) + fixedProduct(dz, dz) < fixedProduct(radius, radius);
    }
    // The table's sine for half a turn in so many frames
    int wave(int frames) { return targeting.tables.sine[((++work.ticks << 14) / frames >> 6) & 1023]; }

    void face(int angle) { unit.direction = unit.rotation[0].angle = angle; }
    void stop() { unit.thrust = 0, unit.velocity = {}; }
    void look() {
        unit.aim = unit.candidate;
        targeting.nearest(unit, 32768);
        unit.candidate = unit.aim;
    }
    void lookAt(unsigned slot) {
        unit.aim = unit.candidate;
        targeting.select(unit, slot);
        unit.candidate = unit.aim;
    }
    void turnTo(int angle) {
        unit.direction = approach(unit.direction, angle, 0x200000);
        unit.rotation[0].angle = approach(unit.rotation[0].angle, angle, 0x200000);
    }
    void turnToLeader() { lookAt(0), turnTo(unit.candidate.bearing); }

    const Unit* goal() const {
        return unsigned(unit.aim.index) < targeting.units.size() ? &targeting.units[unit.aim.index] : nullptr;
    }
    std::pair<uint16_t, uint16_t> gap(const Unit& target) const {
        const int to = bearing(target.center) >> 12, own = unit.direction >> 12;
        return {uint16_t(to - own), uint16_t(own - to)};
    }
    void seek() {
        const Unit* target = goal();
        if (!target) return;
        const auto [left, right] = gap(*target);
        face(left < right ? unit.direction + (left << 12 >> 2) : unit.direction - (right << 12 >> 2));
    }
    void carry() {
        if (Actor* actor = host.attachment()) actor->center = unit.center, actor->altitude = unit.altitude;
    }
    void drop() {
        if (Actor* actor = host.attachment()) actor->retire = true, host.detach();
    }
    void aside(Actor* actor, int angle) {
        if (!actor) return;
        actor->direction += angle;
        actor->velocity = {sin(actor->direction >> 18) * 4, sin((actor->direction >> 18) + 256) * 4};
    }
    bool after(unsigned frames, uint32_t address) {
        if (++work.ticks <= frames) return false;
        work.ticks = 0, host.script(address);
        return true;
    }
    void endTurn() { turns.granted = 0, turns.remaining = host.duration(); }
    // 020BB724: one move if the leader or the other partner is down to half its health, or the other one
    void help() {
        const auto weak = [&](unsigned slot) { return host.hp(slot) <= host.member(slot).maxHp >> 1; };
        const unsigned other = 3 - unit.slot;
        unit.request(weak(0) || (other < 3 && host.hp(other) && weak(other)) ? host.firstEffect() : host.secondEffect());
    }
    // 020BDC60, by form
    void rest() {
        static constexpr uint16_t steps[] = {10, 15, 22, 22};
        const uint16_t step = steps[work.healthPhase & 3];
        unit.parameter = unit.parameter > step ? unit.parameter - step : 0;
    }
    // 020BDB20
    void decide() {
        if (unit.parameter) return;
        const int distance = unit.candidate.distance >> 12, form = work.healthPhase & 3;
        if (form == 0) {
            if (distance < 48) unit.request(0x210);
            else if (distance < 96) unit.request(0x211);
        } else if (form == 1) {
            if (distance < 80) unit.request(0x210);
        } else if (host.hp(unit.slot) * 3 < unit.maxHp) {
            unit.request(0x213), work.healthPhase &= 3;
        } else if (distance < 48) {
            unit.request(0x210);
        } else if (distance < 80) {
            unit.request(++work.rounds & 1 ? 0x212 : 0x211);
        } else if (unit.candidate.distance > 0x60000) {
            unit.request(0x214);
        }
    }
};

} // namespace spectrobes::battle
