#pragma once

#include "../graphics/brightness.hpp"
#include "../core/input.hpp"
#include "../core/scene_manager.hpp"
#include "actions.hpp"
#include "camera.hpp"
#include "turns.hpp"
#include "unit.hpp"
#include "contacts.hpp"
#include <vector>

namespace spectrobes::battle {

// The two map descriptors use modes 0 and 1. Mode 2 inserts two
// communication steps around the shared frame handler.
enum class Handler { idle, begin, synchronize, update, wait, close };

constexpr Handler route(Mode mode, uint32_t step) {
    using H = Handler;
    constexpr H solo[] = {H::begin, H::update, H::close};
    constexpr H link[] = {H::begin, H::synchronize, H::update, H::wait, H::close};
    if (mode == Mode::linked) return step < 5 ? link[step] : H::idle;
    return step < 3 ? solo[step] : H::idle;
}

enum class Target { none, map, fallback, ultimate, interrupted };

struct Exit {
    Mode mode = Mode::normal;
    bool allocated = true;
    uint16_t won = 0, localStatus = 0;
    unsigned result = 0;

    // 02096B88..02096D74. Each result branch invokes the cleanup helper
    // before the common tail invokes it again. Preserve both notifications.
    template<class Host, class Store, class Finish>
    Target close(Host& host, Store store, Finish finish) {
        if (!allocated) return Target::none;
        if (mode == Mode::linked) host.endLink();
        Target destination;
        if (mode == Mode::normal && (!won || localStatus)) {
            store();
            destination = Target::map;
        } else {
            if (mode == Mode::linked && result != 6) store();
            finish();
            destination = result == 6 ? Target::ultimate : Target::fallback;
        }
        host.change(destination);
        if (destination == Target::ultimate) host.cleanup();
        host.cleanup();
        allocated = false;
        return destination;
    }
};

struct Input {
    uint16_t id = 0, keys = 0;
    input::Sample touch;

    // 02097C60 initializes both repeat counters for each player.
    input::Keypad keypad{30, 15};
    input::Stylus stylus{30, 15};

    void update(bool suppressed) {
        keypad.update(keys, suppressed);
        stylus.update(touch, suppressed);
    }
};

struct Controls {
    std::vector<Input> players;
    Input local;
    bool suppressed = false;

    input::Buttons buttons(unsigned side) const {
        return side < players.size() ? players[side].keypad.visible : input::Buttons{};
    }

    static constexpr uint16_t pressed(uint16_t keys, uint16_t extended) {
        return ~(keys | extended) & 0x2fff;
    }
};

// Keep unresolved subsystem calls identifiable by their overlay addresses.
// These values identify callbacks for comparison, never guest code to execute.
enum class Pass {
    beginSprites, stage, replenish, commands, controllers,
    updateUnits, updateAuxiliary, updateActors, animateSprites, update1BE0C,
    moveUnits, moveActors, separateUnits, actorContacts, unitScripts,
    auxiliaryScripts, actorScripts, publishUnits, publishAuxiliary, publishActors,
    submitSprites, update1BBA8, finishUnits, finishAuxiliary, finishActors,
    finishSprites, endSprites, update1BEC8, advanceAnimations, camera,
    resetGeometry, resetState, finishCamera, flush
};

struct Scene {
    Controls controls;
    uint16_t argument = 0, previousCombo = 0;
    uint32_t seed = 0;
    uint8_t randomWord = 0, randomSlot = 0;

    // 0209E678. Cycle through the six party slots and the sixteen
    // words at 020C0FBC independently. Both indices survive a resume.
    uint32_t random(uint32_t word) {
        const auto& unit = units[randomSlot];
        const auto hp = combat.teams[randomSlot / 3].hp[randomSlot % 3];
        seed += word + hp + (((unit.center.x >> 8) + (unit.center.y >> 8)) & 255);
        randomWord = (randomWord + 1) & 15;
        randomSlot = (randomSlot + 1) % 6;
        return seed;
    }
    bool allocated = false;
    Combat combat;
    Records records;
    std::array<Actions, 2> actions{};
    std::array<Turns, 2> turns{};
    CameraRig camera;
    Arena arena;
    // 0209792C. Child spawns reuse slots, so a callback cannot invalidate
    // the object currently being updated.
    static constexpr unsigned actorCount = 48;
    std::vector<Actor> actors = std::vector<Actor>(actorCount);

    // 020A0A64. Retiring actors remain allocated until the finish pass.
    int freeActor() const {
        for (unsigned i = 0; i < actors.size(); ++i)
            if (!actors[i].present) return int(i);
        return -1;
    }

    std::vector<Unit> units = std::vector<Unit>(6);
    bool scripted = false, resultsView = false;
    bool interrupted = false, secondField = false;
    uint16_t top = 0, bottom = 0, scanline = 0;

    explicit Scene(unsigned local = 0) : camera(local) { combat.local = local; }

