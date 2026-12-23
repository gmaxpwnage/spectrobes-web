#pragma once

#include "scene.hpp"
#include "commands.hpp"
#include "actor_script.hpp"
#include "roster.hpp"
#include "species.hpp"
#include "field_battle.hpp"
#include "actor_setup.hpp"
#include "effect_updates.hpp"
#include "followups.hpp"
#include "hit_reactions.hpp"
#include <optional>

namespace spectrobes::battle {

// Scene host for the six party slots and their actors. Services supplies
// model binding, audio and callbacks whose bodies are still being traced.
// Each channel keeps a stable reference to its script for the slot lifetime.
template<class Services>
class Programs : public Services {
    Scene& scene;
    unsigned encounterId = 0;
    ScriptImage image;
    std::optional<FieldBattle> fieldBattle;
    std::optional<Stage> stage;  // Of the last deployment

    struct Channel {
        Programs& runtime;
        unsigned index;
        bool actor;

        void sound(unsigned bank, unsigned id) { runtime.playSound(bank, id); }
        void audioControl(unsigned channel, unsigned id) { runtime.audioControl(channel, id); }
        void bindClip(unsigned clip, unsigned track, Animation::Track& state) {
            runtime.bindClip(actor, index, clip, track, state);
        }
        Targeting targeting() {
            return {runtime.scene.units, runtime.scene.combat, runtime.movementTables()};
        }
        int hp() { return targeting().hp(index); }
        void heal(int value) { if (index < 6) runtime.health(index) = int16_t(value); }
        uint32_t random() { return runtime.random(); }
        int leaderFriction(unsigned side) { return runtime.scene.units[side * 3].friction; }
        Actor* attachment() {
            const int slot = runtime.attachments[index];
            return slot < 0 ? nullptr : &runtime.scene.actors[slot];
        }
        void detach() { runtime.attachments[index] = -1; }

        // 0209E178. A leader can force both living partners into defeat.
        void defeatPartners() {
            for (unsigned i = index+1; i <= index+2 && i < runtime.scene.units.size(); ++i) {
                auto& unit = runtime.scene.units[i];
                if (!unit.present || !targeting().hp(i)) continue;
                runtime.health(i) = 0;
                unit.request(0xF02);
            }
        }

        void partnerFinished(unsigned side) {
            const auto leader = side * 3;
            if (runtime.partyScripts[leader]) --runtime.script(leader).techniques.phase;
        }
        void restrictCommands(unsigned side) { runtime.scene.records.sides[side].battleFlags |= 16; }

        void spawn(const Launch& request) {
            const int slot = runtime.launch(index, request);
            if (request.attach) runtime.attachments[index] = slot;
        }
        void spawn(uint32_t definition, const Spawn& child) { runtime.spawn(definition, child); }
    };

    template<template<class> class Reader>
    struct Slot {
        Channel services;
        Reader<Channel> reader;
        Slot(Programs& runtime, unsigned index, bool actor, uint32_t definition)
            : services{runtime, index, actor}, reader(runtime.image, definition, services) {}
    };

    std::array<std::optional<Slot<UnitScript>>, 6> partyScripts;
    std::array<std::optional<Slot<ActorScript>>, Scene::actorCount> actorScripts;
    std::array<int, 6> attachments{};
    std::array<uint16_t, 6> wanderTicks{};
    Techniques unused;
    uint32_t frames = 0;  // Since the start of the battle. The original counts the screen's since the console's (02084558).

    // 0209E678
    uint32_t random() {
        uint32_t word = 0;
        image.word(0x020C0FBC + 4 * scene.randomWord, word);
        return scene.random(word);
    }
    int16_t& health(unsigned i) { return scene.combat.teams[i / 3].hp[i % 3]; }

    void finishSpawn(unsigned index) {
        auto& s = actorScript(index);
        auto& actor = scene.actors[index];
        this->bindActor(index, s.model, actor, s.animation);
        const auto tag = controllerTag(image, s.initializer);
        const auto owner = unsigned(actor.owner);
        const auto* source = owner < scene.units.size() ? &scene.units[owner] : nullptr;
        const uint16_t ticks = owner < partyScripts.size() && partyScripts[owner]
            ? script(owner).techniques.ticks : 0;
        ActorSetup<Programs> setup{*this, actor, source, scene.camera,
            {scene.units, scene.combat, this->movementTables()}, scene.arena.shadowScales,
            s.argument, scene.records.sides[actor.side].battleFlags, ticks};
        if (!setup.initialize(tag)) this->actorCallback(s.initializer, index, actor);
    }

public:
    Programs(Scene& scene, ScriptImage image) : scene(scene), image(image) {
        attachments.fill(-1);
    }
    Programs(const Programs&) = delete;
    Programs& operator=(const Programs&) = delete;

