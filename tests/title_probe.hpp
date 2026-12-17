#pragma once

#include "../game/title/scene.hpp"
#include <cassert>
#include <cstring>

namespace title_test {
inline void testTitle() {
    using namespace spectrobes::title;
    SceneState state;
    int logos = 0;
    auto service = [&](Action action, int a = 0, int = 0) {
        if (action == Action::drawLogo) {
            assert(a == logos);
            ++logos;
        }
    };
    auto miss = [](int, spectrobes::Point) { return false; };
    state.begin(Scene::copyright, 0);
    for (int i = 0; i < 600 && !state.tasks.atRoot(); ++i)
        state.tick(1, {}, miss, service);
    assert(logos == 3 && state.tasks.atRoot());
    assert(state.top == 0x401f && state.bottom == 0x401f);

    state.begin(Scene::title, 1);
    auto& controller = state.controller;
    auto& menu = controller.menu;
    auto& prompt = menu.prompt;
    controller.ready = true;
    state.tick(0, {}, miss, service);
    state.tick(0, {}, miss, service);
    state.tick(0, {}, miss, service);
    assert(state.tasks.current().handler == Task::firstCheck);
    state.tick(1, {}, miss, service);
    assert(state.tasks.current().handler == Task::secondCheck);
    state.tick(2, {}, miss, service);
    assert(menu.pendingDialog && menu.itemCount == 2 && prompt.saveState == 5);
    assert(prompt.stage == Menu::Stage::initialize);

    state.begin(Scene::title, 1);
    controller.ready = true;
    state.hasSave = true;
    for (int i = 0; i < 6; ++i) state.tick(1, {}, miss, service);
    assert(prompt.stage == Menu::Stage::initialize && prompt.alternate);
    for (int i = 0; i < 180 && prompt.stage != Menu::Stage::wait; ++i)
        state.tick(0, {}, miss, service);
    assert(prompt.stage == Menu::Stage::wait && prompt.remaining == 800000 - 167);
    controller.effect.complete = true;
    state.tick(0, {{100, 120}, 0, 0, true, false}, miss, service);
    assert(prompt.stage == Menu::Stage::grow && prompt.saveChanged);
    for (int i = 0; i < 18; ++i) state.tick(0, {}, miss, service);
    assert(prompt.stage == Menu::Stage::input);
    state.tick(0, {{}, 16}, miss, service);
    for (int i = 0; i < 13; ++i) state.tick(0, {}, miss, service);
    assert(prompt.counter == 1 && controller.input.focused == 1);
}
} // namespace title_test

