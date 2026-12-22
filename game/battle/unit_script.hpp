#pragma once

#include "script.hpp"
#include "techniques.hpp"

namespace spectrobes::battle {

// The battle roster stores a home position independently of the current
// position. Entry bit 1 keeps the previous home across an Ultimate scene.
struct RosterEntry {
    uint32_t identifier = 0;
    uint16_t kind = 0, species = 0, affinity = 0;
    int16_t hp = 0, attack = 0;
    uint16_t maxHp = 0, defense = 0;
    Vector3 home{};
};

template<class Host>
struct UnitScript : ScriptCursor {
    Host& host;
    uint32_t definition, primary = 0, secondary = 0;
    Animation animation;
    Techniques techniques;
    uint16_t phase = 0, previousPhase = 0, interval = 0;
    uint32_t followup = 0;
    uint16_t duration = 0, firstEffect = 0, secondEffect = 0;

    UnitScript(ScriptImage image, uint32_t definition, Host& host)
        : ScriptCursor(image), host(host), definition(definition) {}

    // 0209B1E8. Model resources and the four auxiliary objects are
    // bound separately. The first script pass selects the pending action.
    bool initialize(Unit& unit, unsigned index, RosterEntry& entry, int16_t& hp,
                    unsigned side, int direction, Vector3 origin, bool resume,
                    const int32_t* shadowScales) {
        auto field = [&](unsigned offset) { return read(definition + offset); };
        Unit u;
        u.present = u.hidden = true;
        u.identifier = entry.identifier;
        u.index = uint8_t(index);
        u.slot = uint8_t(index >= 3 ? index - 3 : index);
        u.kind = entry.kind;
        u.species = entry.species;
        u.side = side;
        u.affinity = entry.affinity;
        u.maxHp = entry.maxHp;
        u.attack = entry.attack;
        u.defense = entry.defense;
        u.wait = 1;
        u.flags = 48;
        u.effects = 2;
        u.pending = uint16_t(field(32));
        u.friction = int32_t(field(36));
        u.limit = int32_t(field(40));
        u.gravity = int32_t(field(44));
        u.bounce = int32_t(field(48));
        for (unsigned i = 0; i < u.rotation.size(); ++i) {
            u.rotation[i].damping = int32_t(field(56 + 8*i));
            u.rotation[i].limit = int32_t(field(60 + 8*i));
        }
        u.scale = int32_t(field(84));
        u.radius = int32_t(field(92));
        u.knockbackScale = int32_t(field(96));
        if (shadowScales) u.shadowScale = shadowScales[(u.radius >> 12) & 31];
        u.reaction = reaction();
        auto centered = [](int n) { return int32_t((uint32_t(n) << 12) + 2048); };
        u.direction = u.rotation[0].angle = centered(direction);
        u.center = {centered(origin.x), centered(origin.z)};
        u.altitude = int32_t(uint32_t(origin.y) << 12);
        u.home = resume ? entry.home : Vector3{u.center.x, u.altitude, u.center.y};

        primary = 0x0209BC00;
        secondary = 0x0209BBFC;
        cursor = 0x020C0F8C;
        u.commandStyle = uint16_t(field(16));
        interval = uint16_t(field(20));
        phase = field(32) >> 16;
        previousPhase = 1;
        animation.speed = int32_t(field(80));
        followup = field(104);
        if (!valid()) return false;
        unit = u;
        entry.home = u.home;
        hp = entry.hp;
        return true;
    }

    Unit::Reaction reaction() {
        switch (read(definition + 0x64)) {
            case 0x0209E458: return Unit::Reaction::recordDefeat;
            case 0x0209E548: return Unit::Reaction::guard;
            default: return Unit::Reaction::external;
        }
    }

    void restart(uint16_t action) {
        if (action >= 32) {
            error = Error::badAddress;
            return;
        }
        cursor = read(definition + 0x6C + action * 4);
    }

    Instruction next() {
        using Op = Instruction::Op;
        const auto tag = fetch();
        if (tag >> 31) return timedFrame(tag);
        switch (tag) {
            case 0x0209D9A0: return {Op::fallback};
            case 0x0209D9C8: return {Op::remember};
            case 0x0209D9D8:
            case 0x0209DA08: {
                const auto argument = uint16_t(take());
                if (!valid()) return {Op::external};
                return {tag == 0x0209D9D8 ? Op::jump : Op::setParameter, argument};
            }
            default: return {Op::external, 0, tag};
        }
    }

