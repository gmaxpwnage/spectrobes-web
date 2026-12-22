#pragma once

#include <cassert>
#include <vector>

#include "../game/picture_viewer.hpp"

namespace picture_viewer_test {

using namespace spectrobes;

inline void testPictureViewer() {
    using State = ViewerState;
    std::array<ViewerForm, 3> forms{};
    for (unsigned i = 0; i < 3; ++i) forms[i] = {uint16_t(5 + 100 * i), true, {i > 0, false, i > 0}, {false, true, true}, 900, 10};
    FamilyViewer viewer(forms, 4);
    std::vector<int> sounds;
    auto play = [&](int sound) { sounds.push_back(sound); };
    auto run = [&](ViewerInput input = {}) { viewer.update(input, play); };
    assert(viewer.current() == State::growing && viewer.shownColor() == 1 && viewer.angle() == 1820);
    for (int i = 0; i < 18; ++i) run();
    assert(viewer.current() == State::shown && viewer.scale() == 900);
    // To the grown form: shrink, change, grow.
    run({true, 140, 10});
    assert(viewer.current() == State::shrinking && sounds == std::vector<int>{1});
    for (int i = 0; i < 10; ++i) run();
    assert(viewer.form() == 1 && viewer.current() == State::growing && viewer.shownPart() == 0);
    for (int i = 0; i < 18; ++i) run();
    assert(viewer.current() == State::shown);
    // The part turns forward past the unknown one, in 2 × 13 frames.
    run(), run({true, 240, 70});
    assert(viewer.turningPart());
    int frames = 0;
    while (viewer.turningPart()) run(), ++frames;
    assert(frames == 24 && viewer.shownPart() == 2 && viewer.current() == State::partChosen);
    // Another colour, then back to the book.
    run(), run();
    run({true, 40, 100});
    assert(viewer.current() == State::shown);
    run({true, 180, 100});
    assert(viewer.current() == State::colorChosen && viewer.shownColor() == 2);
    run();
    ViewerInput back{};
    back.back = true;
    run(back);
    assert(viewer.leaving() && viewer.current() == State::leaving);
    for (int i = 0; i < 50; ++i) run();
    assert(viewer.closed());

    SpecialViewer special({true, false, true}, 1000);
    ViewerInput left{};
    left.turnLeft = true;
    for (int i = 0; i < 17; ++i) special.update(left, play);
    assert(special.current() == State::shown && special.scale(2) == 1000 && special.scale(1) == 0);
    assert(special.angle(0) == uint16_t(-17 * 182) && special.angle(1) == 0);
}

} // namespace picture_viewer_test

#ifdef REFERENCE_TEST

struct ViewerRun {
    spectrobes::FamilyViewer family;
    spectrobes::SpecialViewer special;
    bool isSpecial;
};

extern "C" {

// The known bits as in the save: species (3 words), colours (7) and parts (5). Then size and facing of each form.
__declspec(dllexport) ViewerRun* viewerCreate(const uint32_t* bits, int family, int everything, const int* sizes) {
    spectrobes::Collection collection;
    std::copy_n(bits, 3, collection.known.begin());
    std::copy_n(bits + 3, 7, collection.knownColors.begin());
    std::copy_n(bits + 10, 5, collection.knownParts.begin());
    auto forms = spectrobes::viewerForms(collection, unsigned(family), everything != 0);
    for (unsigned i = 0; i < 3; ++i) forms[i].size = sizes[2 * i], forms[i].facing = uint8_t(sizes[2 * i + 1]);
    return new ViewerRun{{forms, unsigned(family)}, {{}, 0}, false};
}
__declspec(dllexport) ViewerRun* viewerCreateSpecial(int models, int target) {
    return new ViewerRun{{{}, 0}, {{(models & 1) != 0, (models & 2) != 0, (models & 4) != 0}, target}, true};
}
__declspec(dllexport) void viewerDestroy(ViewerRun* self) { delete self; }
// `in`: pressed, x, y, B, L, R. `out` takes the state; returns the number of sounds.
__declspec(dllexport) int viewerUpdate(ViewerRun* self, const int* in, int* sounds, int* out) {
    int count = 0;
    auto play = [&](int sound) { sounds[count++] = sound; };
    const spectrobes::ViewerInput input{in[0] != 0, in[1], in[2], in[3] != 0, in[4] != 0, in[5] != 0};
    if (self->isSpecial) {
        auto& viewer = self->special;
        viewer.update(input, play);
        const int values[]{int(viewer.current()), viewer.leaving(), viewer.leaveTime(), viewer.closed(),
                           viewer.scale(0), viewer.scale(1), viewer.scale(2), viewer.angle(0), viewer.angle(1), viewer.angle(2)};
        std::copy(std::begin(values), std::end(values), out);
    } else {
        auto& viewer = self->family;
        viewer.update(input, play);
        const int values[]{int(viewer.current()), int(viewer.form()), int(viewer.shownColor()), int(viewer.shownPart()),
                           int(viewer.rawFlags()), viewer.leaving(), viewer.leaveTime(), viewer.closed(),
                           viewer.scale(), viewer.targetScale(), viewer.loaded(), viewer.angle()};
        std::copy(std::begin(values), std::end(values), out);
    }
    return count;
}

}

#endif
