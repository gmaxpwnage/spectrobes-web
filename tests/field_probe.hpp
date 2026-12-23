#pragma once

#include "encounter_probe.hpp"
#include "ultimate_probe.hpp"
#include "symbol_probe.hpp"
#include "map_probe.hpp"
#include "../game/map/battle_entry.hpp"

#ifdef REFERENCE_TEST
namespace field_test {
using namespace spectrobes::battle;

extern "C" bool roomBattle(const uint8_t* file, unsigned size, const uint8_t* main,
                           uint8_t* previous, unsigned length) {
    namespace map = spectrobes::map;
    struct Services {
        spectrobes::Bytes file;
        symbol_test::Host randomSource;
        Services& player() { return *this; }
        auto& symbols() { return randomSource; }
        bool flag(unsigned) { return false; }
        void bury(spectrobes::Bytes, spectrobes::map::Save&) {}
        spectrobes::Bytes archive(const std::string& name) {
            return name == "Apl_Kan/P2A3b.bin" ? file : spectrobes::Bytes{};
        }
    } services;
    services.file = {file,size};
    services.randomSource.table = {main+0x6F47C,16384};
    map::Save save;
    auto party = spectrobes::Party::decode({previous,length});
    if (!party) return false;
    save.party = *party;
    save.location.flags = 0x2308;
    save.location.scene = 2;
    map::Scene room;
    if (!room.enterRoom({main+0x7347C,258},save,services) || !room.placeSymbols(save,services.symbols()) || room.symbols.empty()) return false;
    // Put the player at the first placed symbol to guarantee contact.
    room.field.position = room.symbols.front().position;
    if (!room.updateSymbols(save,services.symbols()) || room.field.request != map::Exit::battle)
        return false;
    map_test::Host transitionHost;
    room.transition.delay = 96;
    auto target = map::Target::none;
    for (int frame = 0; frame <= 96; ++frame) {
        transitionHost.trace = 0;
        target = room.transition.tick(true,save,room.field,transitionHost);
        if (frame < 96 && target != map::Target::none) return false;
    }
    if (target != map::Target::battle) return false;
    auto record = map::battleEntry(save,target,{previous,length},0x02074608);
    if (!record) return false;
    std::copy(record->begin(),record->end(),previous);
    return true;
}

extern "C" bool variantBattle(uint8_t* previous, unsigned length, unsigned variant) {
    namespace map = spectrobes::map;
    map::Save save;
    auto party = spectrobes::Party::decode({previous,length});
    if (!party) return false;
    save.party = *party;
    save.location.scene = 2;
    save.encounter.slots[0] = 7;
    save.encounter.mode = 1;
    save.encounter.variant = uint8_t(variant);
    map::Field field;
    field.request = map::Exit::battleVariant;
    map_test::Host host;
    map::Transition transition;
    auto target = transition.tick(true,save,field,host);
    if (target != map::Target::battleVariant) return false;
    auto record = map::battleEntry(save,target,{previous,length},0x02074608);
    if (!record) return false;
    std::copy(record->begin(),record->end(),previous);
    return true;
}

struct Services : encounter_test::Services {
    uint32_t missing = 0;
    void unitCallback(uint32_t id, unsigned, Unit&) { missing = id; }
    void actorCallback(uint32_t id, unsigned, Actor&) { missing = id; }
    bool onContact(uint32_t id, Actor&, Unit&) { missing = id; return false; }
    uint16_t buttons = 0;
    void readPlayer(unsigned player, Input& input) { input.keys = player ? 0 : buttons; }
};

extern "C" unsigned fieldReplay(const uint8_t* main, unsigned size,
                                const uint8_t* overlay, unsigned length,
                                const uint8_t* pack, unsigned packSize,
                                const uint8_t* localized, unsigned localizedSize,
                                const uint8_t* save, const uint16_t* trace, unsigned frames, int* out,
                                int* summary, const uint8_t* ultimate, unsigned ultimateSize) {
    Scene scene;
    Programs<Services> host(scene, {overlay, length, 0x020957E0});
    host.resources = {{main, size}, {overlay, length}, {pack, packSize}};
    std::memcpy(host.table, main + 0x6F47C, sizeof(host.table));
    std::memcpy(host.atan, main + 0x75D80, sizeof(host.atan));
    std::memcpy(host.sine, main + 0x75F84, sizeof(host.sine));
    int32_t scales[32];
    std::memcpy(scales, overlay + 0xC9A9C-0x957E0, sizeof(scales));
    scene.arena.shadowScales = scales;
    if (!host.enterField({save, 0x1600}, 0x02130000, {localized, localizedSize})) return 1;
    const spectrobes::Bytes record{save,0x1600};
    const int count = 3 + (record.half(0x1080) != 0) + (record.half(0x1084) != 0)
                        + (record.half(0x1088) != 0);
    scene.intro = Scene::Intro::done;
    scene.combat.flags = 3;

    for (unsigned frame = 0; frame < frames; ++frame) {
        host.buttons = trace[frame];
        scene.tick(host);
        if (host.missing) {
            summary[0] = frame;
            return host.missing;
        }
        for (int i = 0; i < count; ++i) {
            const auto& u = scene.units[i];
            const auto& s = host.script(i);
            const int values[] = {int(s.cursor), u.action, u.pending, u.wait, u.state,
                u.center.x, u.center.y, u.velocity.x, u.velocity.y, u.rotation[0].angle,
                s.animation.tracks[0].frame, scene.combat.teams[i/3].hp[i%3], u.fallback,
                u.queued, int(s.primary), int(s.secondary)};
            for (int v : values) *out++ = v;
        }
        const auto& a = scene.actions[0];
        const int fields[] = {a.charge, a.reserve, int(a.available), a.lock, a.mode,
            scene.combat.teams[0].variant, a.age, scene.combat.combo, int(scene.combat.flags),
            int(scene.combat.phase), scene.combat.frames, int(scene.combat.result)};
        for (int v : fields) *out++ = v;
        if (!host.step) continue;
        scene.dispatch(scene.combat.mode, 2, host);
        *summary++ = frame + 1;
        *summary++ = int(host.destination);
        *summary++ = host.cleanups;
        *summary++ = host.saved.hp;
        *summary++ = host.saved.members[1];
        *summary++ = host.saved.members[2];
        *summary++ = host.saved.selectedItem;
        *summary++ = host.saved.inventory[67-47];
        for (const auto& team : scene.records.sides) {
            for (int hp : team.hp) *summary++ = hp;
            *summary++ = team.damageDealt;
        }
        if (host.destination != Target::ultimate) break;
        spectrobes::ultimate::Scene presentation;
        const auto selection = spectrobes::ultimate::Selection::decode(0, scene.combat.combo);
        if (!selection) return 2;
        presentation.current = *selection;
        ultimate_test::Audio audio;
        auto playback = spectrobes::ultimate::Playback<ultimate_test::Audio>::open(
            {ultimate, ultimateSize}, selection->sequence, host.resources.archive(), audio);
        if (!playback) return 4;
        while (!playback->finished) {
            if (!playback->tick() || playback->frame > 640) return 5;
        }
        presentation.finished = playback->finished;
        const auto transition = presentation.leave(0x02074608);
        *summary++ = selection->sequence;
        *summary++ = transition.descriptor;
        *summary++ = transition.argument;
        if (transition.action != spectrobes::ultimate::Transition::Action::resume ||
            transition.argument != 2 || !host.resumeField()) return 3;
        *summary++ = scene.previousCombo;
        *summary++ = playback->frame;
        host.step = 0;
        scene.intro = Scene::Intro::done;
        scene.combat.flags = 3;
    }
    return 0;
}
} // namespace field_test
#endif