    // 0209E898. Bit 1 resumes a previously selected partner combination.
    // Both paths clear the live command and invalidate the last outcome.
    void begin(Mode entry, uint16_t parameter) {
        // A new overlay context is allocated even when the saved team
        // records persist across an Ultimate sequence.
        interrupted = resultsView = false;
        intro = Intro::fade;
        signals = {};
        combat.phase = Phase::active;
        combat.flags = combat.result = combat.frames = combat.cue = 0;
        combat.mode = entry;
        argument = parameter;
        previousCombo = (argument & 2) ? combat.combo : 0;
        if (!(argument & 2)) {
            combat.timer = combat.elapsed = {};
            seed = 0x87654321;
            randomWord = randomSlot = 0;
        }
        turns = {};
        actors.assign(actorCount, Actor{});
        units.assign(6, Unit{});
        for (unsigned i = 0; i < units.size(); ++i) units[i].side = i / 3;
        for (unsigned side = 0; side < 2; ++side) {
            auto& pad = actions[side];
            if (!(argument & 2)) {
                pad = {};
                pad.charge = Actions::full;
                records.sides[side] = {};
                combat.teams[side].variant = 0;
            }
            pad.page = pad.mode = pad.subpage = 0;
            pad.available = pad.heldSelect = pad.age = 0;
            combat.teams[side].status = 0;
        }
        combat.combo = 0;
        combat.won = combat.winner = 0xffff;
        combat.local = 0;
        combat.linked = false;
        controls = {};
        allocated = true;
    }

    // The outer scene manager owns the step. The battle's own handler
    // changes independently while the manager stays on the update step.
    template<class Host>
    void dispatch(Mode entry, uint32_t step, Host& host) {
        switch (route(entry, step)) {
            case Handler::idle: break;
            case Handler::begin:
                begin(entry, host.argument());
                host.initialize(*this);
                camera = CameraRig(combat.local);
                host.nextStep();
                break;
            case Handler::synchronize:
                host.exchange();
                poll(host.syncStatus(), host);
                break;
            case Handler::update: tick(host); break;
            case Handler::wait: poll(host.waitStatus(), host); break;
            case Handler::close: {
                syncSlots();
                Exit exit{combat.mode, allocated, combat.won, combat.teams[combat.local].status, combat.result};
                exit.close(host, [&] {
                    records.store(host.party(), combat, turns[combat.local]);
                }, [&] { records.finish(combat); });
                allocated = exit.allocated;
                break;
            }
        }
    }

    // 02095878, 020958B8
    template<class Host>
    void poll(int status, Host& host) {
        if (status == 1) host.nextStep();
        if (status == 2) {
            host.change(Target::interrupted);
            host.cleanup();
            allocated = false;
        }
    }

    // 0209699C and 02096750. The linked intro only watches the first
    // completion signal. Solo accepts either sprite's signal.
    enum class Intro { fade, banners, done };
    Intro intro = Intro::fade;
    std::array<uint16_t, 2> signals{};

    template<class Host>
    void update(Host& host) {
        switch (intro) {
            case Intro::fade:
                if (!fadeScreens(top, bottom, 0)) return;
                if (combat.mode == Mode::variant) {
                    host.introSprite(0, -40, 72);
                    host.introSprite(1, 256, 72);
                    host.introSprite(2, 276, 72);
                } else host.introSprite(3, 128, 72);
                intro = Intro::banners;
                return;
            case Intro::banners:
                if (signals[0] != 1 && (combat.linked || signals[1] != 1)) return;
                host.loadBanner(0x626);
                host.startMusic();
                combat.flags = 3;
                intro = Intro::done;
                return;
            case Intro::done: break;
        }
        if (combat.phase == Phase::fade) {
            if (fadeScreens(top, bottom, 31)) host.nextStep();
        } else {
            // The result handler changes the leader's action flags before
            // requesting a victory pose. These are shared with the scripts.
            auto& leader = units[3 * combat.local];
            auto& team = combat.teams[combat.local];
            team.effects = leader.effects;
            combat.tick(host);
            leader.effects = team.effects;
            if (combat.phase == Phase::result) resultsView = true;
        }
    }

    // Six combatant slots precede any additional arena units. The
    // command and turn handlers read these slots before timers advance.
    void syncSlots() {
        for (unsigned i = 0; i < 6; ++i) {
            const unsigned side = i / 3, slot = i % 3;
            auto& pad = actions[side];
            pad.firstDelay[slot] = units[i].timers[2];
            pad.secondDelay[slot] = units[i].timers[3];
            if (slot) pad.partners[slot-1].present = units[i].present;
            turns[side].slots[slot].present = units[i].present;
        }
    }