    // False for a function without anything in it
    bool does(uint32_t address) const { return controllerTag(image, address) != 0; }
    const Lineup& team(unsigned side) const { return fieldBattle->teams[side]; }
    const FieldBattle& encounter() const { return *fieldBattle; }
    const Stage* arenaOfBattle() const { return stage ? &*stage : nullptr; }
    const StageLayer* backdrop() const { return stage ? &stage->backdrop : nullptr; }

    auto& script(unsigned index) { return partyScripts[index]->reader; }
    auto& actorScript(unsigned index) { return actorScripts[index]->reader; }

    bool load(unsigned index, uint32_t definition, RosterEntry& entry, int facing, Vector3 origin) {
        if (index >= partyScripts.size() || scene.units[index].present) return false;
        auto& s = partyScripts[index].emplace(*this, index, false, definition).reader;
        auto& unit = scene.units[index];
        if (!s.initialize(unit, index, entry, health(index), index / 3, facing, origin,
                          scene.argument & 2, scene.arena.shadowScales)) return false;
        attachments[index] = -1;
        wanderTicks[index] = 0;
        scene.turns[unit.side].slots[unit.slot].interval = s.interval;
        this->bindUnit(index, unit, s.animation);
        return true;
    }

    bool deploy(unsigned index, RosterEntry& entry, int facing, Point position, unsigned encounter) {
        const auto definition = this->resources.definition(entry.kind, entry.species);
        if (!definition || (!entry.hp && entry.kind == 1)) return false;
        if (!load(index, definition, entry, facing, {position.x, 0, position.y})) return false;
        encounterId = encounter;
        if (initializeRosterSlot(scene, scene.units[index], script(index), encounter)) return true;
        scene.units[index].present = false;
        partyScripts[index].reset();
        return false;
    }

    bool enterField(Bytes save, uint32_t address, Bytes localized) {
        const auto& resources = this->resources;
        const auto catalog = BattleCatalog::usa(resources.main, localized);
        auto field = FieldBattle::prepare(save, address, catalog);
        if (!field) return false;
        const auto stage = Stage::decode(resources.main, resources.overlay, field->encounter, field->local);
        if (!stage) return false;
        this->party() = *Party::decode(save);
        field->begin(scene, save);
        fieldBattle = *field;
        return deployField(*stage);
    }

    // The shared battle records outlive both overlays. Preserve the homes
    // written at first deployment and use the final HP from 0209C4DC.
    bool resumeField() {
        if (!fieldBattle || scene.allocated || scene.combat.result != 6 ||
            !scene.combat.combo) return false;
        auto& field = *fieldBattle;
        const auto& resources = this->resources;
        const auto stage = Stage::decode(resources.main, resources.overlay, field.encounter, field.local);
        if (!stage) return false;
        scene.begin(scene.combat.mode, 2);
        scene.combat.local = field.local;
        scene.camera = CameraRig(field.local);
        scene.controls.players.resize(2);
        scene.top = scene.bottom = 0;
        for (unsigned side = 0; side < 2; ++side) {
            const auto& record = scene.records.sides[side];
            auto& team = field.teams[side];
            team.stages = {record.attackStage, record.defenseStage, record.speedStage, record.reserveStage};
            for (unsigned i = 0; i < 3; ++i) team.members[i].hp = record.hp[i];
            scene.actions[side].bothPressed = false;
        }
        return deployField(*stage);
    }

private:
    bool deployField(const Stage& stage) {
        for (auto& slot : partyScripts) slot.reset();
        for (auto& slot : actorScripts) slot.reset();
        if (!deployTeams(stage, fieldBattle->encounter, fieldBattle->teams)) return false;
        if (scene.argument & 2) strikeOpponents();
        return true;
    }

