#include "../game/camera.hpp"
#include "../game/camera_builder.hpp"
#include "../game/excavation/transition.hpp"
#include "../game/excavation/scene_update.hpp"
#include "../game/excavation/awakening.hpp"
#include "voice_probe.hpp"
#include "name_probe.hpp"
#include "title_probe.hpp"
#include "dialog_probe.hpp"
#include "lifecycle_probe.hpp"
#include "options_probe.hpp"
#include "grid_probe.hpp"
#include "movie_probe.hpp"
#include "map_probe.hpp"
#include "player_probe.hpp"
#include "symbol_probe.hpp"
#include "briefing_probe.hpp"
#include "command_map_probe.hpp"
#include "message_probe.hpp"
#include "dialogue_probe.hpp"
#include "object_probe.hpp"
#include "model_probe.hpp"
#include "title_replay.hpp"
#include "scene_probe.hpp"
#include "combat_probe.hpp"
#include "action_probe.hpp"
#include "command_probe.hpp"
#include "input_probe.hpp"
#include "actor_probe.hpp"
#include "unit_probe.hpp"
#include "script_probe.hpp"
#include "encounter_probe.hpp"
#include "lineup_probe.hpp"
#include "field_probe.hpp"
#include "ultimate_probe.hpp"
#include "followup_probe.hpp"
#include "animation_probe.hpp"
#include <cassert>
#include <cstring>

using namespace spectrobes;
using excavation::Transition;

#ifdef REFERENCE_TEST
extern "C" int awakeningTest(unsigned* s, unsigned* trace) {
    using excavation::Awakening;
    Transition fade;
    fade.begin(excavation::Scene::wakeUp);
    uint16_t brightness = 0;
    fade.tick(brightness, brightness);
    if (s[0]) fade.tick(brightness, brightness);
    Awakening wake;
    wake.phase = Awakening::Phase(s[1]);
    wake.elapsed = s[2];
    wake.exitTicks = s[3];
    wake.selection = s[4];
    for (unsigned i = 0; i < 6; ++i) wake.spriteFlags[i] = 16 + i;
    const Awakening::Record records[] = {{11, 21, 254}, {42, 128, 255}};
    unsigned count = 0;
    wake.tick(fade, {bool(s[5]), bool(s[6]), uint16_t(s[7]), uint16_t(s[8])},
              records, 2, [&](Awakening::Action action, unsigned index = 0) {
        trace[count++] = unsigned(action) + 256 * index;
        return s[9];
    });
    s[1] = unsigned(wake.phase);
    s[2] = uint16_t(wake.elapsed);
    s[3] = uint16_t(wake.exitTicks);
    s[10] = wake.cancelAnimation;
    s[11] = wake.selected.id;
    s[12] = wake.selected.value;
    s[13] = wake.selected.flags;
    for (unsigned i = 0; i < 6; ++i) s[14+i] = wake.spriteFlags[i];
    if (fade.tasks.depth() == 2) trace[count++] = 13;
    return count;
}

struct FieldProbe {
    int keys, x, y, ready, locked, canFinish, choice, phase, ticks, cursor;
    int minutes, seconds, fraction, angle, control, dialogState, toolState, toolTimer;
    int positions[9], flags[3], digits[6];
    excavation::BackgroundTransform background;
    int released, releaseX, releaseY, dragX, dragY, tools[3], highlightedSlot;
    int allowTool5, notified;
};

