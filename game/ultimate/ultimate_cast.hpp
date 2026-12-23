#pragma once

// Model registration and cast assembly for the Ultimate scene in overlay 9.
// The engine owns model, texture and animation objects. The host performs
// those bindings, while this code decides which files to bind and where.

#include "../save/species.hpp"
#include "ultimate.hpp"

namespace spectrobes::ultimate {

// Context+0x294C holds 24 display records, 276 bytes each, that the frame
// scheduler sorts by priority. A record embeds a model object at +8 and a
// texture object at +0x104. Its translation is at +0x48.
struct DisplayRecord {
    uint32_t id = 0, priority = 0x7FFFFFFF;
    std::array<int32_t, 3> position{};
};
using DisplayRecords = std::array<DisplayRecord, 24>;

// 020977BC. Animation and texture binding look up a record by model ID.
inline std::optional<unsigned> findRecord(const DisplayRecords& records, uint32_t id) {
    for (unsigned i = 0; i < records.size(); ++i)
        if (records[i].id == id) return i;
    return {};
}

// 02098770. Each sequence lists 16-byte rows ending at ID -1: model ID,
// priority, resource and binding parameter. A resource with the high bit set
// shares the model of the earlier record with that ID. Rows past the 24th are
// ignored. A shared model without a matching record keeps its ID and
// priority but binds nothing.
template<class Host>
bool registerModels(Bytes overlay, unsigned sequence, DisplayRecords& records, Host& host) {
    if (sequence >= sequences) return false;
    for (auto& record : records) {
        record.id = 0;
        record.priority = 0x7FFFFFFF;
    }
    uint32_t row = overlay.word(0x02099C38 - base + 4*sequence) - base;
    for (unsigned slot = 0; slot < records.size(); ++slot, row += 16) {
        if (!overlay.contains(row, 4)) return false;
        const auto id = overlay.word(row);
        if (id == 0xFFFFFFFF) return true;
        if (!overlay.contains(row, 16)) return false;
        const auto resource = overlay.word(row + 8), parameter = overlay.word(row + 12);
        records[slot].id = id;
        records[slot].priority = overlay.word(row + 4);
        if (resource & 0x80000000) {
            if (auto source = findRecord(records, resource & 0x7FFFFFFF)) {
                host.shareModel(slot, *source, parameter);
                host.clearTexture(slot);
            }
            continue;
        }
        const auto model = host.unpack(resource);
        if (host.hasTextures(model)) host.bindTexturedModel(slot, model, parameter);
        else {
            host.bindModel(slot, model, parameter);
            host.clearTexture(slot);
        }
    }
    return true;
}

// 02095A2C. A preview stage replaces the combo side's lineup with a fixed
// leader and two Spectrobes, all wearing item 1. The stage chooses the two
// partner models that 020985F8 later loads.
inline bool previewStage(uint8_t* save, size_t size, Bytes overlay, unsigned stage) {
    constexpr unsigned team = 2448 + 888;  // comboSide 0 selects the second record
    if (stage >= 25 || !save || size < 0x10DE) return false;
    auto put = [&](size_t offset, uint16_t value) {
        save[offset] = uint8_t(value);
        save[offset + 1] = uint8_t(value >> 8);
    };
    const auto pair = overlay.slice(0x0209962C - base + 8*stage, 8);
    const auto partners = overlay.slice(0x020994D0 - base, 8);
    const auto members = overlay.slice(0x02099550 - base, 18);
    if (!pair.data || !partners.data || !members.data) return false;
    const unsigned second = pair.word(0) == 320 ? 4 : 0;
    put(0x10BC, pair.half(4));
    put(0x10BE, pair.half(6));
    put(0x10C0, partners.half(second));
    put(0x10C2, partners.half(second + 2));
    put(0x10DC, 0);
    for (unsigned i = 0; i < 3; ++i) {
        const auto member = team + 112*i;
        put(member + 48, 1);
        put(member + 44, members.half(6*i));
        put(member + 46, members.half(6*i + 2));
        save[member + 0x43] = members.data[6*i + 4];
        save[member + 0x42] = members.data[6*i + 5];
        std::fill_n(save + member + 0x3C, 6, 1);
    }
    put(team + 818, 1);
    return true;
}

// The combo side indexes the team records in reverse.
inline size_t comboTeam(Bytes save) {
    return 2448 + 888 * ((save.half(0x10DC) ^ 1) & 1);
}

// 020984D0. The first leader in the combo side's three active slots
// supplies six equipment records. Empty slots leave the previous entry.
template<class Host>
void loadEquipment(Bytes save, Bytes items, std::array<Bytes, 6>& equipment, Host& host) {
    const auto team = comboTeam(save);
    for (unsigned i = 0; i < 3; ++i) {
        const auto member = save.slice(team + 112*i, 112);
        if (member.half(44) != 1) continue;
        for (unsigned slot = 0; slot < 6; ++slot) {
            const unsigned id = member.data[0x3C + slot];
            if (!id) continue;
            equipment[slot] = items.slice(80*(id-1), 80);
            host.loadItem(slot, id);
        }
        return;
    }
}

// A 52-byte row at context+0x6D0C. Each active team member contributes a
// body and, optionally, an attachment: the leader's weapon or a Spectrobe's
// add-on model. IDs 25-27 and 28-30 match the paired models in ModelStream.
struct CastEntry {
    uint32_t model = 0, texture = 0;
    std::array<uint32_t, 4> animations{};
    std::array<int32_t, 4> clips{};
    uint32_t id = 0;
    int32_t x = 0, z = 0;
};

// 02098064 clears eight rows. Three members produce at most six, so a
// row without a model or ID always ends the list.
struct Cast {
    std::array<CastEntry, 8> entries{};