    // 020975F4. The battle resumed after an Ultimate: its blast hits every opponent. Two partners whose elements suit each
    // other hit harder.
    void strikeOpponents() {
        const unsigned side = scene.combat.comboSide & 1;
        const uint16_t combo = scene.previousCombo;
        int strength = 4096;
        uint32_t blast = 0x020F36C8;
        if (combo >> 8 == 2) {
            const auto& a = fieldBattle->teams[side].details[1];
            const auto& b = fieldBattle->teams[side].details[2];
            const int suits = (a.value56 == b.value58) + (b.value56 == a.value58);
            strength = suits == 2 ? 0x1570 : suits ? 0x12B8 : 4096;
        } else if (!image.word(0x020E743C + 4 * (combo & 255), blast)) return;
        for (unsigned slot = 0; slot < 3; ++slot) {
            const unsigned index = (1 - side) * 3 + slot;
            const auto& unit = scene.units[index];
            const Spawn place{side, scene.units[side * 3].rotation[0].angle >> 12, unit.center.x >> 12, unit.center.y >> 12, unit.altitude >> 12};
            if (unit.present && health(index)) {
                const int actor = spawn(blast, place);
                if (actor < 0) return;
                scene.actors[actor].owner = int(side * 3);
                auto& power = scene.actors[actor].power;
                power = int16_t(int64_t(power) * strength >> 12);
            }
            if (!slot) spawn(0x020F0F98, place);
        }
    }

public:
    // Decode and validate both teams before changing the field. Leaders
    // are deployed first because the two partners can be relative to them.
    bool deployTeams(const Stage& stage, unsigned encounter, std::array<Lineup, 2>& teams) {
        unsigned rows[2]{};
        for (unsigned side = 0; side < 2; ++side) {
            rows[side] = stage.formation(scene, encounter, side, teams[side].formation);
            if (rows[side] >= stage.formations.size()) return false;
            for (unsigned slot = 0; slot < 3; ++slot) {
                const auto& entry = teams[side].members[slot];
                if (scene.units[3*side+slot].present) return false;
                if (!entry.kind) continue;
                if (entry.kind == 1 && !entry.hp) return false;
                if (!this->resources.definition(entry.kind, entry.species)) return false;
            }
        }
        this->stage = stage;
        const auto* scales = scene.arena.shadowScales;
        scene.arena = stage.arena;
        scene.arena.shadowScales = scales;
        for (unsigned side = 0; side < 2; ++side) {
            teams[side].apply(scene, side);
            for (unsigned slot = 0; slot < 3; ++slot) {
                auto& entry = teams[side].members[slot];
                if (!entry.kind) continue;
                const auto position = stage.position(side, rows[side], slot);
                if (!deploy(3*side+slot, entry, side*32768, position, encounter)) return false;
            }
        }
        return true;
    }

    int launch(unsigned caster, const Launch& request) {
        const int index = scene.freeActor();
        if (index < 0 || caster >= partyScripts.size()) return -1;
        auto& s = actorScripts[index].emplace(*this, index, true, request.definition).reader;
        if (!s.launch(scene.actors[index], request, caster, scene.units[caster].aim.index,
                      scene.units, [&](unsigned slot) { return health(slot); }, this->movementTables()))
            return -1;
        finishSpawn(index);
        return index;
    }

    // 0209F4D0. The child inherits the parent actor's current attack,
    // which may already differ from the original unit's attack.
    void childEffect(Actor& parent, uint32_t definition, int distance) {
        Launch placement{definition};
        placement.distance = distance * 4096;
        launchChild(unsigned(&parent - scene.actors.data()), placement);
    }

    int launchChild(unsigned parentIndex, const Launch& placement) {
        if (parentIndex >= scene.actors.size() || !scene.actors[parentIndex].present) return -1;
        const auto& parent = scene.actors[parentIndex];
        const auto definition = placement.definition;
        const int index = scene.freeActor();
        if (index < 0) return -1;
        auto& s = actorScripts[index].emplace(*this, index, true, definition).reader;
        auto& child = scene.actors[index];
        const auto facing = uint16_t(uint32_t(placement.facing) + (parent.rotation[0].angle >> 12));
        Spawn request{parent.side, facing, 0, 0, 0, parent.owner};
        if (!s.initialize(child, request)) return -1;
        // The actor-to-actor transform uses the raw parent position.
        placement.place(child, parent, this->movementTables(), false);
        child.parent = int(parentIndex);
        child.owner = parent.owner;
        child.lastTarget = parent.lastTarget;
        child.aim = parent.aim;
        child.affinity = parent.affinity;
        child.power = parent.power;
        s.ownerAction = parent.action;
        s.argument = placement.argument;
        finishSpawn(index);
        return index;
    }

    int spawn(uint32_t definition, const Spawn& request) {
        const int index = scene.freeActor();
        if (index < 0 || request.side > 1 || (request.owner >= 0 && unsigned(request.owner) >= scene.units.size())) return -1;
        auto& s = actorScripts[index].emplace(*this, index, true, definition).reader;
        auto& actor = scene.actors[index];
        if (!s.initialize(actor, request)) return -1;
        if (request.owner >= 0) s.inherit(actor, request, scene.units[request.owner]);
        finishSpawn(index);
        return index;
    }