extern "C" int updateTest(int scene, unsigned step, unsigned* state, unsigned* trace,
                          FieldProbe* p, const int16_t* sinCos) {
    using namespace excavation;
    SceneUpdate frame;
    auto& s = frame.scratch;
    s.done = frame.wakeOrNameDone = state[0];
    s.resumeStep = state[1];
    s.activeTool = state[2];
    s.status = state[3];
    s.category = state[4];
    s.percent = state[5];
    s.result = state[6];
    s.selection = state[7];
    s.timer = state[8];
    s.counter = state[9];
    s.toolValue = state[10];
    s.step = step;
    s.resultActive = state[14];
    s.resultTask = ScratchState::ResultTask(state[15]);
    auto& ui = s.ui;
    ui.input = {bool(p->keys & 1), bool(p->keys & 2), bool(p->keys & 48),
                bool(state[17]), uint16_t(p->x), uint16_t(p->y)};
    ui.ready = p->ready;
    ui.input.released = p->released;
    ui.input.releaseX = p->releaseX;
    ui.input.releaseY = p->releaseY;
    ui.tools = {1, 2, 3};
    ui.panel.remaining.fill(1);
    ui.panel.remaining[5] = p->allowTool5;
    ui.notificationPending = p->notified;
    ui.canFinish = p->canFinish;
    ui.locked = p->locked;
    ui.dialog.choice = p->choice;
    ui.panel.phase = ToolPanel::Phase(p->phase);
    ui.panel.ticks = p->ticks;
    ui.panel.cursor = p->cursor;
    ui.angle = p->angle;
    ui.displayControl = p->control;
    ui.dialogState = p->dialogState;
    ui.toolState = p->toolState;
    ui.toolTimer = p->toolTimer;
    ui.clock = {true, uint16_t(p->minutes), uint16_t(p->seconds), uint16_t(p->fraction)};
    for (unsigned i = 0; i < 9; ++i) ui.panel.positions[i] = i * 65536;
    for (unsigned i = 0; i < 3; ++i) ui.dialog.spriteFlags[i] = 64 + i;
    for (unsigned i = 0; i < 11; ++i) s.spriteFlags[i] = 32 + i;
    unsigned count = 0;
    frame.tick(selectHandler(Scene(scene), step), [&](Operation op) {
        trace[count++] = unsigned(op);
        if (op == Operation::rotateBackground)
            p->background = BackgroundTransform::rotate(ui.angle, {nullptr, sinCos});
        if (op == Operation::drawClock) {
            const auto digits = ui.clock.digits();
            for (unsigned i = 0; i < 6; ++i) p->digits[i] = digits[i];
        }
        if (op == Operation::atRoot) return state[11];
        if (op == Operation::introDone) return state[12];
        return 1234u;
    });
    state[0] = scene == 0 ? s.done : frame.wakeOrNameDone;
    state[1] = s.resumeStep;
    state[2] = s.activeTool;
    p->highlightedSlot = ui.highlightedSlot;
    p->notified = ui.notificationShown;
    p->locked = ui.locked;
    p->choice = ui.dialog.choice;
    p->dragX = ui.panel.dragX;
    p->dragY = ui.panel.dragY;
    for (unsigned i = 0; i < 3; ++i) p->tools[i] = ui.tools[i];
    p->phase = int(ui.panel.phase);
    p->ticks = ui.panel.ticks;
    p->cursor = ui.panel.cursor;
    p->angle = ui.angle;
    p->control = ui.displayControl;
    p->dialogState = ui.dialogState;
    p->toolState = ui.toolState;
    p->toolTimer = ui.toolTimer;
    p->minutes = ui.clock.minutes;
    p->seconds = ui.clock.seconds;
    p->fraction = ui.clock.fraction;
    for (unsigned i = 0; i < 9; ++i) p->positions[i] = ui.panel.positions[i];
    for (unsigned i = 0; i < 3; ++i) p->flags[i] = ui.dialog.spriteFlags[i];
    state[7] = s.selection;
    state[8] = s.timer;
    state[9] = s.counter;
    state[10] = s.toolValue;
    state[13] = s.step;
    state[14] = s.resultActive;
    state[15] = unsigned(s.resultTask);
    for (unsigned i = 0; i < 11; ++i) state[18+i] = s.spriteFlags[i];
    return count;
}
extern "C" bool constructCamera(const Vector3* pose, const int* p, bool perspective, Camera* out) {
    CameraBuilder builder;
    builder.lookAt(pose[0], pose[1], pose[2]);
    if (perspective) builder.perspective(p[0], p[1], p[2], p[3], p[4], p[5]);
    else builder.orthographic(p[0], p[1], p[2], p[3], p[4], p[5], p[6]);
    return builder.build({0, 0, 255, 191}, *out);
}
extern "C" unsigned sceneTest(int scene, unsigned step, bool loaded) {
    using namespace excavation;
    SceneManager<Scene, int> manager(Scene::idle);
    LoadedOverlays overlays{{0, 1, 2, loaded ? 5u : 3u}};
    manager.scenes.push({5, Scene(scene), 1, step == shutdownStep ? 0u : step});
    Handler result = Handler::none;
    auto run = [&](Scene active, int, uint32_t stage) {
        result = selectHandler(active, stage);
    };
    if (step == shutdownStep) manager.leave(overlays, run);
    else manager.update(overlays, run);
    return unsigned(result);
}
extern "C" int titleHitTest(const void* matrices, const int* input) {
    Camera camera;
    std::memcpy(&camera, matrices, sizeof(camera));
    return title::hitsSlot(camera, {input[0], input[1], input[2]},
                          {input[3], input[4], input[5]}, {input[6], input[7]});
}

extern "C" void cameraTest(const void* matrices, const int* input, int* output) {
    Camera camera;
    static_assert(sizeof(camera) == 48 * sizeof(int32_t));
    std::memcpy(&camera, matrices, sizeof(camera));
    const auto screen = camera.project({input[0], input[1], input[2]});
    const auto ray = camera.unproject({input[3], input[4]});
    const int values[] = {screen.pixel.x, screen.pixel.y, screen.inside,
                          ray.nearPoint.x, ray.nearPoint.y, ray.nearPoint.z,
                          ray.farPoint.x, ray.farPoint.y, ray.farPoint.z, ray.inside};
    std::memcpy(output, values, sizeof(values));
}

