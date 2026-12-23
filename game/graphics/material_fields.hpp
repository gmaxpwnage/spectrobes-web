#pragma once

#include "joint_animation.hpp"

namespace spectrobes {

// Resident ARM9 0202EEBC through 0202F4C4. This writes the same backing
// storage that Model::material reads, before scene and animation overrides.
class MaterialFields {
    uint8_t* data;
    Bytes model;

    std::optional<size_t> record(unsigned i) const {
        if (i >= count()) return {};
        const size_t base = model.word(8);
        if (!model.contains(base, 12)) return {};
        const NameTable table{model.slice(base + 4, model.size - base - 4)};
        if (i >= table.count() || !table.block.contains(table.entries(), 4) ||
            !table.block.contains(table.offset(i), 4)) return {};
        const size_t relative = table.value(i);
        if (relative > model.size - base || !model.contains(base + relative, 32)) return {};
        return base + relative;
    }
    void store(size_t at, uint32_t value, unsigned bytes) {
        for (unsigned j = 0; j < bytes; ++j) data[at + j] = uint8_t(value >> (8 * j));
    }

public:
    MaterialFields(uint8_t* start, size_t size) : data(start), model{start, size} {}
    unsigned count() const { return model.contains(24, 1) ? data[24] : 0; }

    // The five polygon flags are returned as masks. The other fields
    // are shifted down. Colors exclude the high control bit of each half.
    enum class Field {
        translucentDepth, farClip, oneDot, equalDepth, fog,
        alpha, polygonId, culling, mode, lights, emission, specular, ambient, diffuse
    };
    std::optional<uint32_t> get(unsigned i, Field field) const {
        const auto at = record(i);
        if (!at) return {};
        const auto polygon = model.word(*at + 12);
        switch (field) {
        case Field::translucentDepth: return polygon & 0x800;
        case Field::farClip: return polygon & 0x1000;
        case Field::oneDot: return polygon & 0x2000;
        case Field::equalDepth: return polygon & 0x4000;
        case Field::fog: return polygon & 0x8000;
        case Field::alpha: return polygon >> 16 & 31;
        case Field::polygonId: return polygon >> 24 & 63;
        case Field::culling: return polygon >> 6 & 3;
        case Field::mode: return polygon >> 4 & 3;
        case Field::lights: return polygon & 15;
        case Field::emission: return model.half(*at + 10) & 0x7FFF;
        case Field::specular: return model.half(*at + 8) & 0x7FFF;
        case Field::ambient: return model.half(*at + 6) & 0x7FFF;
        case Field::diffuse: return model.half(*at + 4) & 0x7FFF;
        }
        return {};
    }

    // The original clears the field, then ORs the full shifted input.
    // Out-of-range values can therefore set neighboring bits.
    bool set(unsigned i, Field field, uint32_t value) {
        const auto at = record(i);
        if (!at) return false;
        const size_t p = *at + 12;
        const auto polygon = model.word(p);
        switch (field) {
        case Field::fog: store(p, value ? polygon | 0x8000u : polygon & ~0x8000u, 4); break;
        case Field::alpha: store(p, (polygon & ~0x1F0000u) | (value << 16), 4); break;
        case Field::polygonId: store(p, (polygon & ~0x3F000000u) | (value << 24), 4); break;
        case Field::diffuse: store(*at + 4, (model.word(*at + 4) & ~0x7FFFu) | value, 4); break;
        default: return false;
        }
        return true;
    }
    bool setAll(Field field, uint32_t value) {
        for (unsigned i = 0; i < count(); ++i)
            if (!set(i, field, value)) return false;
        return true;
    }
    // 0202F3E8 changes polygon masks, 0202F458 changes material flags.
    enum class Mask { polygon, flags };
    bool changeMask(Mask mask, bool enable, uint32_t bits) {
        const bool flags = mask == Mask::flags;
        for (unsigned i = 0; i < count(); ++i) {
            const auto at = record(i);
            if (!at) return false;
            const size_t p = *at + (flags ? 30 : 16);
            const uint32_t old = flags ? model.half(p) : model.word(p);
            store(p, enable ? old | bits : old & ~bits, flags ? 2 : 4);
        }
        return true;
    }
};
} // namespace spectrobes