    void releaseActor(Actor& actor) {
        const auto slot = int(&actor - scene.actors.data());
        for (auto& index : attachments)
            if (index == slot) index = -1;
        Services::releaseActor(actor);
    }

    // 02095F1C advances the surviving tracks after release and before
    // the camera update. A clip started this tick gets its first step here.
    void run(Pass pass) {
        if (pass == Pass::stage && stage) stage->turn();
        if (pass != Pass::advanceAnimations) return Services::run(pass);
        frames += 2;  // a frame of the battle takes two of the screen's
        for (unsigned i = 0; i < partyScripts.size(); ++i)
            if (scene.units[i].present && partyScripts[i]) script(i).animation.advance();
        for (unsigned i = 0; i < actorScripts.size(); ++i)
            if (scene.actors[i].present && actorScripts[i]) actorScript(i).animation.advance();
    }

    void effect(unsigned action) {
        scene.units[scene.combat.local * 3].request(uint16_t(action));
    }

    void control(unsigned index, Actor& actor) {
        const auto update = actorScript(index).update;
        const auto tag = controllerTag(image, update);
        if (tag == 0x020B41E4 && unsigned(actor.owner) < partyScripts.size()) {
            updateEnemyRing(actor, scene.units[actor.owner].radius, health(actor.owner),
                            scene.actions[actor.side].age, scene.arena.shadowScales);
            return;
        }
        if (updateEffect(tag, actor, scene.camera, this->movementTables())) return;
        const auto unit = [&](int slot) { return unsigned(slot) < scene.units.size() ? &scene.units[slot] : nullptr; };
        const auto alive = [&](int slot) { return unsigned(slot) < partyScripts.size() && health(slot) != 0; };
        const Unit* owner = unit(actor.owner);
        struct Host {
            Programs& runtime;
            Actor& actor;
            void playSound(int bank, int id) { runtime.playSound(bank, id); }
            void burst(uint32_t definition) {
                runtime.spawn(definition, Spawn{actor.side, actor.rotation[0].angle, actor.center.x >> 12, actor.center.y >> 12,
                                                actor.altitude >> 12, actor.owner});
            }
        } host{*this, actor};
        const bool parent = unsigned(actor.parent) < scene.actors.size() && scene.actors[actor.parent].present;
        EffectUpdate<Host> single{actor, owner, alive(actor.owner), parent, unit(actor.aim.index), alive(actor.aim.index),
                                  scene.camera, this->movementTables(), int(actorScript(index).read(actorScript(index).definition + 112)), host};
        // Only the flash of an Ultimate belongs to nobody.
        if ((!owner && tag != 0x020B5548) || !single.run(tag)) this->actorCallback(update, index, actor);
    }

    uint32_t commandDefinition(unsigned index) {
        return index < partyScripts.size() && partyScripts[index] ? script(index).definition : 0;
    }

    uint16_t held(unsigned side) const { return scene.controls.buttons(side).held; }
    uint16_t released(unsigned side) const { return scene.controls.buttons(side).released; }

    CommandMenu<Programs> commands(unsigned side) {
        const auto keys = scene.controls.buttons(side);
        return {*this, image, scene, side, keys.held, keys.pressed, keys.released};
    }


    bool controlSpecies(uint32_t tag, unsigned index, Unit& unit) {
        struct Host {
            Programs& runtime;
            unsigned index;
            unsigned slot(unsigned place) const { return index / 3 * 3 + place; }
            int16_t& hp(unsigned place) { return runtime.health(slot(place)); }
            Unit& member(unsigned place) { return runtime.scene.units[slot(place)]; }
            // A place without a fighter has a work area too. Nothing reads it.
            Techniques& work(unsigned place) {
                return runtime.partyScripts[slot(place)] ? runtime.script(slot(place)).techniques : runtime.unused;
            }
            bool fighting() const { return runtime.scene.combat.flags & 1; }
            uint32_t random() { return runtime.random(); }
            uint32_t clock() const { return runtime.frames; }
            uint16_t opponentFlags() const { return runtime.scene.records.sides[index < 3].battleFlags; }
            Actor* attachment() { return runtime.script(index).host.attachment(); }
            void detach() { runtime.attachments[index] = -1; }
            Actor* launch(const Launch& request, bool attach) {
                const int effect = runtime.launch(index, request);
                if (attach) runtime.attachments[index] = effect;
                return effect < 0 ? nullptr : &runtime.scene.actors[effect];
            }
            void script(uint32_t address) { runtime.script(index).cursor = address; }
            void idle() { runtime.script(index).primary = 0x0209BC00; }
            uint16_t duration() const { return runtime.script(index).duration; }
            uint16_t firstEffect() const { return runtime.script(index).firstEffect; }
            uint16_t secondEffect() const { return runtime.script(index).secondEffect; }
        } host{*this, index};
        SpeciesControl<Host> control{unit, script(index).techniques, script(index).host.targeting(), scene.arena,
                                     scene.turns[unit.side], host};
        return control.run(tag);
    }

