#pragma once

#include "../game/excavation/awakening_session.hpp"
#include <cassert>

namespace voice_test {
using namespace spectrobes::excavation;

#ifdef REFERENCE_TEST
extern "C" void profileTest(uint16_t descriptor, uint16_t* out) {
    VoiceChallenge v;
    v.configure(descriptor);
    out[0] = v.profile;
    out[1] = v.variantGroup;
    out[2] = v.low;
    out[3] = v.high;
    out[4] = v.duration;
}

struct CarouselProbe {
    int current, target, direction, speed, progress, ticks, queued, hintTicks;
    int startX, startY, hit, holdTicks, scroll, previewX, labelX, successes;
    int x, y, tap, held, left, right, cancel, phase, hintHidden, trace[24];
};

extern "C" int carouselTest(CarouselProbe* p, const uint16_t* ids) {
    FossilCarousel c;
    FossilCarousel::Inventory records{};
    for (int i = 0; i < c.capacity; ++i) records[i].id = ids[i];
    c.current = p->current;
    c.target = p->target;
    c.direction = p->direction;
    c.speed = p->speed;
    c.progress = p->progress;
    c.ticks = p->ticks;
    c.queued = p->queued;
    c.hintTicks = p->hintTicks;
    c.startX = p->startX;
    c.startY = p->startY;
    c.hit = p->hit;
    c.holdTicks = p->holdTicks;
    c.scroll = p->scroll;
    c.previewX = p->previewX;
    c.labelX = p->labelX;
    int count = 0;
    auto run = [&](FossilCarousel::Event event) { p->trace[count++] = int(event); };
    const auto request = c.input({uint16_t(p->x), uint16_t(p->y), bool(p->tap),
                                  bool(p->held), bool(p->left), bool(p->right), bool(p->cancel)},
                                 records, p->successes, run);
    c.advance(records, run);
    p->phase = request == FossilCarousel::Request::cancel ? 6 :
               request == FossilCarousel::Request::confirm ? 2 : 1;
    p->current = c.current;
    p->target = c.target;
    p->direction = c.direction;
    p->speed = c.speed;
    p->progress = c.progress;
    p->ticks = c.ticks;
    p->queued = c.queued;
    p->hintTicks = c.hintTicks;
    p->startX = c.startX;
    p->startY = c.startY;
    p->hit = c.hit;
    p->holdTicks = c.holdTicks;
    p->scroll = c.scroll;
    p->previewX = c.previewX;
    p->labelX = c.labelX;
    p->hintHidden = c.hintHidden;
    return count;
}

struct Probe {
    int phase, elapsed, held, level, mode, low, high, duration, variant, next;
    int peaks[8];
    int transition, frame, blend, blendControl, brightness, scrollLeft, scrollRight;
    int mainControl, subControl, switchX, hintTicks, successes, unlocked;
    int id, flags, finished, touch, b, x, y, step, nameIndex, nameVariant;
    int displayed, indicatorHidden, promptHidden, hintHidden, highlighted;
    int positions[6], frames[6], trace[48];
};

extern "C" int voiceTest(Probe* p, const int16_t* samples) {
    VoiceScene scene;
    VoiceSamples buffer;
    std::copy_n(samples, buffer.size(), buffer.begin());
    auto& v = scene.challenge;
    auto& m = v.meter;
    scene.phase = VoiceScene::Phase(p->phase);
    v.mode = VoiceChallenge::Mode(p->mode);
    v.elapsed = p->elapsed;
    v.held = p->held;
    v.low = p->low;
    v.high = p->high;
    v.duration = p->duration;
    v.variant = p->variant;
    m.level = p->level;
    m.next = p->next;
    std::copy_n(p->peaks, 8, m.peaks.begin());
    scene.transition = p->transition;
    scene.frame = p->frame;
    scene.blend = p->blend;
    scene.blendControl = p->blendControl;
    scene.brightness = p->brightness;
    scene.scrollLeft = p->scrollLeft;
    scene.scrollRight = p->scrollRight;
    scene.mainControl = p->mainControl;
    scene.subControl = p->subControl;
    scene.switchX = p->switchX;
    scene.hintTicks = p->hintTicks;
    scene.successes = p->successes;
    scene.modesUnlocked = p->unlocked;
    scene.record.id = p->id;
    scene.record.flags = p->flags;
    scene.animationFinished = p->finished;
    int count = 0;
    scene.tick({bool(p->b), bool(p->touch), uint16_t(p->x), uint16_t(p->y)},
               buffer, [&](VoiceScene::Action action) {
        p->trace[count++] = int(action);
        return p->unlocked;
    });
    p->phase = int(scene.phase);
    p->mode = int(v.mode);
    p->elapsed = v.elapsed;
    p->held = v.held;
    p->variant = v.variant;
    p->level = m.level;
    p->next = m.next;
    std::copy(m.peaks.begin(), m.peaks.end(), p->peaks);
    p->transition = scene.transition;
    p->frame = scene.frame;
    p->blend = scene.blend;
    p->blendControl = scene.blendControl;
    p->brightness = scene.brightness;
    p->scrollLeft = scene.scrollLeft;
    p->scrollRight = scene.scrollRight;
    p->mainControl = scene.mainControl;
    p->subControl = scene.subControl;
    p->switchX = scene.switchX;
    p->hintTicks = scene.hintTicks;
    p->successes = scene.successes;
    p->step = scene.nextStep;
    p->nameIndex = scene.nameIndex;
    p->nameVariant = scene.nameVariant;
    p->displayed = scene.displayedLevel;
    p->hintHidden = scene.hintHidden;
    p->indicatorHidden = scene.indicatorHidden;
    p->promptHidden = scene.promptHidden;
    p->highlighted = scene.highlightedVariant;
    VoiceMeter display;
    display.level = scene.displayedLevel;
    for (int i = 0; i < 6; ++i) {
        const auto segment = display.segment(i);
        p->positions[i] = segment.x;
        p->frames[i] = segment.frame;
    }
    return count;
}
#else
inline void testSession(bool cancel) {
    using Session = AwakeningSession;
    // Every clip lasts 121 frames, like the path of the fossil. A path shorter
    // than the dissolve would leave the scene waiting. The Spectrobe has one
    // clip for both poses.
    static constexpr auto modelRecord = [] {
        std::array<uint8_t, 200> record{};
        record[0] = 9, record[16] = 5;
        return record;
    }();
    Session session({[](uint16_t, int) { return std::optional<uint16_t>(121); },
                     [](uint16_t) { return spectrobes::Bytes{modelRecord.data(), modelRecord.size()}; }});
    Session::Inventory records{};
    records[0] = {521, 7, 0};
    session.descriptor = 5 << 6;
    session.selection.phase = Awakening::Phase::selecting;
    session.fossilY = 120 * 65536;
    VoiceSamples samples{};
    samples[2] = 6143;
    auto tick = [&](Session::Input input = {}) {
        session.tick(input, records, samples, [](auto, unsigned = 0) { return 1; });
    };
    // Both screens fade in before the scene takes any input.
    int fade = 0;
    while (!session.fade.ready && fade < 100) tick(), ++fade;
    assert(session.fade.ready && (session.voice.brightness & 31) == 0 && fade > 30);
    assert(session.screen.files.size() == 15 && session.voice.scrollRight == 32);
    tick({128, 120, true});
    tick({128, 96, false, true});
    assert(session.selection.phase == Awakening::Phase::confirming);
    for (int i = 0; i < 300 && session.voice.phase != VoiceScene::Phase::ready; ++i) tick();
    assert(session.step == 2 && session.voice.record.id == 521);
    // The camera has arrived, and the closed room has replaced the open one.
    assert(!session.stage.part(MachinePart::cameraPath) && session.stage.part(MachinePart::room)->file == 0x49C);
    assert(session.stage.fossil->file == 0x473);
    assert(session.voice.challenge.low == 15 && session.voice.challenge.duration == 60);
    if (cancel) {
        tick({230, 16, true});
        for (int i = 0; i < 125; ++i) tick();
        assert(session.step == 1 && session.selection.phase == Awakening::Phase::selecting);
        assert(session.voice.successes == 0);
        assert(!session.stage.fossil && !session.stage.part(MachinePart::laser) && session.stage.part(MachinePart::tube));
    } else {
        tick({128, 170, true});
        for (int i = 0; i < 900 && session.step == 2; ++i) tick();
        assert(session.step == 3 && session.voice.nameIndex == 21 && session.voice.successes == 1);
        assert(session.stage.spectrobe->file == 9 && session.stage.spectrobe->clips[0].track.loop);
        KeyboardTables keyboard{};
        keyboard.grid[1][0][0] = 200;
        auto service = [](auto) { return 1; };
        for (int i = 0; i < 22; ++i) session.tickNaming({}, keyboard, {}, service);
        assert(session.naming.phase == NameEntry::Phase::editing);
        session.naming.keyboard.limit = 8;
        session.naming.keyboard.append(33);
        session.tickNaming({NameKeyboard::a}, keyboard, {}, service);
        assert(session.naming.saved[0] == 33 && session.naming.saved[1] == NameKeyboard::end);
        for (int i = 0; i < 50 && session.step == 3; ++i)
            session.tickNaming({}, keyboard, {}, service);
        assert(!session.stage.spectrobe && !session.stage.part(MachinePart::room));
        for (int i = 0; i < 22; ++i) tick();
        assert(session.step == 1 && session.selection.phase == Awakening::Phase::selecting);
    }
}

inline void testVoice() {
    testSession(false);
    testSession(true);
    VoiceSamples samples{};
    samples[0] = -4096;
    samples[1] = 1024;
    samples[2] = 6144;
    assert(VoiceMeter::peak(samples) == 0);
    samples.back() = 6143;
    assert(VoiceMeter::peak(samples) == 5119);
    VoiceScene scene;
    using Phase = VoiceScene::Phase;
    scene.phase = Phase::ready;
    scene.challenge.duration = 60;
    scene.challenge.low = 15;
    scene.challenge.high = 16;
    scene.record.id = 513;
    auto run = [](VoiceScene::Action) { return 0; };
    scene.tick({false, true, 128, 170}, samples, run);
    for (int i = 0; i < 66; ++i) scene.tick({}, samples, run);
    assert(scene.challenge.held == 59 && scene.phase == Phase::listening);
    scene.tick({}, samples, run);
    assert(scene.phase == Phase::dissolve);
    scene.animationFinished = true;
    for (int i = 0; i < 500 && scene.nextStep == 2; ++i) scene.tick({}, samples, run);
    assert(scene.nextStep == 3 && scene.nameIndex == 13 && scene.successes == 1);
}
#endif
} // namespace voice_test
