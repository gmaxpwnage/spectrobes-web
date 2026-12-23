#pragma once

#include "../core/location.hpp"
#include "../core/packed_list.hpp"
#include "../save/party.hpp"
#include <array>
#include <vector>

namespace spectrobes::map {

// 02097244. The numeric values are the map's requests, including holes.
// Nothing in the US release requests `encounter` (11): every write to the
// request at field+0x4896 stores a constant, and none is 11. The map
// still handles it like `battle`.
enum class Exit : uint16_t {
    idle, reset, reload, battle, excavation, unused5, move, lab, planetSelect,
    mobile, unused10, encounter, unused12, items, tools, equipment, minerals,
    cubeList, card, movie, battleVariant, backup, eventP6, wireless, wifi,
    staff, transfer, unused27, fossilExp, mobileStatus
};

enum class Target {
    none, fallback, map, excavation, lab, planetSelect, mobile, items, tools,
    equipment, minerals, cubeList, card, movie, battleVariant, backup, eventP6,
    wireless, wifi, staff, fossilExp, mobileStatus, briefing, battle
};

struct Encounter {
    std::array<uint16_t, 3> slots{};
    uint16_t group = 0, mode = 0, enabled = 0, origin = 0;
    uint8_t variant = 0;
};

using ObjectState = std::array<uint32_t, 5>;

struct Save {
    // Four-byte records at save+0x12E8, the list WakeUp picks from.
    struct Fossil {
        uint16_t id = 0;
        uint8_t value = 0; // Quality in percent.
        uint8_t flags = 0; // See custom_part.hpp.
        bool blank() const { return !id && !value && !flags; }
    };
    struct SymbolState {
        Vector3 position{};
        int32_t index = -1;
    };
    Party party;
    std::array<uint8_t, 72> itemCounts{};  // save+0x1504
    std::array<Fossil, 99> fossils{};
    std::array<uint32_t, 2> mineralsFound{}; // save+0x1544
    std::array<uint32_t, 2> unlocked{};    // save+0x154C, set by 02013AF4, then the inventory
    uint16_t fossilsFound = 0;             // save+6, stops at 4
    Location location;
    bool surfaceFlag = false;
    uint16_t transferDelay = 0;
    uint16_t mapId = 0, field = 0, display = 0, transition = 0;
    int8_t fieldMusic = 0;
    // 0x88A is the number of symbol slots preserved on return.
    std::array<SymbolState,16> symbols{};
    uint32_t status = 0;
    uint32_t flies = 0;  // the Jet Pack is on, and the field begins with the flight out of it
    std::array<uint32_t, 20> progress{};
    std::array<uint8_t, 8> milestones{};  // save+0x58, tested by command 27; meaning unknown
    // Hit points in the seven 64-byte records from save+0x1124, and the
    // party's own at save+0x15FC.
    struct Vitals {
        uint16_t hp = 0, maxHp = 0;
    };
    std::array<Vitals, 7> vitals{};
    uint16_t maxHp = 0;      // save+0x15FE, beside party.hp
    std::array<uint8_t, 3> gear{}; // save+0x1574, see equipment_screen.hpp. The armor is party.equipment.
    uint8_t ultimate = 0;          // save+0x1578, the item of the chosen Ultimate form. Command 34 sets the first one, 55.
    std::array<uint32_t, 4> dug{};  // save+0x68, one bit for each entry of `objects` already dug up
    uint16_t digs = 0;              // save+0x7E
    uint16_t find = 0;              // save+0x10EC, see find_code.hpp
    std::vector<ObjectState> objects;
    Vector3 eye{}, focus{}, offset{};
    Encounter encounter;

    // 02017344 and 020172F8 access the bitset starting at save+8.
    bool flag(unsigned id) const {
        return id/32 < progress.size() && (progress[id/32] & (1u << (id%32)));
    }
    void setFlag(unsigned id, bool value) {
        if (id/32 >= progress.size()) return;
        const auto mask = 1u << (id%32);
        if (value) progress[id/32] |= mask;
        else progress[id/32] &= ~mask;
    }
    void complete(unsigned id) { setFlag(id,true); }

