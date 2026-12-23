#pragma once

// Skeleton poses and joint animation clips, from the DS 3D library linked
// into the main program. Only the bytes of the model or clip are needed, so
// a renderer can pose any skeleton in the game without the original code.

#include "../core/geometry.hpp"
#include "../core/resources.hpp"
#include <array>
#include <cstring>

namespace spectrobes {

// A 3x3 rotation in 20.12 fixed point, stored by rows.
using Rotation = std::array<int32_t, 9>;

// One joint relative to its parent. A flag marks a part that the file left
// out because it has no effect, and the matching values keep their defaults.
struct JointPose {
    bool unitScale = true, unitRotation = true, zeroTranslation = true;
    Rotation rotation{4096, 0, 0, 0, 4096, 0, 0, 0, 4096};
    Vector3 translation{};
    Vector3 scale{4096, 4096, 4096}, inverseScale{4096, 4096, 4096};
};

// The library's name table. Names are padded to 16 bytes and entries have a
// fixed size that depends on what the table describes.
struct NameTable {
    Bytes block;  // starts at the table
    unsigned count() const { return block.size > 8 ? block.data[1] : 0; }
    size_t entries() const { return block.half(6); }
    size_t offset(unsigned i) const { return entries() + 4 + size_t(i) * block.half(entries()); }
    uint32_t value(unsigned i) const { return block.word(offset(i)); }

    const char* name(unsigned i) const {
        const size_t at = entries() + block.half(entries() + 2) + 16 * i;
        return i < count() && block.contains(at, 16) ? reinterpret_cast<const char*>(block.data + at)
                                                     : nullptr;
    }
    // 0202F518. The original walks a bit tree for 16 names or more, which
    // finds the same entry.
    std::optional<unsigned> find(const char* wanted) const {
        for (unsigned i = 0; i < count(); ++i)
            if (const char* entry = name(i); entry && !std::strncmp(entry, wanted, 16)) return i;
        return {};
    }
};

// Which keys of a curve a frame falls between. Long curves keep only every
// second or fourth frame. Their last few frames follow one by one.
struct ClipKeys {
    unsigned first = 0, second = 0;
    // blend: first + (second-first)*weight, as a 12-bit fraction
    // half: the mean of both. quarter: three parts of the first.
    enum Mode { single, blend, half, quarter } mode = single;
    int weight = 0;
    unsigned shift = 0;

    // The top bits of a track select the spacing, as a power of two.
    static constexpr unsigned spacing(uint32_t track) {
        return track >> 30 ? (track & 0x40000000 ? 1 : 2) : 0;
    }

    static constexpr ClipKeys exact(unsigned frame, unsigned shift, unsigned last) {
        const unsigned rest = frame & ((1u << shift) - 1), index = frame >> shift;
        if (!rest) return {index};
        if (frame > last) return {shift == 1 ? (last >> 1) + 1 : rest + (last >> 2)};
        if (shift == 1 || rest == 2) return {index, index + 1, half};
        if (rest == 1) return {index, index + 1, quarter};
        return {index + 1, index, quarter};
    }
};

namespace joint_detail {

// The four cells that share neither the row nor the column of the pivot, in
// reading order. This replaces the table at 0206F394.
constexpr std::array<unsigned, 4> aroundPivot(unsigned pivot) {
    const unsigned row = pivot / 3, column = pivot % 3;
    const unsigned top = row == 0 ? 3 : 0, bottom = row == 2 ? 3 : 6;
    const unsigned left = column == 0 ? 1 : 0, right = column == 2 ? 1 : 2;
    return {top + left, top + right, bottom + left, bottom + right};
}

// A turn about one axis needs a single unit cell and the two values of a
// 2x2 rotation, whose signs depend on the axis.
inline Rotation pivotRotation(unsigned pivot, bool negative, bool flipB, bool flipA, int a, int b) {
    Rotation m{};
    if (pivot >= 9) return m;
    const auto cell = aroundPivot(pivot);
    m[pivot] = negative ? -4096 : 4096;
    m[cell[0]] = a;
    m[cell[1]] = b;
    m[cell[2]] = flipB ? -b : b;
    m[cell[3]] = flipA ? -a : a;
    return m;
}

inline Vector3 row(const Rotation& m, unsigned r) { return {m[3*r], m[3*r + 1], m[3*r + 2]}; }
inline void setRow(Rotation& m, unsigned r, Vector3 v) {
    m[3*r] = v.x;
    m[3*r + 1] = v.y;
    m[3*r + 2] = v.z;
}

// Two rows determine the third. Unlike vectorCross this truncates.
inline void completeRotation(Rotation& m) {
    auto minor = [&](int a, int b, int c, int d) {
        return int32_t(uint32_t(m[a]) * uint32_t(m[b]) - uint32_t(m[c]) * uint32_t(m[d])) >> 12;
    };
    setRow(m, 2, {minor(1, 5, 2, 4), minor(2, 3, 0, 5), minor(0, 4, 1, 3)});
}

}  // namespace joint_detail

// The resting skeleton of a model file.
struct Skeleton {
    NameTable joints;