    // 02098064. The leader's appearance depends on equipment. Item bits
    // 18-19 index three-entry tables in the resident image, so value 3
    // reads the next table. Spectrobes choose a texture with member byte
    // 0x42 and an add-on with byte 0x43. An unknown kind or weapon variant
    // ends assembly. Rows already written stay in place.
    static std::optional<Cast> assemble(Bytes save, Bytes main, Bytes overlay,
                                        const std::array<Bytes, 6>& equipment) {
        Cast cast;
        unsigned count = 0;
        const auto team = comboTeam(save);
        const auto variant = save.half(team + 818);
        auto record = [&](uint32_t address) {
            return address >= 0x02000000 && address - 0x02000000 < main.size
                ? main.slice(address - 0x02000000, main.size - (address - 0x02000000)) : Bytes{};
        };
        auto style = [&](unsigned slot) -> std::optional<unsigned> {
            if (!equipment[slot].contains(76, 4)) return {};
            return equipment[slot].word(76) >> 18 & 3;
        };
        for (unsigned i = 0; i < 3; ++i) {
            const auto member = save.slice(team + 112*i, 112);
            if (!member.data) return {};
            if (!member.half(48)) continue;
            const auto kind = member.half(44);
            // Animation channels copy only where the gate record lists a file.
            auto add = [&](uint32_t model, uint32_t texture, Bytes gate, Bytes source, bool attachment) {
                auto& entry = cast.entries[count++];
                entry.model = model;
                entry.texture = texture;
                for (unsigned j = 0; j < 4; ++j) {
                    if (!gate.half(16 + 2*j)) continue;
                    entry.animations[j] = source.half(16 + 2*j);
                    entry.clips[j] = int16_t(source.half(48 + 2*j));
                }
                entry.id = overlay.word((attachment ? 0x02099514 : 0x020994F0) - base + 4*i);
                entry.x = int32_t(overlay.word(0x020994E4 - base + 4*i));
                entry.z = int32_t(overlay.word(0x020994FC - base + 4*i));
            };
            if (kind == 1) {
                const auto leader = main.slice(0x813C0, 200);
                const auto body = style(5);
                if (!leader.data || !body) return {};
                add(leader.half(0), main.half(0x775D8 + 2 * *body), leader, leader, false);
                if (variant > 3) return cast;
                constexpr uint32_t weapons[] = {0x77600, 0x775F4, 0x7760C, 0x77618};
                const auto grip = style(variant);
                if (!grip) return {};
                const auto weapon = record(main.word(weapons[variant] + 4 * *grip));
                if (!weapon.data) return {};
                const auto texture = variant == 3 ? main.half(0x775E0 + 2 * *body) : weapon.half(2);
                add(weapon.half(0), texture, leader, weapon, true);
                continue;
            }
            if (kind != 2 && kind != 3) return cast;
            const auto index = speciesRow(kind, member.half(46));
            if (!index) return {};
            const auto species = record(main.word((kind == 2 ? 0x837F4 : 0x836E8) + 4 * *index));
            if (!species.data) return {};
            const unsigned color = member.data[0x42], form = member.data[0x43];
            add(species.half(0), species.half(2 + 2*color), species, species, false);
            if (const auto address = species.word(0x98 + 16*form)) {
                const auto extra = record(address);
                if (!extra.data) return {};
                add(extra.half(0), extra.half(2 + 2*color), extra, extra, true);
            }
        }
        return cast;
    }

