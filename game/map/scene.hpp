#pragma once

#include "tasks.hpp"
#include "camera.hpp"
#include "player.hpp"
#include "message.hpp"
#include "commands.hpp"
#include "encounter.hpp"
#include "archive.hpp"
#include "boss_figure.hpp"
#include "flight.hpp"
#include <functional>
#include "../core/object_list.hpp"

namespace spectrobes::map {

enum class Pass {
    upload, input, tasks, resetGeometry, resetState, camera, field, draw,
    prepareOverlay, drawOverlay, advanceAnimations, updateModels, finishCamera, extra
};

struct Scene {
    Tasks tasks;
    Transition transition;
    Field field;
    enum class Actor { player, message };
    ObjectList<Actor> objects{2};
    Player player;
    RoomActors room;
    RoomSelection selection;
    RoomEncounters encounters;
    std::vector<EncounterSymbol> symbols;
    struct Boss {
        size_t actor; // Index in player.actors.
        BossFigure figure;
    };
    std::vector<Boss> bosses;
    std::function<void()> flight;  // takes the place of the player, see flight.hpp
    BossFigure::Files bossFiles; // Supplied by the host before a room loads.
    std::optional<Vector3> dialogueAnchor;
    Message message;
    std::optional<EventScripts> scripts;
    DialogueFont font;  // main pack, for dialogue spacing
    Pack pack;          // main pack, for portrait palettes
    std::optional<FieldCommands> commands;
    enum class ScriptPhase { setup, execute, advance };
    ScriptPhase scriptPhase = ScriptPhase::setup;
    CameraRig rig;
    Camera camera;
    uint32_t layers = 0;
    bool overlay = false, showLayers = false, extraPass = false;

    // Called by the player object during the field's object pass.
    template<class Host>
    void updatePlayer(Save& save, Host& host) {
        player.tick(save, field, tasks, showLayers, layers, host);
    }

    // 0209B86C. Decode into temporaries so a bad room cannot replace
    // only the triggers or only the interaction list.
    template<class Host>
    bool loadInteractions(Bytes directory, const Save& save, Host& host) {
        auto definitions = RoomActors::load(directory);
        auto triggers = Triggers::load(directory,host);
        if (!definitions || !triggers) return false;
        std::vector<InteractionActor> actors;
        std::vector<Boss> figures;
        for (unsigned i = 0; i < definitions->definitions.size(); ++i) {
            auto spawn = definitions->spawn(i);
            if (!spawn) return false;
            const auto& args = definitions->definitions[i].arguments;
            if (args.size() == 3)
                spawn->actor.hidden = host.flag(uint16_t(args[1])) && !host.flag(uint16_t(args[2]));
            if (spawn->kind == RoomActors::Kind::large)
                figures.push_back({i, BossFigure::place(spawn->actor, spawn->model, definitions->definitions[i].behavior,
                                                        save, field, bossFiles, [&](uint16_t id) { return host.flag(id); })});
            actors.push_back(spawn->actor);
        }
        room = std::move(*definitions);
        player.actors = std::move(actors);
        bosses = std::move(figures);
        player.triggers = std::move(*triggers);
        player.triggersEnabled = (fieldEntry(directory,1).half(42) & 32) != 0;
        dialogueAnchor.reset();
        return true;
    }

    template<class Host>
    bool enterRoom(Bytes angles, Save& save, Host& host) {
        auto next = save;
        auto path = archiveName(next.location.flags,next);
        if (!path) return false;
        auto selected = selectRoom(next.location.flags,next,[&](unsigned id) {
            return host.player().flag(id);
        });
        if (!loadRoom(host.archive(*path),selected.entry,angles,next,host)) return false;
        transition.music = int8_t(selected.cue);
        selection = selected;
        save = std::move(next);
        return true;
    }

    // 0209B86C / 02098F08. After a battle, call returnFromBattle first. Keep the room's decoded geometry and rules
    // after the temporary archive is released. The angle table is borrowed.
    template<class Host>
    bool loadRoom(Bytes file, unsigned entry, Bytes angles, Save& save, Host& host) {
        if (entry < 4) return false;
        auto bytes = unpackLz10(fieldEntry(file,entry));
        if (!bytes) return false;
        Bytes directory{bytes->data(),bytes->size()};
        auto rules = RoomEncounters::decode(directory);
        if (!rules || save.transition > rules->spawns.size()) return false;
        auto mesh = Ground::load(file,rules->groundVariant,angles);
        if (!mesh) return false;
        host.bury(directory, save);  // 0209BD8C
        if (!loadInteractions(directory,save,host.player())) return false;
        encounters = std::move(*rules);
        symbols.clear();
        player.ground = nullptr;
        player.roomGround = std::move(*mesh);
        // 02096B84: the player stays between the start of the first region and the end of the last one.
        const auto &first = player.roomGround->regions.front(), &last = player.roomGround->regions.back();
        player.minX = first.minX, player.minZ = first.minZ, player.maxX = last.maxX, player.maxZ = last.maxZ;
        player.lastContact = {};
        player.lastPosition = player.position = field.position;
        player.heading = field.heading;
        return true;
    }