    template<class Host>
    void updateUnits(Pass pass, Host& host) {
        for (unsigned i = 0; i < units.size(); ++i) {
            auto& unit = units[i];
            if (pass == Pass::finishUnits) {
                unit.finish();
                continue;
            }
            if (!unit.active()) continue;
            switch (pass) {
                case Pass::updateUnits:
                    host.control(i, unit);
                    unit.countdown(host.script(i));
                    break;
                case Pass::moveUnits: unit.move(host.movementTables()); break;
                case Pass::unitScripts: unit.runScript(host.script(i)); break;
                case Pass::publishUnits: unit.publish(arena, host.movementTables()); break;
                default: break;
            }
        }
    }

    template<class Host>
    void updateActors(Pass pass, Host& host) {
        for (unsigned i = 0; i < actors.size(); ++i) {
            auto& actor = actors[i];
            if (pass == Pass::finishActors) {
                actor.finish(host);
                continue;
            }
            if (!actor.active()) continue;
            switch (pass) {
                case Pass::updateActors:
                    host.control(i, actor);
                    actor.countdown();
                    break;
                case Pass::moveActors: actor.move(arena, host.movementTables()); break;
                case Pass::actorScripts: actor.runScript(units, host.actorScript(i)); break;
                case Pass::publishActors: actor.publish(arena); break;
                default: break;
            }
        }
    }

    template<class Host>
    void tick(Host& host) {
        frame(host, [&] { update(host); }, [&](Pass pass) {
            switch (pass) {
                case Pass::replenish:
                    for (unsigned side = 0; side < 2; ++side)
                        actions[side].replenish(side == combat.local, host.commands(side));
                    break;
                case Pass::commands:
                    syncSlots();
                    for (unsigned side = 0; side < 2; ++side)
                        actions[side].tick(combat, side, host.held(side), host.released(side),
                                           scripted, host.commands(side));
                    break;
                case Pass::controllers:
                    for (unsigned side = 0; side < 2; ++side)
                        turns[side].tick(combat.teams[side]);
                    break;
                case Pass::updateUnits: case Pass::moveUnits: case Pass::unitScripts:
                case Pass::publishUnits: case Pass::finishUnits:
                    updateUnits(pass, host);
                    break;
                case Pass::updateActors: case Pass::moveActors: case Pass::actorScripts:
                case Pass::publishActors: case Pass::finishActors:
                    updateActors(pass, host);
                    break;
                case Pass::actorContacts:
                    resolveContacts(actors, units, combat, records, host);
                    break;
                case Pass::separateUnits:
                    separate(units, host.movementTables());
                    break;
                case Pass::camera: {
                    auto& unit = units[3 * combat.local];
                    Leader leader{unit.position, unit.rotation[0].angle, combat.teams[combat.local].hp[0] != 0};
                    if (resultsView) camera.approachResults(combat.local, leader);
                    camera.update(leader, host.angles());
                    unit.rotation[0].angle = leader.facing;
                    host.submit(camera);
                    break;
                }
                default: host.run(pass);
            }
        });
    }

    // 02095C50. Network stalls still execute the two pre-frame services.
    // The handler runs before the conditional passes and may alter flags.
    template<class Host, class Update, class Run>
    void frame(Host& host, Update updateHandler, Run run) {
        host.prepare();
        if (combat.linked && host.disconnected()) {
            combat.flags = 0;
            host.fadeSound(20);
            interrupted = true;
        }
        if (combat.linked && !host.ready()) return;

        for (unsigned i = 0; i < controls.players.size(); ++i) {
            auto& player = controls.players[i];
            host.readPlayer(i, player);
            player.update(controls.suppressed);
        }
        host.input(controls.local);
        controls.local.update(controls.suppressed);
        host.upload();
        if (interrupted) {
            if (fadeScreens(top, bottom, 31)) {
                host.change(Target::interrupted);
                host.cleanup();
                allocated = false;
            }
        } else updateHandler();

        using P = Pass;
        run(P::beginSprites);
        run(P::stage);
        if (combat.flags & 1) {
            run(P::replenish);
            run(P::commands);
            run(P::controllers);
        }
        for (auto pass : {P::updateUnits, P::updateAuxiliary, P::updateActors, P::animateSprites,
                          P::update1BE0C, P::moveUnits, P::moveActors, P::separateUnits})
            run(pass);
        if (combat.flags & 2) run(P::actorContacts);
        for (auto pass : {P::unitScripts, P::auxiliaryScripts, P::actorScripts, P::publishUnits,
                          P::publishAuxiliary, P::publishActors, P::submitSprites, P::update1BBA8,
                          P::finishUnits, P::finishAuxiliary, P::finishActors, P::finishSprites,
                          P::endSprites, P::update1BEC8, P::advanceAnimations, P::camera,
                          P::resetGeometry, P::resetState, P::finishCamera, P::flush})
            run(pass);

        scanline = host.scanline() + (secondField ? 263 : 0);
        if (!secondField) host.refreshDisplay();
        host.swapBuffers(3);
        host.sample(controls.local);
    }
};

} // namespace spectrobes::battle