    // 020127E8. Returns false when the list is full.
    bool addFossil(Fossil fossil) {
        const auto place = freePlace(fossils, [](const Fossil& f) { return f.blank(); });
        if (!place) return false;
        fossils[*place] = fossil;
        return true;
    }
};

struct Field {
    Exit request = Exit::idle;
    uint8_t exitSound = 0;
    Vector3 position{}, eye{}, focus{}, shopFocus{}, offset{};
    uint16_t heading = 0;
    bool scripted = false;
    bool bossEvent = false;      // +0x48BA, see boss_figure.hpp
    bool statusChanged = false;  // +0x48BB, raised by 020ACACC after healing
    std::vector<ObjectState> objects;
};

// 020983C8. The first step when the map loads. Anyone who lost a battle wakes
// up at home with full health. A won story battle sets its flag. After a boss
// battle the figure on the map also has to collapse or vanish, and the next
// story event waits for that.
inline void returnFromBattle(Save& save, Field& field, bool won) {
    const auto scene = save.location.scene;
    if (!won && (scene == 4 || scene == 15 || scene == 16)) {
        save.location.flags = 0x100;
        save.location.position = {40960, 4505, -98304};
        save.location.heading = 0;
        save.location.enter(8);
        save.party.hp = save.maxHp;
        save.mapId = 0xFFFE;
    }
    struct Battle {
        uint16_t event, flag;
        bool boss;
    };
    static constexpr Battle battles[] = {
        {157, 603, false}, {177, 604, false}, {191, 605, true}, {206, 606, true}, {218, 607, true},
        {223, 608, true},  {251, 609, true},  {253, 610, true}, {602, 610, true}, {256, 611, true},
    };
    field.bossEvent = false;
    for (const auto& battle : battles) {
        if (battle.event != save.mapId) continue;
        save.setFlag(battle.flag, true);
        field.bossEvent = battle.boss;
    }
}

// 02097CDC. Scripted encounters can replace the normal battle setup.
// Unlisted maps still record their origin. Map 157 goes through a briefing.
inline Target prepareBattle(Save& save, const Field& field) {
    auto& location = save.location;
    location.enter(4);
    if (!field.scripted) return Target::battle;
    struct Preset {
        uint16_t map, scene, group;
        std::array<uint16_t, 3> slots;
    };
    constexpr Preset presets[] = {
        {157, 27,  2, {39, 39, 39}},
        {177, 15,  5, {1, 1, 1}},
        {191, 15, 17, {101, 102, 103}},
        {206, 16, 18, {201, 202, 203}},
        {218, 16, 19, {301, 0, 0}},
        {223, 16, 20, {401, 402, 403}},
        {251, 16, 21, {501, 502, 503}},
        {253, 16, 22, {601, 602, 602}},
        {256, 16, 23, {701, 0, 0}},
        {602, 16, 22, {601, 602, 602}}
    };
    save.encounter.origin = save.mapId;
    for (const auto& preset : presets) {
        if (preset.map != save.mapId) continue;
        if (preset.scene != 27) {
            save.eye = field.eye;
            save.focus = field.focus;
        }
        location.enter(preset.scene);
        save.encounter = {preset.slots, preset.group, 4, 1, save.mapId};
        break;
    }
    return location.scene == 27 ? Target::briefing : Target::battle;
}

struct Transition {
    bool finished = false;
    uint32_t delay = 0;
    bool pendingMusic = false;
    uint16_t musicDelay = 0;
    int8_t music = 0;

    // 0209720C..02097C40. A scene change is synchronous. Check the music
    // and overlay conditions after the destination has been installed.
    template<class Host>
    Target tick(bool atRoot, Save& save, const Field& field, Host& host) {
        if (atRoot) finished = true;
        const auto target = finished ? resolve(save, field) : Target::none;
        if (target != Target::none) {
            const bool transfer = field.request == Exit::move || field.request == Exit::transfer;
            host.change(target);
            if (transfer && host.musicChanged()) host.fadeMusic(30);
        }
        if (pendingMusic && !host.musicBlocked()) {
            if (musicDelay) --musicDelay;
            else {
                host.playMusic(music);
                pendingMusic = false;
            }
        }
        if (save.location.scene != 5) host.updateOverlay();
        host.finishFrame();
        return target;
    }

private:
    Target resolve(Save& save, const Field& field) {
        auto& location = save.location;
        // Most destinations save the current pose and clear the same
        // transition field. Shops and tools need different camera data.
        auto enter = [&](uint16_t scene, Target target) {
            location.enter(scene);
            location.position = field.position;
            location.heading = field.heading;
            return target;
        };
        auto regular = [&](uint16_t scene, Target target) {
            save.transition = 0;
            return enter(scene, target);
        };
        switch (field.request) {
            case Exit::reset:
                location.enter(0);
                location.flags = 256;
                save.status = 65;
                save.display = 0x2200;
                save.dug.fill(0);
                save.progress.fill(0);
                save.field = save.encounter.origin = save.transition = 0;
                return Target::fallback;
            case Exit::reload:
                location.enter(14);
                save.transition = 0;
                return Target::map;
            case Exit::battle:
            case Exit::encounter:
                if (delay) {
                    --delay;
                    return Target::none;
                }
                save.objects = field.objects;
                location.position = field.position;
                location.heading = field.heading;
                save.transition = 0;
                return prepareBattle(save, field);
            case Exit::excavation:
            case Exit::mobile:
            case Exit::mobileStatus:
                save.objects = field.objects;
                save.offset = field.offset;
                if (field.request == Exit::excavation) return enter(6, Target::excavation);
                if (field.request == Exit::mobile) return enter(7, Target::mobile);
                return enter(30, Target::mobileStatus);
            case Exit::move:
            case Exit::transfer:
                location.enter(field.request == Exit::move ? 3 : 26);
                location.position = field.position;
                save.transition = 0;
                return Target::map;
            case Exit::lab:
                save.objects = field.objects;
                return regular(8, Target::lab);
            case Exit::planetSelect: return regular(12, Target::planetSelect);
            case Exit::items:
            case Exit::tools:
            case Exit::equipment:
            case Exit::minerals: {
                save.objects = field.objects;
                save.eye = field.eye;
                save.focus = field.shopFocus;
                constexpr Target shops[] = {Target::items, Target::tools, Target::equipment, Target::minerals};
                return enter(11, shops[int(field.request) - int(Exit::items)]);
            }
            case Exit::cubeList: return regular(18, Target::cubeList);
            case Exit::card: return regular(19, Target::card);
            case Exit::movie: return regular(20, Target::movie);
            case Exit::battleVariant:
                save.objects = field.objects;
                location.enter(28);
                location.position = field.position;
                save.transition = 0;
                return Target::battleVariant;
            case Exit::backup: return regular(21, Target::backup);
            case Exit::eventP6: return regular(22, Target::eventP6);
            case Exit::wireless: return regular(23, Target::wireless);
            case Exit::wifi: return regular(24, Target::wifi);
            case Exit::staff:
                location.enter(25);
                save.transition = 0;
                return Target::staff;
            case Exit::fossilExp: return regular(29, Target::fossilExp);
            default: return Target::none;
        }
    }
};

} // namespace spectrobes::map