extern "C" void transitionTest(int scene, uint16_t top, uint16_t bottom, unsigned* out) {
    Transition transition;
    transition.begin(scene ? excavation::Scene::wakeUp : excavation::Scene::scratch);
    for (int i = 0; i < 70; ++i) {
        if (i == 35) transition.finish();
        transition.tick(top, bottom);
        *out++ = top;
        *out++ = bottom;
        *out++ = transition.ready;
        *out++ = transition.tasks.depth();
    }
}
#else
static void testToolPanel() {
    using namespace excavation;
    SceneUpdate scene;
    auto& scratch = scene.scratch;
    auto& ui = scratch.ui;
    scratch.step = 2;
    ui.ready = ui.clock.running = true;
    ui.tools = {1, 2, 3};
    ui.panel.remaining.fill(1);
    ui.panel.hide();
    const auto initial = ui.panel.positions;
    auto tick = [&](DigInput input = {}) {
        ui.input = input;
        auto handler = selectHandler(Scene::scratch, scratch.step);
        scene.tick(handler, [](Operation op) { return op == Operation::introDone ? 1u : 0u; });
    };
    auto tap = [&](uint16_t x, uint16_t y) {
        tick({false, false, false, true, x, y});
    };

    tap(240, 10);
    assert(scratch.step == 3 && scratch.resumeStep == 2);
    for (int i = 0; i < 22; ++i) tick();
    assert(ui.panel.phase == ToolPanel::Phase::active);
    assert(ui.panel.positions[0] == 64 * 65536);
    tap(160, 124);
    assert(scratch.activeTool == 8 && ui.panel.phase == ToolPanel::Phase::dragging);
    DigInput drop{};
    drop.released = true;
    drop.releaseX = 240;
    drop.releaseY = 80;
    tick(drop);
    assert(ui.tools[1] == 8 && ui.highlightedSlot == 1);
    tap(240, 10);
    for (int i = 0; i < 22; ++i) tick();
    assert(scratch.step == 2 && ui.panel.positions == initial);
    assert(ui.clock.fraction == 48 * 167);
}