    // 02099110. The enemies come after the player, and keep away from the place where the player arrives.
    template<class Host>
    bool placeSymbols(Save& save, Host& host) {
        const Ground* mesh = player.roomGround ? &*player.roomGround : player.ground;
        if (!mesh) return false;
        auto placements = encounters.place(save,field,host);
        if (!placements) return false;
        symbols.clear();
        for (auto& place : *placements) {
            auto& symbol = symbols.emplace_back();
            symbol.initialize(place.slot,place.position,*mesh,field);
            symbol.height = EncounterSymbol::size;
        }
        return true;
    }

    template<class Host>
    bool updateSymbols(Save& save, Host& host) {
        const Ground* mesh = player.roomGround ? &*player.roomGround : player.ground;
        for (auto it = symbols.rbegin(); it != symbols.rend(); ++it) {
            if (it->index >= encounters.spawns.size()) return false;
            if (!it->tick(encounters.spawns[it->index].rules,save,field,host,mesh)) return false;
        }
        return true;
    }

    // 020A9A2C and 020AADCC. Interaction order follows the linked list,
    // but the object manager updates equal-priority spawns newest first.
    template<class Host>
    void updateInteractions(Host& host) {
        if (!player.actors) return;
        auto floor = [&](Vector3 p) -> std::optional<int> {
            auto* mesh = player.roomGround ? &*player.roomGround : player.ground;
            if (!mesh) return host.floor(p);
            if (auto hit = mesh->probe(p)) return hit->coordinates.y;
            return {};
        };
        for (size_t i = player.actors->size(); i-- > 0;) {
            auto& actor = (*player.actors)[i];
            if (actor.removed) continue;
            const auto spawn = room.spawn(i);
            if (!spawn || spawn->kind == RoomActors::Kind::large) continue;
            const auto index = spawn->kind == RoomActors::Kind::normal ? i : actor.id;
            if (index >= room.definitions.size()) continue;
            const auto& d = room.definitions[index];
            if (actor.scripted && spawn->kind == RoomActors::Kind::normal) {
                actor.walk(floor);
            } else if (actor.requested) {
                constexpr uint16_t facing[] = {1,2,4,7,6,5,3,0};
                actor.facing = facing[Walk::heading(actor.position,field.position)/eighthTurn];
                actor.clip = actor.facing+1;
                actor.requested = false;
                const auto event = actor.argument < d.arguments.size() ? d.arguments[actor.argument] : 0;
                tasks.queue(field,uint16_t(event));
                showLayers = false;
                rig.alternate = true;
                field.shopFocus = actor.position;
                host.spokeTo(actor.position);  // 02017140 keeps the place on the screen in the save
                dialogueAnchor = actor.position;
                layers &= ~12u;
            } else if (spawn->kind == RoomActors::Kind::special && !field.scripted && d.behavior) {
                actor.wanderSpecial(host,floor);
            } else if (spawn->kind == RoomActors::Kind::normal && !field.scripted) {
                if (d.behavior >= 1 && d.behavior <= 3)
                    actor.wander(i,d.position,d.behavior,host,floor);
                else if (actor.pending && !rig.alternate && !d.behavior) {
                    actor.facing = uint16_t(d.heading);
                    actor.clip = actor.animation(actor.facing,false);
                    actor.pending = false;
                }
            }
        }
    }

    // `symbols` knows how the floor bends, and `effects` plays the sounds.
    template<class Host, class Effects>
    void updateBosses(const Save& save, Host& symbols, Effects& effects) {
        if (!player.actors) return;
        for (auto boss = bosses.rbegin(); boss != bosses.rend(); ++boss) {
            auto& actor = (*player.actors)[boss->actor];
            Vector3 offset{};
            symbols.offsets(actor.position,offset.y,offset.z);
            const auto sound = boss->figure.tick(actor,offset,save,field,bossFiles);
            if (sound != BossFigure::Sound::none) effects.sound(int(sound));
        }
    }