    bool execute(Unit& unit, Instruction instruction) {
        if (!valid()) return stop(error);
        auto& track = animation.tracks.front();
        switch (instruction.value) {
            case 0x020A3CD0: {  // A fallen partner comes back near its leader, with all of its health.
                const auto& leader = host.targeting().units[unit.side * 3];
                const auto shift = [&] { return int(host.random() & 0xFFFF) - 0x8000; };
                unit.center.x = leader.center.x + shift();
                unit.center.y = leader.center.y + shift();
                phase = previousPhase = 0;
                unit.radius = int32_t(read(definition + 92));
                unit.state &= uint16_t(~2);
                host.heal(unit.maxHp);
                break;
            }
            case 0x020B6F4C:
                host.partnerFinished(unit.side);
                break;
            case 0x020B7570:
                unit.rotation[0].angle = unit.direction - (1 << 26);
                unit.rotation[1].angle = unit.rotation[1].acceleration = unit.rotation[1].velocity = 0;
                for (unsigned slot : {1u, 2u}) {
                    if (host.targeting().hp(unit.side * 3 + slot) <= 0) continue;
                    Launch effect{0x020EFD30};
                    effect.source = Launch::Source::teammate;
                    effect.teammate = slot;
                    host.spawn(effect);
                }
                break;
            case 0x020BE9E0:
                for (unsigned slot = 0; slot < 3; ++slot) {
                    const auto field = host.targeting();
                    const auto index = (1 - unit.side) * 3 + slot;
                    if (!field.hp(index) || !field.units[index].present) continue;
                    Launch effect{0x020F8D78};
                    effect.source = Launch::Source::opponent;
                    effect.teammate = slot;
                    effect.facing = 20;
                    effect.angles.z = 4096;
                    host.spawn(effect);
                }
                break;
            case 0x020BDC9C:
                if (!(techniques.healthPhase & 3) && 3 * host.hp() < 2 * unit.maxHp) {
                    techniques.healthPhase |= 1;
                    unit.flags |= 64;
                    host.restrictCommands(1 - unit.side);
                    host.spawn(Launch{0x020F2758});
                }
                break;
            case 0x020BB820:
                restart(++techniques.repetitions >= 2 ? 18 : 8);
                unit.state |= 256;
                break;
            case 0x020BC7D4:
                if (unit.altitude > int32_t(take())) return retry(unit);
                break;
            case 0x0209D774: unit.velocity.y = int32_t(take()); break;
            case 0x0209D794: unit.velocity.x = int32_t(take()); break;
            case 0x0209D7B4: {
                const auto mask = uint16_t(take());
                if ((unit.state & mask) == mask) return retry(unit);
                break;
            }
            case 0x0209D7FC: unit.flags |= uint16_t(take()); break;
            case 0x0209D828: unit.flags &= ~uint16_t(take()); break;
            case 0x0209D858: {
                const auto bank = take();
                const auto sound = take();
                if (valid()) host.sound(bank, sound);
                break;
            }
            case 0x0209D888: secondary = take(); break;
            case 0x0209D8A8: primary = take(); break;
            case 0x0209D8C8: {
                const auto target = take();
                if (--repeats) cursor = target;
                break;
            }
            case 0x0209D8FC: repeats = uint8_t(take()); break;
            case 0x0209D91C: cursor = take(); break;
            case 0x0209D930:
                unit.wait = uint8_t(take());
                return suspend();
            case 0x0209D954:
                cursor = command;
                return suspend();
            case 0x0209DA6C:
                if (unit.speed > int32_t(take())) return retry(unit);
                break;
            case 0x0209DAA8: animation.seek(uint16_t(take())); break;
            case 0x0209DAF0:
                if (uint32_t(track.frame) < take()) return retry(unit);
                break;
            case 0x0209DB30:
                if ((track.frame >> 12) != int32_t(take())) return retry(unit);
                break;
            case 0x0209DB74:
                if (!track.finished) return retry(unit);
                break;
            case 0x0209DBA4: animation.play(true); break;
            case 0x0209DBD4: animation.play(false); break;
            case 0x0209DC00: {
                const auto clip = take();
                if (valid()) animation.select(clip, host);
                break;
            }
            case 0x0209DC40: unit.offset.y = int32_t(take() << 12); break;
            case 0x0209DC64: unit.rotation[2].angle = int32_t((take() << 12) + 2048); break;
            case 0x0209DC8C: unit.rotation[1].angle = int32_t((take() << 12) + 2048); break;
            case 0x0209DCB4: break;
            case 0x0209DCBC: retireAttachment(); break;
            case 0x0209DCE0:
                if (!host.attachment()) return stop(Error::missingActor);
                retireAttachment();
                break;
            case 0x0209DD1C: host.detach(); break;
            case 0x0209DD2C:
                if (!host.attachment()) return stop(Error::missingActor);
                host.attachment()->request(uint16_t(take()));
                break;
            case 0x0209DD70: return launch(Launch::Source::self, true);
            case 0x0209DDF4: return launch(Launch::Source::target);
            case 0x0209DE98: return launch(Launch::Source::oppositePartner);
            case 0x0209DF8C: return launch(Launch::Source::teammate);
            case 0x0209E04C: return launch(Launch::Source::self);
            case 0x0209E0CC: host.targeting().select(unit, uint16_t(take())); break;
            case 0x0209E100: {
                const auto arc = uint16_t(take());
                const int minimum = int32_t(take());
                host.targeting().nearest(unit, arc, minimum);
                break;
            }
            case 0x0209E144: host.targeting().nearest(unit, uint16_t(take())); break;
            case 0x0209E178:
                unit.radius = 0;
                host.defeatPartners();
                break;
            case 0x0209E1DC:
            case 0x0209E238:
                phase = previousPhase = 4;
                unit.radius = 0;
                host.spawn(Launch{instruction.value == 0x0209E1DC ? 0x020F1AE0u : 0x020F19B0u});
                break;
            case 0x0209E294:
                if (!host.hp()) {
                    animation.play(false);
                    cursor = command;
                    return suspend();
                }
                break;
            case 0x0209E2DC: {
                duration = uint16_t(take());
                const auto pair = take();
                firstEffect = uint16_t(pair);
                secondEffect = pair >> 16;
                break;
            }
            case 0x0209E310:
                if (!host.targeting().inReach(unit, host.hp(), int32_t(take())) && --unit.parameter)
                    return retry(unit);
                break;
            case 0x0209E3B0: {
                const auto tables = host.targeting().tables;
                const int angle = (unit.rotation[0].angle >> 18) + 512;
                const int strength = int32_t(take());
                unit.velocity.x += fixedProduct(tables.sin(angle), strength);
                unit.velocity.y += fixedProduct(tables.sin(angle + 256), strength);
                break;
            }
            default:
                if (instruction.value < 0x020A0000) return enterAction(unit, instruction.value);
                if (!techniques.execute(instruction.value, unit, host,
                        instruction.value == 0x020AA660 ? int32_t(read(definition + 44)) : 0))
                    return stop(Error::unknownCommand);
                break;
        }
        return valid();
    }

private:
    bool launch(Launch::Source source, bool attach = false) {
        Launch request;
        request.source = source;
        request.attach = attach;
        request.definition = take();
        request.facing = int32_t(take());
        request.distance = int32_t(take() << 12);
        request.angles.z = int32_t(take() << 12);
        request.angles.x = int32_t(take() << 12);
        request.angles.y = int32_t(take() << 12);
        request.argument = take();
        if (source == Launch::Source::teammate) request.teammate = take();
        if (valid()) host.spawn(request);
        return valid();
    }