    // 0209B054 invokes the primary callback before the turn callback.
    // A wandering unit picks a direction, then accelerates for 30 ticks.
    void control(unsigned index, Unit& unit) {
        auto& s = script(index);
        switch (s.primary) {
            case 0x0209BC00: break;
            case 0x0209D2A4: case 0x0209D740: case 0x020A7474: {
                const auto word = s.read(0x020C0FBC + 4 * scene.randomWord);
                unit.direction = unit.rotation[0].angle = int32_t(scene.random(word));
                wanderTicks[index] = 30;
                s.primary -= 0x30;
                break;
            }
            case 0x0209D274: case 0x0209D710: case 0x020A7444:
                unit.thrust = 160;
                if (!--wanderTicks[index]) s.primary += 0x30;
                break;
            case 0x020A6FE4: case 0x020A706C:
                controlLeader(scene.units, scene.combat, unit.side, s.primary == 0x020A6FE4,
                              this->held(unit.side), scene.records.sides[unit.side].formationThrust);
                break;
            case 0x020A3D94:
                for (unsigned i = index+1; i <= index+2 && i < partyScripts.size(); ++i) {
                    if (!partyScripts[i] || !script(i).techniques.special) continue;
                    unit.request(0x210);
                    script(i).techniques.special = false;
                    scene.units[i].wait = 1;
                    script(i).cursor += 4;
                }
                break;
            default: {
                UnitController controller{unit, s.host.targeting()};
                if (!controller.update(controllerTag(image, s.primary), s.techniques,
                                       scene.records.sides[unit.side].formationThrust) &&
                    !controlSpecies(controllerTag(image, s.primary), index, unit))
                    this->unitCallback(s.primary, index, unit);
                break;
            }
        }
        auto& turns = scene.turns[unit.side];
        switch (s.secondary) {
            case 0x0209BBFC: break;
            case 0x0209EAE8:
                if (unit.queued) unit.request(unit.queued);
                unit.queued = 0;
                break;
            case 0x0209EBA8: case 0x0209EBF4:
                turns.skip(unit.slot, s.secondary == 0x0209EBF4);
                break;
            case 0x0209EB10: {
                struct Request {
                    Unit& unit;
                    void effect(uint16_t action) { unit.request(action); }
                } request{unit};
                auto& slot = turns.slots[unit.slot];
                slot.recovery = s.duration;
                slot.action = s.firstEffect;
                slot.chargedAction = s.secondEffect;
                turns.act(unit.slot, scene.actions[unit.side].age, request);
                break;
            }
            default:
                if (const auto tag = controllerTag(image, s.secondary); tag && !controlSpecies(tag, index, unit))
                    this->unitCallback(s.secondary, index, unit);
                break;
        }
    }

    void statusEffect(unsigned target, uint32_t definition) {
        launch(target, Launch{definition});
    }

    bool contact(Contact event, Actor& actor, Unit& unit) {
        const auto& a = actorScript(unsigned(&actor - scene.actors.data()));
        switch (event) {
            case Contact::secondCheck:
                if (auto accept = checkContact(a.predicate, actor, unit)) return *accept;
                return this->onContact(a.predicate, actor, unit);
            case Contact::unitFollowup: {
                if (unit.index >= partyScripts.size() || !partyScripts[unit.index])
                    return Services::contact(event, actor, unit);
                auto& u = script(unit.index);
                if (interruptTechnique(controllerTag(image, u.followup), unit, u.techniques,
                                       scene.actions[unit.side].heldSelect, scene.previousCombo,
                                       scene.records.sides[1-unit.side].battleFlags, u.host)) return true;
                return this->onContact(u.followup, actor, unit);
            }
            case Contact::actorFollowup: {
                const Unit* owner = unsigned(actor.owner) < scene.units.size() ? &scene.units[actor.owner] : nullptr;
                auto& hp = unit.index < 6 ? health(unit.index) : unit.extraHp;
                if (finishContact(controllerTag(image, a.followup), actor, unit, owner, hp, encounterId,
                                  scene.combat.mode, scene.records.sides[actor.side].battleFlags, *this)) return true;
                return this->onContact(a.followup, actor, unit);
            }
            default: return Services::contact(event, actor, unit);
        }
    }
};

} // namespace spectrobes::battle
