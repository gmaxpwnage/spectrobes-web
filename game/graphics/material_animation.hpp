#pragma once

// Material, texture and visibility clips from the DS 3D library. They use
// the same container as joint clips but name the materials they change.

#include "joint_animation.hpp"

namespace spectrobes {

// The shared part of every clip type.
struct ClipBlock {
    Bytes clip;

    // The four tags are stored as a type byte, zero, then two letters.
    static std::optional<ClipBlock> open(Bytes file, uint32_t tag, unsigned index) {
        const auto block = ClipBank{file}.block();
        const NameTable names{block.slice(8, block.size > 8 ? block.size - 8 : 0)};
        if (index >= names.count()) return {};
        const size_t start = names.value(index);
        if (!block.contains(start, 16) || block.word(start) != tag) return {};
        return ClipBlock{block.slice(start, block.size - start)};
    }
    unsigned frames() const { return clip.half(4); }

protected:
    NameTable table(size_t at) const { return {clip.slice(at, clip.size - at)}; }

    // Material clips skip keys like joint clips do, but always on an exact
    // frame. `last` is the final frame covered by the shortened part.
    static ClipKeys keys(uint32_t track, int time, unsigned last) {
        return ClipKeys::exact(unsigned(time >> 12), ClipKeys::spacing(track), last);
    }
    static constexpr uint32_t constant = 0x20000000;
};

struct MaterialColors {
    uint16_t diffuse = 0, ambient = 0, specular = 0, emission = 0;
    uint8_t alpha = 0;
};

struct MaterialClip : ClipBlock {
    static std::optional<MaterialClip> open(Bytes file, unsigned index = 0) {
        const auto block = ClipBlock::open(file, 0x4D41004D, index);  // "M" "AM"
        if (!block) return {};
        return MaterialClip{*block};
    }
    NameTable materials() const { return table(8); }

    // 02030FC0. Each material has five tracks in a row.
    std::optional<MaterialColors> sample(unsigned material, int time) const {
        const auto names = materials();
        const size_t at = 8 + names.entries() + 4 + size_t(material) * 20;
        if (material >= names.count() || !clip.contains(at, 20)) return {};
        return MaterialColors{color(clip.word(at), time), color(clip.word(at + 4), time),
                              color(clip.word(at + 8), time), color(clip.word(at + 12), time),
                              alpha(clip.word(at + 16), time)};
    }

private:
    // 02031238. Green is mixed apart from red and blue, so no channel can
    // carry into the next one.
    uint16_t color(uint32_t track, int time) const {
        if (track & constant) return uint16_t(track);
        const auto k = keys(track, time, track >> 16 & 0x1FFF);
        const unsigned a = clip.half((track & 0xFFFF) + 2 * k.first);
        if (k.mode == ClipKeys::single) return uint16_t(a);
        const unsigned b = clip.half((track & 0xFFFF) + 2 * k.second);
        const unsigned redBlue = 0x7C1F, green = 0x3E0;
        auto mix = [&](unsigned mask) {
            const unsigned x = a & mask, y = b & mask;
            return (k.mode == ClipKeys::half ? (x + y) >> 1 : (3 * x + y) >> 2) & mask;
        };
        return uint16_t(mix(redBlue) | mix(green));
    }

    // 02031144, polygon opacity from 0 to 31.
    uint8_t alpha(uint32_t track, int time) const {
        if (track & constant) return uint8_t(track & 31);
        const auto k = keys(track, time, track >> 16 & 0x1FFF);
        auto key = [&](unsigned i) {
            const uint32_t at = (track & 0xFFFF) + i;  // A time below zero takes bytes from before the track, as the original does.
            return clip.contains(at, 1) ? unsigned(clip.data[at]) : 0;
        };
        const unsigned a = key(k.first);
        if (k.mode == ClipKeys::single) return uint8_t(a);
        const unsigned b = key(k.second);
        return uint8_t((k.mode == ClipKeys::half ? (a + b) >> 1 : (3 * a + b) >> 2) & 31);
    }
};

struct TextureTransform {
    int scaleS = 4096, scaleT = 4096;
    int sine = 0, cosine = 4096;
    int moveS = 0, moveT = 0;
    bool unitScale() const { return scaleS == 4096 && scaleT == 4096; }
    bool unitRotation() const { return sine == 0 && cosine == 4096; }
    bool zeroMove() const { return !moveS && !moveT; }
};

struct TextureClip : ClipBlock {
    static std::optional<TextureClip> open(Bytes file, unsigned index = 0) {
        const auto block = ClipBlock::open(file, 0x5441004D, index);  // "M" "AT"
        if (!block) return {};
        return TextureClip{*block};
    }
    NameTable materials() const { return table(8); }