#ifdef REFERENCE_TEST
namespace spectrobes::title {
extern "C" int logoTest(int* out) {
    SceneState state;
    state.begin(Scene::copyright, 0);
    auto service = [](Action, int = 0, int = 0) {};
    int count = 0;
    while (!state.tasks.atRoot() && count < 600) {
        state.task(1, service);
        auto& menu = state.controller.menu;
        for (int value : {int(state.tasks.current().handler), int(state.tasks.depth()),
                          int(state.top), int(state.bottom), state.logo, menu.prompt.remaining,
                          int(menu.request), int(menu.display), int(menu.prompt.stage)})
            *out++ = value;
        ++count;
    }
    return count;
}

extern "C" unsigned backupTest(const void* bytes, const void* labels) {
    BackupRoster roster;
    BackupRoster::Names names;
    std::memcpy(roster.records.data(), bytes, sizeof(roster.records));
    std::memcpy(names.data(), labels, sizeof(names));
    SceneState state;
    state.inspectBackup(roster, names);
    return roster.size() * 2 + state.backupNeedsPrompt;
}

extern "C" void checkTest(int* p) {
    SceneState state;
    state.begin(p[0] ? Scene::titleMenu : Scene::title, p[1]);
    auto service = [&](Action action, int = 0, int = 0) {
        if (action == Action::validateBackup) state.backupNeedsPrompt = p[4];
    };
    state.task(0, service);
    state.hasSave = p[2];
    state.hasBackup = p[3];
    state.warning = true;
    state.push(Task(p[5]));
    state.task(p[6], service);
    auto& menu = state.controller.menu;
    p[0] = int(state.tasks.current().handler);
    p[1] = menu.prompt.saveState;
    p[2] = menu.itemCount;
    p[3] = int(menu.firstAction);
    p[4] = menu.counts[0];
    p[5] = menu.returnFlag;
    p[6] = menu.prompt.alternate;
    p[7] = menu.pendingDialog;
    p[8] = state.warning;
    p[9] = int(menu.prompt.stage);
    p[10] = state.hasBackup;
    p[11] = state.status;
}

extern "C" void introTest(int save, int pending, int* out) {
    SceneState state;
    state.begin(Scene::title, save);
    auto& menu = state.controller.menu;
    auto& intro = state.intro;
    menu.pendingDialog = pending;
    menu.prompt.spriteStage = SpriteStage::intro;
    menu.prompt.foreground.mode = 4;
    int notices = 0;
    auto service = [&](Action action, int = 0, int = 0) {
        if (action == Action::beginSaveNotice) ++notices;
    };
    for (int frame = 0; frame < 95; ++frame) {
        state.sprites(service);
        for (auto sprite : intro.sprites) {
            *out++ = sprite.x * 65536;
            *out++ = sprite.y * 65536;
            *out++ = sprite.landed;
        }
        for (int value : {int(intro.phase), int(intro.frame), intro.hold, int(intro.fading),
                          int(intro.overlayVisible), int(intro.brightness), int(menu.blend),
                          int(menu.weights), int(menu.polygon), menu.prompt.remaining,
                          int(menu.prompt.stage), int(menu.prompt.spriteStage),
                          menu.prompt.foreground.mode, notices}) *out++ = value;
    }
}

struct PromptProbe {
    int stage, resume, remaining, save, changed, alternate, mode, counter, step;
    int keys, touch, active, after, expanded, complete, period, attachments;
    int offsets[2], current[3], target[3];
    Model models[5];
    int actions[32];
};

struct MenuProbe {
    int page, requestedPage, request, rotation, back, returnFlag, choice, dialog, display;
    int revealFrame, menuEntry, pendingDialog, polygon, blend, weights;
    int ready, motion, selected, focused, velocity, direction, tapDirection, frames;
    int steps, speed, x, y, penX, penY, pending, dragging, animation, backX, backY;
    int held, released, hit, inputX, inputY, count;
    int slots[3][5];
};

extern "C" void titleTest(PromptProbe* p, MenuProbe* m) {
    Controller controller;
    auto& menu = controller.menu;
    auto& input = controller.input;
    auto& prompt = menu.prompt;
    menu.page = m->page;
    menu.requestedPage = m->requestedPage;
    menu.request = m->request;
    menu.rotation = m->rotation;
    menu.back = m->back;
    menu.returnFlag = m->returnFlag;
    menu.choice = m->choice;
    menu.dialog = m->dialog;
    menu.display = m->display;
    menu.revealFrame = m->revealFrame;
    menu.menuEntry = m->menuEntry;
    menu.pendingDialog = m->pendingDialog;
    menu.polygon = m->polygon;
    menu.blend = m->blend;
    menu.weights = m->weights;
    menu.itemCount = m->count;
    input.motion = MenuInput::Motion(m->motion);
    input.selected = m->selected;
    input.focused = m->focused;
    input.velocity = m->velocity;
    input.direction = m->direction;
    input.tapDirection = m->tapDirection;
    input.frames = m->frames;
    input.steps = m->steps;
    input.speed = m->speed;
    input.origin = {m->x, m->y};
    input.pen = {m->penX, m->penY};
    input.pending = m->pending;
    input.dragging = m->dragging;
    input.animation = m->animation;
    input.backX = m->backX;
    input.backY = m->backY;
    prompt.stage = Prompt::Stage(p->stage);
    prompt.spriteStage = SpriteStage(p->resume);
    prompt.remaining = p->remaining;
    prompt.saveState = p->save;
    prompt.saveChanged = p->changed;
    prompt.alternate = p->alternate;
    prompt.mode = p->mode;
    prompt.counter = p->counter;
    prompt.angleStep = p->step;
    for (int i = 0; i < 3; ++i) {
        auto s = m->slots[i];
        menu.slots[i] = {int16_t(s[0]), uint16_t(s[1]), bool(s[2]), s[3], s[4]};
        prompt.models[i] = p->models[i];
        prompt.current[i] = p->current[i];
        prompt.target[i] = p->target[i];
    }
    prompt.foreground = p->models[3];
    prompt.backdrop = p->models[4];
    controller.effect.active = p->active;
    auto out = p->actions;
    auto service = [&](Action action, int a = 0, int b = 0) {
        *out++ = (int(action) + 1) * 1000000 + a * 100 + b;
        if (action == Action::updateEffect)
            controller.effect = {bool(p->after), bool(p->expanded), bool(p->complete)};
    };
    controller.ready = m->ready;
    Menu::Offsets offsets{p->attachments & 1 ? &p->offsets[0] : nullptr,
                          p->attachments & 2 ? &p->offsets[1] : nullptr};
    Input controls{{m->inputX, m->inputY}, uint16_t(m->held), uint16_t(p->keys),
                   bool(p->touch), bool(m->released)};
    controller.tick(controls, offsets, [&](int i, Point) { return i == m->hit; }, service);
    for (int i = 0; i < 3; ++i) {
        auto s = m->slots[i];
        const auto& slot = menu.slots[i];
        s[0] = slot.index;
        s[1] = slot.angle;
        s[3] = slot.pressDepth;
        s[4] = slot.intensity;
        p->models[i] = prompt.models[i];
        p->current[i] = prompt.current[i];
        p->target[i] = prompt.target[i];
    }
    p->models[3] = prompt.foreground;
    p->models[4] = prompt.backdrop;
    p->stage = int(prompt.stage);
    p->resume = int(prompt.spriteStage);
    p->remaining = prompt.remaining;
    p->save = prompt.saveState;
    p->changed = prompt.saveChanged;
    p->mode = prompt.mode;
    p->counter = prompt.counter;
    p->step = prompt.angleStep;
    m->page = menu.page;
    m->requestedPage = menu.requestedPage;
    m->request = menu.request;
    m->rotation = menu.rotation;
    m->back = menu.back;
    m->returnFlag = menu.returnFlag;
    m->choice = menu.choice;
    m->dialog = menu.dialog;
    m->display = menu.display;
    m->revealFrame = menu.revealFrame;
    m->polygon = menu.polygon;
    m->blend = menu.blend;
    m->weights = menu.weights;
    m->count = menu.itemCount;
    m->motion = int(input.motion);
    m->selected = input.selected;
    m->focused = input.focused;
    m->velocity = input.velocity;
    m->direction = input.direction;
    m->tapDirection = input.tapDirection;
    m->frames = input.frames;
    m->steps = input.steps;
    m->speed = input.speed;
    m->x = input.origin.x;
    m->y = input.origin.y;
    m->penX = input.pen.x;
    m->penY = input.pen.y;
    m->pending = input.pending;
    m->dragging = input.dragging;
    m->animation = input.animation;
    m->backX = input.backX;
    m->backY = input.backY;
}
extern "C" void promptTest(PromptProbe* p) {
    MenuProbe other{};
    other.count = p->period;
    titleTest(p, &other);
}
} // namespace spectrobes::title
#endif