    // Model files hold one block of models, found like clips are. A model
    // keeps its joint table at +64.
    static std::optional<Skeleton> open(Bytes file, unsigned model = 0) {
        const auto block = ClipBank{file}.block();
        const NameTable models{block.slice(8, block.size > 8 ? block.size - 8 : 0)};
        if (model >= models.count()) return {};
        const size_t start = models.value(model) + size_t(64);
        if (!block.contains(start, 12)) return {};
        return Skeleton{{block.slice(start, block.size - start)}};
    }

    // 02030CB4, 02030E7C and 02030E14.
    std::optional<JointPose> pose(unsigned joint) const {
        if (joint >= joints.count()) return {};
        const auto& b = joints.block;
        size_t at = joints.value(joint);
        if (!b.contains(at, 4)) return {};
        const unsigned flags = b.half(at);
        auto signedHalf = [&](size_t offset) { return int(int16_t(b.half(offset))); };
        auto vector = [&](size_t offset) {
            return Vector3{int32_t(b.word(offset)), int32_t(b.word(offset + 4)), int32_t(b.word(offset + 8))};
        };
        const int first = signedHalf(at + 2);  // the top left cell of a full rotation
        at += 4;
        const size_t size = (flags & 1 ? 0 : 12) + (flags & 2 ? 0 : flags & 8 ? 4 : 16) + (flags & 4 ? 0 : 24);
        if (!b.contains(at, size)) return {};

        JointPose pose;
        pose.zeroTranslation = flags & 1;
        pose.unitRotation = flags & 2;
        pose.unitScale = flags & 4;
        if (!pose.zeroTranslation) {
            pose.translation = vector(at);
            at += 12;
        }
        if (!pose.unitRotation && (flags & 8)) {
            pose.rotation = joint_detail::pivotRotation(flags >> 4 & 15, flags & 256, flags & 512,
                                                        flags & 1024, signedHalf(at), signedHalf(at + 2));
            at += 4;
        } else if (!pose.unitRotation) {
            pose.rotation[0] = first;
            for (unsigned i = 0; i < 8; ++i) pose.rotation[i + 1] = signedHalf(at + 2 * i);
            at += 16;
        }
        if (!pose.unitScale) {
            pose.scale = vector(at);
            pose.inverseScale = vector(at + 12);
        }
        return pose;
    }
};

// One clip of a joint animation file. Time is in frames, 20.12 fixed point.
class JointClip {
    Bytes clip;

    enum Flags {
        still = 1,  // the joint does not move at all
        noTranslation = 2, baseTranslation = 4, fixedX = 8,
        noRotation = 64, baseRotation = 128, fixedRotation = 256,
        noScale = 512, baseScale = 1024, fixedScaleX = 2048,
    };

    using Keys = ClipKeys;

