#pragma once

#include "records.hpp"
#include "actor.hpp"

namespace spectrobes::battle {

// 020A1C98. The two five-entry stage tables at 020E76D8 and 020E76EC
// are identical. An attack without an element, the fifth row of the
// pairs, ignores the defense.
inline int damage(const Actor& source, const Unit& target, const Records& records) {
    constexpr int stages[] = {3482, 3686, 4096, 4506, 4710};
    constexpr int affinity[5][4] = {
        {4096, 4096, 4096, 4096},
        {4096, 4096, 5120, 3072},
        {4096, 3072, 4096, 5120},
        {4096, 5120, 3072, 4096},
        {4096, 4096, 4096, 4096}
    };
    const auto attackStage = records.sides[source.side].attackStage;
    const auto defenseStage = records.sides[target.side].defenseStage;
    int attack = source.power * stages[attackStage + 2];
    attack = fixedProduct(attack, affinity[source.affinity][target.affinity]);
    attack = fixedProduct(attack, source.multiplier);
    const int defense = source.affinity == 4 ? 0 : target.defense * stages[defenseStage + 2];
    int amount = fixedProduct(2 * attack - defense, 1024);
    if (target.kind != 3 && target.guarding())
        amount = fixedProduct(amount, 2048);
    return std::max(4096, amount) / 4096;
}

// 0209E458 and 0209E548. The first callback slot in a unit's data
// selects how it reacts. A later callback can still replace this request.
inline void reactToDamage(const Actor& actor, Unit& unit, int hp, Records& records) {
    if (actor.effect != Actor::Effect::damage || (unit.flags & 64) || (unit.state & 2)) return;
    if (!hp) {
        if (unit.reaction == Unit::Reaction::recordDefeat)
            records.sides[unit.side].defeatedUnit = unit.identifier;
        unit.state |= 2;
        unit.request(0xf02);
        return;
    }
    if (actor.impact > 2) return;
    if (unit.reaction == Unit::Reaction::guard && actor.impact < 2 && unit.guarding())
        unit.request(0x107);
    else unit.request(actor.impact == 0 ? 0xf00 : 0xf01);
}

enum class Contact { firstCheck, secondCheck, unitResponse, unitFollowup, actorResponse, actorFollowup };

// 020A1850..020A18F0. Timed attacks gate each target independently.
inline bool accepts(const Actor& actor, const Unit& unit, int index) {
    using Filter = Actor::Filter;
    const bool enemy = actor.side != unit.side;
    switch (actor.filter) {
        case Filter::enemy: return enemy;
        case Filter::ally: return !enemy && actor.owner != index;
        case Filter::owner: return actor.owner == index;
        case Filter::firstTimer: return enemy && !unit.timers[0];
        case Filter::secondTimer: return enemy && !unit.timers[1];
        default: return true;
    }
}

// 020A1224..020A1844. A hit consumes a single-use attack or starts
// a per-target cooldown even when the target resists displacement.
inline void applyImpact(Actor& actor, Unit& unit, const Unit* owner, const MovementTables& tables,
                        Actor::Response response) {
    using Response = Actor::Response;
    switch (response) {
        case Response::consume: actor.radius = 0; return;
        case Response::secondTimer: unit.timers[1] = int16_t(actor.delay); return;
        case Response::directional: unit.timers[1] = int16_t(actor.delay); break;
        case Response::radial: unit.timers[0] = int16_t(actor.delay); break;
        case Response::faceActor:
        case Response::faceOwner: actor.radius = 0; break;
        default: return;
    }
    if (unit.flags & 64) return;

    const int angle = response == Response::radial
        ? tables.direction(unit.center.x - actor.center.x, unit.center.y - actor.center.y)
        : actor.direction >> 18;
    const int force = fixedProduct(actor.force, unit.knockbackScale);
    auto impulse = [&](int bearing) {
        const int component = fixedProduct(tables.sin(bearing), force);
        return unit.guarding() ? component >> 1 : component;
    };
    unit.velocity.x += impulse(angle);
    unit.velocity.y += impulse(angle + 256);

    const auto source = response == Response::faceOwner && owner ? owner->center : actor.center;
    unit.rotation[0].angle = tables.direction(source.x - unit.center.x, source.y - unit.center.y) << 18;
    unit.rotation[1].angle = unit.rotation[1].velocity = 0;
}

// 020A18F4. Both predicates precede the distance test. A callback can
// consume the actor by zeroing its radius partway through the target list.
template<class Host>
void resolveContacts(std::vector<Actor>& actors, std::vector<Unit>& units,
                     Combat& combat, Records& records, Host& host) {
    for (auto& actor : actors) {
        if (!actor.active() || !actor.radius || !(actor.flags & 2)) continue;
        for (unsigned i = 0; i < units.size(); ++i) {
            auto& unit = units[i];
            auto& hp = i < 6 ? combat.teams[i / 3].hp[i % 3] : unit.extraHp;
            if (!unit.solid() || !actor.radius || !hp) continue;
            auto invoke = [&](Contact event) { return host.contact(event, actor, unit); };
            if (actor.filter == Actor::Filter::external) {
                if (!invoke(Contact::firstCheck)) continue;
            } else if (!accepts(actor, unit, int(i))) continue;
            if (actor.customPredicate && !invoke(Contact::secondCheck)) continue;

            const int dx = unit.center.x - actor.center.x;
            const int dz = unit.center.y - actor.center.y;
            const int reach = actor.radius + unit.radius;
            if (fixedProduct(dx, dx) + fixedProduct(dz, dz) >= fixedProduct(reach, reach)) continue;
            actor.lastTarget = int(i);

            if (actor.effect == Actor::Effect::damage) {
                const bool blocked = (actor.flags & 4) || (unit.flags & 64);
                const int amount = blocked ? 0 : damage(actor, unit, records);
                records.sides[unit.side].damageTaken += amount;
                hp = std::max(0, int(int16_t(hp - amount)));
                unit.timers[2] = unit.timers[3] = 0;
                if (amount) host.number(unit, actor.effect, amount);
            } else if (actor.effect == Actor::Effect::heal) {
                hp = std::min(int(unit.maxHp), int(int16_t(hp + actor.recovery)));
                host.number(unit, actor.effect, actor.recovery);
            }
            if (unit.reaction == Unit::Reaction::external) invoke(Contact::unitResponse);
            else reactToDamage(actor, unit, hp, records);
            invoke(Contact::unitFollowup);
            if (actor.reactOnContact) actor.request(0x207);
            if (actor.response == Actor::Response::external) invoke(Contact::actorResponse);
            else {
                const auto* owner = unsigned(actor.owner) < units.size() ? &units[actor.owner] : nullptr;
                applyImpact(actor, unit, owner, host.movementTables(), actor.response);
            }
            if (actor.customFollowup) invoke(Contact::actorFollowup);
        }
    }
}

} // namespace spectrobes::battle