    // The three steps at 020D55E0
    template<class Host>
    bool runEvent(Save& save, Host& host) {
        if (scriptPhase == ScriptPhase::setup) {
            host.beginScript();
            save.mapId = 0xFFFE;  // the script can choose the next event
            scriptPhase = ScriptPhase::execute;
            return true;
        }
        if (scriptPhase == ScriptPhase::advance) {
            ++message.step;
            commands.reset();
            return true;
        }
        auto& vm = *commands;
        vm.shade = message.shade;
        vm.alpha = message.alpha;
        vm.targetAlpha = message.targetAlpha;
        auto result = vm.tick(save,field,player,rig,host);
        if (vm.writesLight) tasks.top = std::clamp(vm.light,-16,16);
        message.shade = vm.shade;
        message.targetAlpha = vm.targetAlpha;
        if (vm.pattern) message.variant = *vm.pattern, vm.pattern.reset();
        if (result == FieldCommands::Result::finished) scriptPhase = ScriptPhase::advance;
        if (result == FieldCommands::Result::external || result == FieldCommands::Result::invalid)
            return host.executeCommand(message,vm,result);
        return true;
    }

    // 020BFD2C runs a second three-step table inside the execute step.
    // The caller can provide a pack index and overlay to enable native
    // dispatch. Unrecovered commands stay at the current word for the host.
    template<class Host>
    bool updateMessage(Save& save, Host& host) {
        if (!message.delay && scripts) {
            const auto step = message.handler(save.location.scene == 12);
            if (step == Message::Step::script) {
                commands.reset();
                if (message.event < EventScripts::count) {
                    FieldCommands next;
                    next.scripts = *scripts;
                    next.font = font;
                    next.portraits.pack = pack;
                    if (next.load(message.event)) {
                        commands = std::move(next);
                        host.loadScript(message.event);
                        scriptPhase = ScriptPhase::setup;
                        ++message.step;
                        return true;
                    }
                }
            }
            if (step == Message::Step::execute && commands) {
                const auto phase = scriptPhase;
                const bool more = runEvent(save, host);
                host.drawEvent(phase == ScriptPhase::execute, commands ? &commands->portraits : nullptr);
                return more;
            }
        }
        return message.tick(save,tasks,layers,host);
    }

    template<class Host>
    void updateObjects(Save& save, Host& host) {
        updateInteractions(host.symbols());
        if (!bosses.empty()) updateBosses(save,host.symbols(),host.player());
        host.moveWeather();
        if (!symbols.empty()) updateSymbols(save,host.symbols());
        host.companions();  // the search and the partner, which are older than everyone else but the player
        objects.tick([&](auto& object) {
            if (object.kind == Actor::player) {
                if (flight) flight();
                else updatePlayer(save, host.player());
                return true;
            }
            message.topScreen = overlay;
            const bool active = updateMessage(save,host.dialogue());
            if (message.returned) {
                // 02099844 restores the field's display configuration.
                save.location.enter(2);
                overlay = false;
                layers &= ~12u;
                message.returned = false;
            }
            if (!active) {
                // 020997D4 refreshes triggers before moving away.
                field.scripted = rig.alternate = false;
                player.triggers.refresh(host.player());
                message.shade = 0;
                if (player.automatic) player.reverse = true;
            }
            return active;
        }, [&](auto& object) { host.drawObject(object.kind); },
           [&](auto& object) { host.releaseObject(object.kind); });
    }

    // 0209708C. Only resolve a map exit after submission. The local task
    // can change both the layer configuration and the pending exit.
    template<class Host>
    Target tick(Save& save, Host& host) {
        return frame(save, host, [&] {
            const auto event = tasks.tick(field, save, transition, showLayers, host);
            if (event != 0xffff) {
                commands.reset();
                message = {};
                message.event = event;
                objects.insert(Actor::message);
            }
        }, [&] {
            rig.update(field, host.angles());
            if (rig.build(field, overlay, host.up(), host.farZ(), camera)) host.submit(camera);
            updateObjects(save, host);
        }, [&] { return tasks.phase == Tasks::Phase::done; });
    }

    template<class Host, class Update, class View, class AtRoot>
    Target frame(Save& save, Host& host, Update update, View view, AtRoot atRoot) {
        host.run(Pass::upload);
        host.run(Pass::input);
        update();
        host.run(Pass::resetGeometry);
        host.run(Pass::resetState);
        host.run(Pass::camera);
        view();
        host.run(Pass::draw);

        constexpr uint32_t pair = (1 << 2) | (1 << 3);
        if (overlay) {
            if (showLayers) layers |= pair;
            else layers &= ~pair;
            host.run(Pass::prepareOverlay);
            host.run(Pass::drawOverlay);
        } else if (!field.scripted) layers &= ~pair;

        host.run(Pass::advanceAnimations);
        for (auto& boss : bosses) boss.figure.clip.advance();
        host.run(Pass::updateModels);
        host.run(Pass::finishCamera);
        if (extraPass || message.shade) {
            host.run(Pass::extra);
            message.advanceShade();
        }
        host.swapBuffers(3);
        return transition.tick(atRoot(), save, field, host);
    }
};

} // namespace spectrobes::map