    // 02097E6C. Rows fill vacant records in order at priority 5. The first
    // row without a model ends placement.
    template<class Host>
    void place(DisplayRecords& records, Host& host) const {
        unsigned slot = 0;
        for (const auto& entry : entries) {
            while (slot < records.size() && records[slot].id) ++slot;
            if (slot == records.size() || !entry.model) return;
            auto& record = records[slot];
            record.id = entry.id;
            record.priority = 5;
            host.bindModel(slot, host.unpack(entry.model), 0);
            host.bindTexture(slot, host.unpack(entry.texture));
            record.position[0] = entry.x;
            record.position[2] = entry.z;
            ++slot;
        }
    }

    // 02097C38. Each listed animation is bound to a track of the
    // matching model stream slot and set to loop. File channel 2 drives
    // track 3 and channel 3 drives track 2. A model without a record is
    // skipped, though a newly claimed stream slot keeps its ID.
    template<class Host>
    bool animate(ModelStream& stream, const DisplayRecords& records, Host& host) const {
        constexpr unsigned tracks[] = {0, 1, 3, 2};
        for (const auto& entry : entries) {
            if (!entry.id) return true;
            for (unsigned j = 0; j < 4; ++j) {
                if (!entry.animations[j]) continue;
                auto* model = stream.claim(entry.id);
                if (!model) return false;
                const auto slot = findRecord(records, entry.id);
                if (!slot) continue;
                auto& track = model->tracks[tracks[j]];
                track.ready = 1;
                track.length = host.attachAnimation(*slot, tracks[j], entry.animations[j], entry.clips[j]);
                track.flags = 0;
                track.mode |= 2;
                track.callback = 0;
            }
        }
        return true;
    }
};

// 020985F8. Partner sequences add the two combo models from the save at
// priorities 8 and 9. The first is lowered by 3.75 units.
template<class Host>
void placePartners(Bytes save, DisplayRecords& records, Host& host) {
    struct Partner { uint16_t model, texture; uint32_t id, priority; int32_t height; };
    const Partner partners[] = {
        {save.half(0x10BC), save.half(0x10BE), 0x10000, 8, -15360},
        {save.half(0x10C0), save.half(0x10C2), 0x20000, 9, 0},
    };
    unsigned slot = 0;
    for (const auto& partner : partners) {
        while (slot < records.size() && records[slot].id) ++slot;
        if (slot == records.size()) return;
        auto& record = records[slot];
        record.id = partner.id;
        record.priority = partner.priority;
        host.bindModel(slot, host.load(partner.model), 0);
        host.bindTexture(slot, host.load(partner.texture));
        record.position[1] = partner.height;
        ++slot;
    }
}

// 02095BDC. Registration comes first, then 02097840 primes the model
// stream (ModelStream::prime), then partner sequences add the combo pair
// and the combo side's team. Equipment sequences use only the table.
template<class Host>
bool prepareModels(Bytes overlay, Bytes main, Bytes save, const std::array<Bytes, 6>& equipment,
                   unsigned sequence, DisplayRecords& records, ModelStream& stream, Host& host) {
    if (!registerModels(overlay, sequence, records, host) || !stream.prime(host)) return false;
    if (sequence < 7) return true;
    placePartners(save, records, host);
    auto cast = Cast::assemble(save, main, overlay, equipment);
    if (!cast) return false;
    cast->place(records, host);
    return cast->animate(stream, records, host);
}

} // namespace spectrobes::ultimate
