#pragma once

#include "../game/ultimate/ultimate_director.hpp"
#include <cassert>

namespace ultimate_test {
using namespace spectrobes;
using namespace spectrobes::ultimate;

inline void testView() {
    View view;
    Joint joint;
    joint.axes[1] = {0, 8192, 0};
    joint.axes[2] = {0, 0, 4096};
    joint.position = {1, 2, 3};
    assert(!view.followCamera("a_Light0", joint) && view.eye.x == 25 * 4096);
    assert(view.followCamera("a_c1", joint));
    assert(view.eye.z == 3 && view.target.z == 3 - 4096 && view.up.y == 4096);

    // Only whole names with digits 0 to 3 select a light.
    view.followLight("a_Light4", joint);
    view.followLight("a_Light1x", joint);
    assert(view.lights[1].direction.x == 4096);
    view.followLight("a_Light1", joint);
    assert(view.lights[1].direction.z == -4096 && view.lights[1].direction.x == 0);
    view.followLightColor("a_LightColor3", 0x1234FFFF);
    assert(view.lights[3].color == 0x1234 && view.lights[2].color == 0x7FFF);
    assert((Light{{4096, 0, 0}, 0}.vectorCommand(2) == (0x200u | 2u << 30)));

    assert(turnBackdrop(0xFFC0) == 0x40);
    assert(captureControl(13, 3) == 0xC033030D);
    uint16_t map[1024]{};
    drawPreviewDigits(map, 16, 4, 17);
    assert(map[364] == 0x31D1 && map[365] == 0x3212 && map[396] == 0x31F1);
    assert(map[367] == 0x31D0 && map[368] == 0x3210 && map[371] == 0x3213);

    SignalIcon icon;
    icon.show(3);
    assert(!icon.update(3) && icon.update(0) && icon.script == 0x02099744);
}

#ifdef REFERENCE_TEST
// Writes 34 words: eye, target, up and four light directions, two command
// words per light and the projection.
inline int32_t* writeView(View& view, int32_t* out) {
    view.normalizeLights();
    for (const auto& v : {view.eye, view.target, view.up, view.lights[0].direction,
                          view.lights[1].direction, view.lights[2].direction,
                          view.lights[3].direction}) {
        *out++ = v.x;
        *out++ = v.y;
        *out++ = v.z;
    }
    for (unsigned i = 0; i < 4; ++i) *out++ = int32_t(view.lights[i].vectorCommand(i));
    for (unsigned i = 0; i < 4; ++i) *out++ = int32_t(view.lights[i].colorCommand(i));
    for (int v : {view.sine, view.cosine, view.aspect, view.nearZ, view.farZ}) *out++ = v;
    return out;
}
// Each joint is 12 words: three axes then the position.
extern "C" unsigned ultimateView(const char* const* names, const int32_t* joints, unsigned count,
                                 const char* const* materials, const uint32_t* colors,
                                 unsigned materialCount, bool lights, int32_t* out) {
    View view;
    auto read = [&](unsigned i) {
        Joint joint;
        std::memcpy(&joint, joints + 12 * i, sizeof joint);
        return joint;
    };
    unsigned stopped = count;
    if (lights) {
        for (unsigned i = 0; i < materialCount; ++i) view.followLightColor(materials[i], colors[i]);
        for (unsigned i = 0; i < count; ++i) view.followLight(names[i], read(i));
    } else
        for (unsigned i = 0; i < count && stopped == count; ++i)
            if (view.followCamera(names[i], read(i))) stopped = i;
    writeView(view, out);
    return stopped;
}
// Plays a whole sequence. Each update writes the view, then the clip times of
// the camera, the light motion and the light colors. Returns the number of
// updates.
extern "C" int ultimateShots(const uint8_t* overlay, unsigned size, unsigned sequence, const uint8_t* offsets,
                             const uint8_t* archive, unsigned length, unsigned updates, int32_t* out) {
    Audio audio;
    const Pack files{{offsets, 3156*4}, {archive, length}};
    auto playback = Playback<Audio>::open({overlay, size}, sequence, files, audio);
    auto director = Director::open({overlay, size}, sequence, files);
    if (!playback || !director) return -1;
    playback->onBind = [&](uint32_t model, unsigned channel, std::vector<uint8_t> file) {
        return director->bind(model, channel, std::move(file));
    };
    View view;
    unsigned done = 0;
    for (; done < updates && !playback->finished; ++done) {
        if (!playback->tick()) return -2;
        director->update(view, playback->models);
        out = writeView(view, out);
        for (auto [id, channel] : {std::pair{cameraRig, 0}, {lightRig, 0}, {lightRig, 1}}) {
            const auto* model = playback->models.find(id);
            *out++ = model ? int32_t(model->tracks[channel].position) : 0;
        }
    }
    return int(done);
}
extern "C" void ultimateDigits(uint16_t* map, unsigned first, unsigned second, unsigned sequence) {
    drawPreviewDigits(map, first, second, sequence);
}
extern "C" uint32_t ultimateCapture(unsigned first, unsigned second) {
    return captureControl(first, second);
}
extern "C" uint32_t ultimateSignal(unsigned before, unsigned after) {
    SignalIcon icon;
    icon.show(before);
    return icon.update(after) ? icon.script : 0;
}
#endif
} // namespace ultimate_test