    void retireAttachment() {
        if (auto* actor = host.attachment()) {
            actor->retire = true;
            host.detach();
        }
    }

    // 0209CFC4..0209D70C. Two families of entry points share the same
    // action numbers. The second restores the unit's normal ground friction.
    bool enterAction(Unit& unit, uint32_t tag) {
        const bool restore = tag >= 0x0209D2D8 && tag <= 0x0209D6C0;
        uint16_t action;
        switch (tag) {
            case 0x0209D230: case 0x0209D6C0: case 0x0209DA28: {
                const auto packed = take();
                unit.action = uint8_t(packed);
                unit.effects = packed >> 16;
                primary = 0x0209BC00;
                secondary = 0x0209BBFC;
                if (restore) unit.friction = int32_t(read(definition + 0x24));
                return valid();
            }
            case 0x0209D1E8: case 0x0209D66C: action = 0; break;
            case 0x0209D19C: case 0x0209D614: action = 1; break;
            case 0x0209D154: case 0x0209D5C0: action = 2; break;
            case 0x0209D10C: case 0x0209D56C: action = 3; break;
            case 0x0209D0C4: case 0x0209D518: action = 4; break;
            case 0x0209D094: case 0x0209D4DC: action = 5; break;
            case 0x0209D064: case 0x0209D4A0: action = 6; break;
            case 0x0209D034: case 0x0209D464: action = 7; break;
            case 0x0209CFFC: case 0x0209D420: action = 8; break;
            case 0x0209CFC4: case 0x0209D3DC: action = 9; break;
            case 0x0209D37C: action = 10; break;
            case 0x0209D31C: action = 11; break;
            case 0x0209D2D8: action = 12; break;
            default: return stop(Error::unknownCommand);
        }
        unit.action = action;
        unit.effects = action <= 1 || action == 7 ? 2 : 0;
        primary = 0x0209BC00;
        secondary = action < 8 ? 0x0209EBF4 : 0x0209BBFC;
        if (action == 3) primary = restore ? 0x0209D740 : 0x0209D2A4;
        if (action == 2 && !restore) secondary = 0x0209EBA8;
        if (action <= 4) retireAttachment();
        if (action == 10 || action == 11) unit.friction = host.leaderFriction(unit.side);
        else {
            if (restore) unit.friction = int32_t(read(definition + 0x24));
            if (action >= 8) unit.fallback = action;
        }
        return valid();
    }
};

} // namespace spectrobes::battle
