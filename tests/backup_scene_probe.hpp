#pragma once

#include <cassert>
#include "../game/save/backup_display.hpp"

namespace backup_scene_test {
using Scene = spectrobes::BackupScene;

inline void testBackupScene() {
    spectrobes::SaveProgress bar;
    bar.update(0, 80, 136);
    assert(bar.pieces[2].script == 9 && bar.pieces[2].x == 88);
    bar.update(80, 80, 136);
    for (auto piece : bar.pieces) assert(piece.x == 512 && !piece.restart);
    Scene scene;
    uint16_t value = 12;
    int status = 1, message = 0, exits = 0;
    auto host = [&](Scene::Event event, int arg) {
        if (event == Scene::Event::message) message = arg;
        if (event == Scene::Event::resume) ++exits;
        return status;
    };
    scene.begin(Scene::Mode::wirelessLoad, value, host);
    value = 4;
    for (int i = 0; i < 80; ++i) scene.frame(false, true, value, host);
    assert(value == 12 && exits == 1 && scene.task == Scene::Task::done);
    status = 3;
    scene.begin(Scene::Mode::save, value, host);
    for (int i = 0; i < 80; ++i) scene.frame(false, true, value, host);
    assert(message == 4 && scene.failed);
    for (int i = 0; i < 5; ++i) scene.frame(true, true, value, host);
    assert(message == 5 && exits == 1 && scene.task == Scene::Task::error);
}

#ifdef REFERENCE_TEST
extern "C" void backupContext(uint8_t* resident, uint32_t* input, uint32_t* out) {
    using Context = spectrobes::BackupContext;
    Context context;
    Context::Resident state;
    std::copy_n(resident, state.size(), state.begin());
    Context::Callbacks callbacks{input[0], input[1], input[2]};
    uint16_t external = uint16_t(input[3]), power = uint16_t(input[4]);
    context.enter(state, callbacks, external, power);
    *out++ = external;
    *out++ = power;
    for (const auto& engine : {Context::main, Context::sub}) {
        *out++ = engine.control;
        for (auto background : engine.backgrounds) *out++ = background;
        *out++ = engine.brightness;
    }
    state.fill(0);
    callbacks.fill(0);
    external = uint16_t(input[5]);
    context.leave(state, callbacks, external);
    *out++ = external;
    std::copy(callbacks.begin(), callbacks.end(), out);
    std::copy(state.begin(), state.end(), resident);
}

extern "C" void backupProgress(unsigned done, unsigned total, int origin, int* out) {
    spectrobes::SaveProgress bar;
    bar.update(done, total, origin);
    for (auto piece : bar.pieces) {
        *out++ = piece.x;
        *out++ = piece.restart ? piece.script : -1;
    }
}

extern "C" void backupSprites(int language, int flags, int signal, int previous, int* out) {
    Scene scene;
    scene.started = flags & 2;
    scene.failed = flags & 4;
    scene.writing = flags & 8;
    scene.serviceLink = flags & 32;
    spectrobes::BackupDisplay display;
    display.signal = previous;
    *out++ = int(display.hidden(scene));
    auto address = [](uint32_t offset) { return offset ? int(0x020D0000 + offset) : 0; };
    *out++ = address(display.signalChange(signal));
    for (auto sprite : display.setup(language, scene.writing, scene.serviceLink)) {
        *out++ = sprite.x;
        *out++ = sprite.y;
        *out++ = address(sprite.script);
    }
}

extern "C" int backupPalette(int ticks, uint16_t* data) {
    spectrobes::BackupDisplay display;
    spectrobes::BackupDisplay::Palette main, sub;
    display.ticks = ticks;
    std::copy_n(data, 128, main.begin());
    std::copy_n(data + 128, 128, sub.begin());
    display.animate(main, sub);
    std::copy(main.begin(), main.end(), data);
    std::copy(sub.begin(), sub.end(), data + 128);
    return display.ticks;
}

extern "C" int backupSceneStep(int mode, int* inputs, int* out, int* events) {
    static Scene scene;
    int count = 0;
    auto host = [&](Scene::Event event, int arg) {
        events[count++] = 1000 * int(event) + arg;
        return inputs[0];
    };
    uint16_t value = uint16_t(inputs[1]);
    if (mode >= 0) {
        scene.begin(Scene::Mode(mode), value, host);
        scene.brightness = {inputs[2], inputs[3]};
    } else scene.frame(inputs[4], inputs[5], value, host);
    out[0] = 2*scene.started + 4*scene.failed + 8*scene.writing + 16*scene.wireless + 32*scene.serviceLink;
    out[1] = scene.result;
    out[2] = scene.phase;
    out[3] = scene.request;
    out[4] = scene.page;
    out[5] = scene.savedValue;
    out[6] = scene.brightness[0];
    out[7] = scene.brightness[1];
    out[8] = value;
    out[9] = scene.task == Scene::Task::done;
    return count;
}
#endif
} // namespace backup_scene_test