    static Keys locate(const JointClip& clip, uint32_t track, int time, bool smooth) {
        const unsigned frame = unsigned(time >> 12), last = track >> 16 & 0x1FFF;
        const unsigned shift = Keys::spacing(track);
        if (!smooth) return Keys::exact(frame, shift, last);  // 0202FDD4, 02030394 and 02030740
        // 0202FA88, 020301DC and 020305C4, between two frames.
        const unsigned tail = (frame & ((1u << shift) - 1)) + (frame >> shift);
        if (frame == clip.frames() - 1) {
            // The clip ends here. Some loop by blending into frame zero.
            if (!(clip.clip.word(8) & 2)) return {tail};
            return {tail, 0, Keys::blend, time & 4095, 0};
        }
        if (frame >= last || !shift) {
            const unsigned index = shift == 1 ? last >> 1 : tail;
            return {index, index + 1, Keys::blend, time & 4095, 0};
        }
        const unsigned index = frame >> shift;
        return {index, index + 1, Keys::blend, time & int((4096u << shift) - 1), shift};
    }

    static int32_t blend(int32_t a, int32_t b, const Keys& k) {
        const auto unit = uint32_t(a) << k.shift;
        return int32_t(unit + uint32_t(int32_t(uint32_t(k.weight) * uint32_t(b - a)) >> 12));
    }

    // Reads one key. Curves use 16 or 32 bits per value, in pairs for scale.
    int32_t key(uint32_t track, uint32_t offset, unsigned index, unsigned part, unsigned parts) const {
        const size_t i = size_t(index) * parts + part;
        return track & 0x20000000 ? int16_t(clip.half(offset + 2 * i)) : int32_t(clip.word(offset + 4 * i));
    }

    int32_t curve(size_t at, int time, bool smooth, unsigned part = 0, unsigned parts = 1) const {
        const auto track = clip.word(at), offset = clip.word(at + 4);
        const auto k = locate(*this, track, time, smooth);
        const int32_t a = key(track, offset, k.first, part, parts);
        if (k.mode == Keys::single) return a;
        const int32_t b = key(track, offset, k.second, part, parts);
        switch (k.mode) {
            case Keys::blend: return blend(a, b, k) >> k.shift;
            case Keys::quarter: return int32_t((int64_t(a) * 3 + b) >> 2);
            default:
                // A wide single curve halves both keys before adding them.
                if (parts == 1 && !(track & 0x20000000)) return (a >> 1) + (b >> 1);
                return int32_t(uint32_t(a) + uint32_t(b)) >> 1;
        }
    }

    // 0202F8E8. Bit 15 selects the pivot table. Otherwise five halfwords
    // hold two rows: 13 bits for each of five cells, and the sixth cell in
    // the spare low bits. Returns whether the third row is still missing.
    bool rotationKey(unsigned index, Rotation& m) const {
        auto table = [&](unsigned pointer, unsigned halves, unsigned i) {
            return int(int16_t(clip.half(clip.word(pointer) + 2 * (size_t(index & 0x7FFF) * halves + i))));
        };
        if (index & 0x8000) {
            const int flags = table(12, 3, 0);
            m = joint_detail::pivotRotation(flags & 15, flags & 16, flags & 32, flags & 64,
                                            table(12, 3, 1), table(12, 3, 2));
            return false;
        }
        int cells[5];
        for (unsigned i = 0; i < 5; ++i) cells[i] = table(16, 5, i);
        uint32_t spare = cells[4] & 7;
        for (unsigned i = 0; i < 4; ++i) spare = spare << 3 | (cells[i] & 7);
        m = {cells[0] >> 3, cells[1] >> 3, cells[2] >> 3, cells[3] >> 3, cells[4] >> 3,
             int32_t(spare << 19) >> 19, 0, 0, 0};
        return true;
    }

