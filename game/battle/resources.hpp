#pragma once

#include "../resources.hpp"
#include "scene.hpp"
#include "script.hpp"

namespace spectrobes::battle {

// Address tables for the USA release. Supply section 0 and overlay 4
// separately, since they have different load addresses and lifetimes.
struct BattleResources {
    Bytes main, overlay, pack;

    Pack archive() const { return {main.slice(0x69584, 3156 * 4), pack}; }

    // 02022DE8 and 02022C2C. Species numbers are grouped by hundreds,
    // while each family uses a dense row in the model pointer table.
    static std::optional<unsigned> row(unsigned kind, unsigned species) {
        if (!species) return {};
        if (kind == 2) {
            const unsigned base = species < 101 ? 1 : species < 201 ? 79 : species < 301 ? 157 : 232;
            if (species - base < 69) return species - base;
        }
        if (kind == 3) {
            const unsigned index = species < 101 ? species-1 : 45 + species%100 + 3*(species/100-1);
            if (index < 67) return index;
        }
        return {};
    }

    uint32_t definition(unsigned kind, unsigned species) const {
        if (kind == 1) return 0x020EB55C;
        const auto index = row(kind, species);
        if (!index) return 0;
        const unsigned table = kind == 2 ? 0xE9DC8 : 0xE9CBC;
        return overlay.word(table - 0x957E0 + 4 * *index);
    }

    // 0209B5B4. Kind 1 uses a single model. Other units select a
    // 200-byte model record through one of the two species tables.
    Bytes unitModel(unsigned kind, unsigned species) const {
        if (kind == 1) return main.slice(0x813C0, 200);
        const auto index = row(kind, species);
        if (!index) return {};
        const unsigned table = kind == 2 ? 0x837F4 : 0x836E8;
        const auto address = main.word(table + 4 * *index);
        if (address < 0x02000000) return {};
        return main.slice(address - 0x02000000, 200);
    }

    // 020A0AB0. Actor models have two banks of four tracks, followed
    // by eight rows of clip indices for the action bank.
    Bytes actorModel(unsigned model) const {
        if (model >= 178) return {};
        return overlay.slice(0xFDD30 - 0x957E0 + model*84, 84);
    }

    std::optional<uint16_t> clipLength(Bytes model, bool actor, unsigned animation, unsigned track) const {
        if (track >= 4) return {};
        const size_t table = actor ? 20 : 24;
        if (animation >= (actor ? 8u : 22u) || !model.contains(table + animation*8, 8)) return {};
        const auto file = model.half((actor ? 12 : 16) + 2*track);
        const auto clip = model.half(table + animation*8 + 2*track);
        if (!file) return {};
        // 02019BC0 binds the first clip for a negative selection.
        // A nonnegative out-of-range index leaves the old binding alone.
        return ClipBank{archive().entry(file)}.length(int16_t(clip) < 0 ? 0 : clip);
    }
};

// A model record stays bound across action changes. Only the selected
// clips change when the action script starts another animation.
class BattleModels {
    std::array<Bytes, 6> units{};
    std::array<Bytes, Scene::actorCount> actors{};

    static void bind(Bytes record, unsigned offset, Animation& animation) {
        for (auto& track : animation.tracks) {
            track.present = record.half(offset) != 0;
            offset += 2;
        }
    }

public:
    BattleResources resources{};

    void bindUnit(unsigned index, const Unit& unit, Animation& animation) {
        units[index] = resources.unitModel(unit.kind, unit.species);
        bind(units[index], 16, animation);
    }

    void bindActor(unsigned index, unsigned model, const Actor&, Animation& animation) {
        actors[index] = resources.actorModel(model);
        bind(actors[index], 12, animation);
    }

    void bindClip(bool actor, unsigned index, unsigned animation, unsigned channel, Animation::Track& track) {
        const auto model = actor ? actors[index] : units[index];
        if (auto length = resources.clipLength(model, actor, animation, channel)) track.start(*length);
    }
};

} // namespace spectrobes::battle