    // 020314EC. Five tracks of two words each: both scales, rotation, both
    // movements. The second word is an offset, or the value of a constant.
    std::optional<TextureTransform> sample(unsigned material, int time) const {
        const auto names = materials();
        const size_t at = 8 + names.entries() + 4 + size_t(material) * 40;
        if (material >= names.count() || !clip.contains(at, 40)) return {};
        TextureTransform t;
        t.scaleS = value(at, time);
        t.scaleT = value(at + 8, time);
        rotation(at + 16, time, t);
        t.moveS = value(at + 24, time);
        t.moveT = value(at + 32, time);
        return t;
    }

private:
    static int mix(int a, int b, const ClipKeys& k) {
        return k.mode == ClipKeys::single ? a : k.mode == ClipKeys::half ? (a + b) >> 1 : (3 * a + b) >> 2;
    }

    // 020316F8
    int value(size_t at, int time) const {
        const auto track = clip.word(at), offset = clip.word(at + 4);
        if (track & constant) return int32_t(offset);
        const auto k = keys(track, time, track & 0xFFFF);
        auto key = [&](unsigned i) {
            return track & 0x10000000 ? int(int16_t(clip.half(offset + size_t(2) * i)))
                                      : int32_t(clip.word(offset + size_t(4) * i));
        };
        return mix(key(k.first), k.mode == ClipKeys::single ? 0 : key(k.second), k);
    }

    // 020315EC. Sine and cosine are separate halves of one word. The mixed
    // pair is not normalized, so fast turns shrink slightly between keys.
    void rotation(size_t at, int time, TextureTransform& t) const {
        const auto track = clip.word(at), offset = clip.word(at + 4);
        if (track & constant) {
            t.sine = int16_t(offset);
            t.cosine = int16_t(offset >> 16);
            return;
        }
        const auto k = keys(track, time, track & 0xFFFF);
        auto key = [&](unsigned i, unsigned half) {
            return int(int16_t(clip.half(offset + size_t(4) * i + 2 * half)));
        };
        t.sine = mix(key(k.first, 0), key(k.second, 0), k);
        t.cosine = mix(key(k.first, 1), key(k.second, 1), k);
    }
};

// Swaps whole textures, for blinking eyes and the like.
struct PatternClip : ClipBlock {
    struct Key {
        const char* texture = nullptr;
        const char* palette = nullptr;  // absent for textures without one
    };
    static std::optional<PatternClip> open(Bytes file, unsigned index = 0) {
        const auto block = ClipBlock::open(file, 0x5450004D, index);  // "M" "PT"
        if (!block) return {};
        return PatternClip{*block};
    }
    NameTable materials() const { return table(12); }

    // 020317F4 and 0202F810. The original guesses a key from the average
    // spacing and walks from there. It always ends on the last key that has
    // started, or on the first key before any has.
    std::optional<Key> sample(unsigned material, int time) const {
        const auto names = materials();
        const size_t at = 12 + names.entries() + 4 + size_t(material) * 8;
        if (material >= names.count() || !clip.contains(at, 8)) return {};
        const unsigned count = clip.half(at), frame = uint16_t(time >> 12);
        size_t key = clip.half(at + 6);
        for (unsigned i = 1; i < count && clip.half(key + 4) <= frame; ++i) key += 4;
        if (!clip.contains(key, 4)) return {};
        const unsigned palette = clip.data[key + 3];
        return Key{name(8, clip.data[key + 2]), palette == 255 ? nullptr : name(10, palette)};
    }

private:
    // Texture and palette names are plain lists of 16 bytes each.
    const char* name(size_t list, unsigned i) const {
        const size_t at = clip.half(list) + size_t(16) * i;
        return clip.contains(at, 16) ? reinterpret_cast<const char*>(clip.data + at) : nullptr;
    }
};

struct VisibilityClip : ClipBlock {
    static std::optional<VisibilityClip> open(Bytes file, unsigned index = 0) {
        const auto block = ClipBlock::open(file, 0x56410056, index);  // "V" "AV"
        if (!block) return {};
        return VisibilityClip{*block};
    }
    unsigned joints() const { return clip.half(6); }

    // 02031A78. One bit per joint, frame after frame.
    bool visible(unsigned joint, int time) const {
        const size_t bit = size_t(time >> 12) * joints() + joint;
        return clip.word(12 + bit / 32 * 4) >> (bit % 32) & 1;
    }
};

} // namespace spectrobes
