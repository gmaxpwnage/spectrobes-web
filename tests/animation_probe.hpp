#pragma once

#include "../game/graphics/animation_track.hpp"
#include "../game/battle/resources.hpp"
#include <cassert>

namespace animation_test {
using spectrobes::AnimationTrack;

inline void testTrack() {
    const uint8_t offsets[]{0,0,0,0, 2,0,0,0, 1,0,0,0, 5,0,0,0};
    const uint8_t data[]{1,2,3};
    const spectrobes::Pack archive{{offsets, sizeof(offsets)}, {data, sizeof(data)}};
    assert(archive.entry(0).half(0) == 513);
    assert(!archive.entry(1).size && !archive.entry(2).size && !archive.entry(3).size);
    assert(!spectrobes::ClipBank{archive.entry(0)}.length(0));
    assert(!spectrobes::ClipBank{archive.entry(0)}.selectedLength(-1));
    const spectrobes::battle::BattleResources empty{};
    assert(!empty.unitModel(2, 0).data && !empty.actorModel(178).data);
    assert(!empty.clipLength({}, true, 0, 0));

    AnimationTrack clip;
    clip.present = clip.playing = true;
    clip.speed = 6144;
    clip.threshold = 4096;
    clip.start(2);
    clip.advance();
    assert(clip.crossed && !clip.finished && clip.frame == 6144);
    clip.advance();
    assert(!clip.crossed && clip.finished && clip.frame == 8191);
    clip.advance();
    assert(!clip.finished && clip.atEnd);
    clip.playing = false;
    clip.advance();
    assert(!clip.atEnd && !clip.atThreshold && clip.frame == 8191);
    clip.loop = clip.playing = true;
    clip.advance();
    assert(clip.finished && !clip.crossed && clip.frame == 0);
}

#ifdef REFERENCE_TEST
extern "C" void inspectModels(const uint8_t* main, unsigned size, const uint8_t* overlay, unsigned length,
                              const uint8_t* pack, unsigned packSize, const int* queries, int* out, int count) {
    spectrobes::battle::BattleResources resources{{main, size}, {overlay, length}, {pack, packSize}};
    for (int i = 0; i < count; ++i) {
        const auto kind = *queries++;
        const auto id = *queries++;
        const bool actor = !kind;
        const auto model = actor ? resources.actorModel(id) : resources.unitModel(kind, id);
        *out++ = model.data ? int(model.data - (actor ? overlay : main)) : -1;
        *out++ = resources.definition(kind, id);
        for (int row = 0; row < (actor ? 8 : 22); ++row)
            for (int track = 0; track < 4; ++track) {
                const auto frames = resources.clipLength(model, actor, row, track);
                *out++ = frames ? int(*frames) : -1;
            }
    }
}

extern "C" void stepTracks(int* records, unsigned count) {
    for (unsigned i = 0; i < count; ++i, records += 6) {
        AnimationTrack track;
        track.present = true;
        track.frame = records[0];
        track.length = records[1];
        track.threshold = records[2];
        track.speed = records[3];
        track.playing = records[4] & 1;
        track.loop = records[4] & 2;
        track.atEnd = records[5] & 8;
        track.atThreshold = records[5] & 16;
        track.advance();
        records[0] = track.frame;
        records[5] = (records[5] & ~30) | (track.finished << 1) | (track.crossed << 2)
                   | (track.atEnd << 3) | (track.atThreshold << 4);
    }
}
#endif
} // namespace animation_test