int main() {
    scene_test::testScenes();
    player_test::testPlayer();
    symbol_test::testSymbol();
    message_test::testWipe();
    dialogue_test::testTypewriter();
    dialogue_test::testPortraits();
    dialogue_test::testFossils();
    dialogue_test::testWarp();
    object_test::testObjects();
    unit_test::testUnit();
    script_test::testScript();
    encounter_test::testPrograms();
    ultimate_test::testUltimate();
    animation_test::testTrack();
    contact_test::testContacts();
    combat_test::testCombat();
    replay_test::replayTitle(false);
    replay_test::replayTitle(true);
    movie_test::testMovie();
    map_test::testMap();
    briefing_test::testBriefing();
    options_test::testOptions();
    grid_test::testCapture();
    lifecycle_test::testLifecycle();
    dialog_test::playDialog();
    title_test::testTitle();
    name_test::testName();
    voice_test::testVoice();
    testToolPanel();
    excavation::SceneUpdate frame;
    frame.scratch.percent = 100;
    frame.scratch.selection = 4;
    bool finished = false;
    frame.tick(excavation::Handler::digging, [&](excavation::Operation op) {
        if (op == excavation::Operation::finishNormal) finished = true;
        return 0u;
    });
    assert(finished && frame.scratch.selection == 0);
    using excavation::Operation;
    auto advance = [&](Operation op) {
        if (op == Operation::stage6) frame.scratch.counter = 9;
        if (op == Operation::stage7) frame.scratch.counter = 6;
        return 0u;
    };
    assert(frame.scratch.step == 6);
    frame.tick(excavation::Handler::scratch6, advance);
    assert(frame.scratch.step == 7 && frame.scratch.counter == 2);
    frame.tick(excavation::Handler::scratch7, advance);
    assert(frame.scratch.resultTask == excavation::ScratchState::ResultTask::acknowledge);
    frame.scratch.ui.input.tapped = true;
    frame.tick(excavation::Handler::scratch7, advance);
    assert(frame.scratch.resultTask == excavation::ScratchState::ResultTask::none);

    CameraBuilder builder;
    Camera built{};
    const Viewport full{0, 0, 255, 191};
    builder.lookAt({0, 0, 4096}, {0, 4096, 0}, {});
    builder.orthographic(4096, -4096, -4096, 4096, 0, 8192);
    assert(builder.build(full, built));
    assert(built.unproject({0, 0}).nearPoint.z == 4096);
    builder.lookAt({0, 0, 8192}, {0, 4096, 0}, {});
    assert(builder.build(full, built));
    assert(built.unproject({0, 0}).nearPoint.z == 8192);
    builder.perspective(2896, 2896, 4096, 4096, 16384);
    assert(builder.build(full, built) && built.projection[2][3] == -4096);
    assert(builder.build({0, 0, 223, 191}, built) && built.viewport.right == 223);
    builder.lookAt({}, {0, 4096, 0}, {});
    assert(!builder.build(full, built));

    Camera camera{};
    camera.viewport = {0, 0, 255, 191};
    for (int i = 0; i < 4; ++i) {
        if (i < 3) camera.view[i][i] = 4096;
        camera.projection[i][i] = camera.inverse[i][i] = 4096;
    }
    const auto corner = camera.unproject({255, 0});
    const auto origin = camera.project({}).pixel;
    const auto edge = camera.project({2048, -2048, 0}).pixel;
    assert(title::hitsSlot(camera, {}, {2048, -2048, 0}, origin));
    assert(title::hitsSlot(camera, {}, {2048, -2048, 0},
                           {2*origin.x - edge.x, 2*origin.y - edge.y}));
    assert(!title::hitsSlot(camera, {}, {2048, -2048, 0}, edge));
    assert(!title::hitsSlot(camera, {}, {}, origin));
    assert(corner.inside && corner.nearPoint.x == 4096 && corner.farPoint.y == 4096);
    assert(corner.nearPoint.z == -4096 && corner.farPoint.z == 4096);
    assert(!camera.unproject({-1, 0}).inside);
    for (int y = 0; y < 192; ++y) {
        for (int x = 0; x < 256; ++x) {
            const auto hit = camera.project(camera.unproject({x, y}).nearPoint);
            assert(hit.inside && hit.pixel.x == x && hit.pixel.y == y);
        }
    }

    SceneStack<int, int> stack(0);
    stack.push({1, 2, 3});
    stack.nextStep();
    assert(stack.setContext(7) == 3);
    stack.push({4, 5, 6});
    int calls = 0;
    stack.tick([&](int handler, int context) {
        if (++calls == 1) {
            assert(handler == 5 && context == 6);
            stack.pop();
            stack.redispatch();
        } else {
            assert(handler == 2 && context == 7 && stack.current().step == 1);
        }
    });
    assert(calls == 2);
    assert(stack.replace({8, 9, 10}).id == 1);
    stack.pop();
    stack.pop();
    assert(stack.atRoot() && stack.current().id == 0x80000001u);

    using namespace excavation;
    SceneManager<Scene, int> manager(Scene::idle);
    LoadedOverlays loaded{{0, 2, 5, 7}};
    manager.scenes.push({5, Scene::scratch, 1});
    Handler selected = Handler::none;
    auto run = [&](Scene scene, int, uint32_t step) { selected = selectHandler(scene, step); };
    manager.update(loaded, run);
    assert(selected == Handler::startScratch);
    manager.change({5, Scene::wakeUp, 2}, loaded, run);
    assert(selected == Handler::closeScratch);
    manager.update(loaded, run);
    assert(selected == Handler::startWakeUp);
    loaded.slots[2] = 6;
    manager.leave(loaded, run);
    assert(manager.scenes.atRoot() && selected == Handler::startWakeUp);

    Transition fade;
    fade.begin(excavation::Scene::wakeUp);
    uint16_t top = 0x4001, bottom = 0x8002;
    fade.tick(top, bottom);
    assert(top == 0x4000 && bottom == 0x8001);
    fade.tick(top, bottom);
    assert(!fade.ready && fade.tasks.depth() == 4);
    fade.tick(top, bottom);
    assert(!fade.ready && fade.tasks.depth() == 3);
    fade.tick(top, bottom);
    assert(fade.ready);
    Awakening wake;
    auto service = [](Awakening::Action, unsigned = 0) { return false; };
    SceneUpdate wakeFrame;
    auto wakeTick = [&](Operation op) {
        if (op == Operation::tickTasks) fade.tick(top, bottom);
        if (op == Operation::wakeInput)
            wake.tick(fade, {false, true, 222, 2}, nullptr, 0, service);
        return op == Operation::atRoot && fade.tasks.atRoot();
    };
    for (int i = 0; i < 60; ++i) wakeFrame.tick(Handler::wakeUp1, wakeTick);
    assert(wake.phase == Awakening::Phase::closing);
    for (int i = 0; i < 40; ++i) wakeFrame.tick(Handler::wakeUp1, wakeTick);
    assert(wake.phase == Awakening::Phase::closed && fade.tasks.depth() == 2);
    for (int i = 0; i < 32; ++i) wakeFrame.tick(Handler::wakeUp1, wakeTick);
    assert(wakeFrame.wakeOrNameDone);
    assert(top == 0x401f && bottom == 0x801f && fade.tasks.atRoot());
}
#endif