    Rotation rotation(size_t at, int time, bool smooth) const {
        const auto k = locate(*this, clip.word(at), time, smooth);
        auto load = [&](unsigned index, Rotation& m) {
            return rotationKey(clip.half(clip.word(at + 4) + 2 * index), m);
        };
        Rotation a{}, b{};
        bool partial = load(k.first, a);
        if (k.mode != Keys::single) {
            // Mixed rows are longer or shorter than one until normalized, so
            // the sums are never divided.
            partial |= load(k.second, b);
            for (unsigned i = 0; i < 9; ++i)
                a[i] = k.mode == Keys::blend ? blend(a[i], b[i], k)
                     : k.mode == Keys::half  ? a[i] + b[i] : a[i] * 3 + b[i];
            for (unsigned r = 0; r < (partial ? 2u : 3u); ++r)
                joint_detail::setRow(a, r, normalizedVector(joint_detail::row(a, r)));
        }
        if (partial) joint_detail::completeRotation(a);
        return a;
    }

public:
    static std::optional<JointClip> open(Bytes file, unsigned index = 0) {
        const auto block = ClipBank{file}.block();
        const NameTable names{block.slice(8, block.size > 8 ? block.size - 8 : 0)};
        if (index >= names.count()) return {};
        const size_t start = names.value(index);
        // 'J', 0, "AC" marks a joint clip. Texture and material clips share
        // the container.
        if (!block.contains(start, 20) || block.word(start) != 0x4341004A) return {};
        JointClip result;
        result.clip = block.slice(start, block.size - start);
        if (!result.frames() || !result.clip.contains(20, 2 * result.tracks())) return {};
        return result;
    }

    unsigned frames() const { return clip.half(4); }
    unsigned tracks() const { return clip.half(6); }
    unsigned joint(unsigned track) const { return clip.word(clip.half(20 + 2 * track)) >> 24; }
    uint32_t flags(unsigned track) const { return clip.word(clip.half(20 + 2 * track)) & 0xFFFFFF; }

    // 02030F2C maps joints to tracks. The last track for a joint wins.
    std::optional<unsigned> trackFor(unsigned wanted) const {
        for (unsigned i = tracks(); i--;)
            if (joint(i) == wanted) return i;
        return {};
    }

    // 02030EE4 and 020308CC. `base` is the resting pose of the joint. Clips
    // refer back to it for the parts that they do not animate.
    JointPose sample(unsigned track, int time, const JointPose& base = {}) const {
        JointPose pose;
        if (track >= tracks()) return pose;
        const int end = int(frames()) << 12;
        time = time >= end ? end - 1 : time < 0 ? 0 : time;
        const bool smooth = (time & 4095) && (clip.word(8) & 1);
        size_t at = clip.half(20 + 2 * track);
        const auto parts = clip.word(at);
        at += 4;
        if (parts & still) return pose;

        // Each part that moves has one curve per axis, or a constant.
        if (!(parts & (noTranslation | baseTranslation))) {
            pose.zeroTranslation = false;
            unsigned constant = fixedX;
            for (auto* axis : {&pose.translation.x, &pose.translation.y, &pose.translation.z}) {
                *axis = parts & constant ? int32_t(clip.word(at)) : curve(at, time, smooth);
                at += parts & constant ? 4 : 8;
                constant <<= 1;
            }
        } else if (!(parts & noTranslation)) {
            pose.zeroTranslation = base.zeroTranslation;
            pose.translation = base.translation;
        }

        if (!(parts & (noRotation | baseRotation))) {
            pose.unitRotation = false;
            if (parts & fixedRotation) {
                if (rotationKey(clip.word(at), pose.rotation)) joint_detail::completeRotation(pose.rotation);
                at += 4;
            } else {
                pose.rotation = rotation(at, time, smooth);
                at += 8;
            }
        } else if (!(parts & noRotation)) {
            pose.unitRotation = base.unitRotation;
            pose.rotation = base.rotation;
        }

        // Scale keeps its reciprocal next to it, animated the same way.
        if (!(parts & (noScale | baseScale))) {
            pose.unitScale = false;
            unsigned constant = fixedScaleX;
            const std::array<int32_t*, 2> axes[] = {{&pose.scale.x, &pose.inverseScale.x},
                                                    {&pose.scale.y, &pose.inverseScale.y},
                                                    {&pose.scale.z, &pose.inverseScale.z}};
            for (const auto& axis : axes) {
                for (unsigned i = 0; i < 2; ++i)
                    *axis[i] = parts & constant ? int32_t(clip.word(at + 4 * i))
                                                : curve(at, time, smooth, i, 2);
                at += 8;
                constant <<= 1;
            }
        } else if (!(parts & noScale)) {
            pose.unitScale = base.unitScale;
            pose.scale = base.scale;
            pose.inverseScale = base.inverseScale;
        }
        return pose;
    }
};

} // namespace spectrobes
