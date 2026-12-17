#pragma once

#include "../game/title/scene.hpp"
#include <cassert>

namespace dialog_test {
using namespace spectrobes::title;

inline void playDialog() {
    SceneState state;
    state.begin(Scene::title, 3);
    auto& menu = state.controller.menu;
    int reward = 0;
    auto service = [&](Action action, int a = 0, int = 0) {
        if (action == Action::grantReward) {
            assert(a == 34);
            ++reward;
        }
    };
    auto frame = [&](int result = 0, int keys = 0) {
        Input input;
        input.pressed = keys;
        state.tick(result, input, [](int, spectrobes::Point) { return false; }, service);
    };
    frame();
    menu.prompt.stage = Menu::Stage::secondChoice;
    menu.prompt.spriteStage = SpriteStage::steady;
    state.rewardAvailable = true;
    frame();
    assert(menu.dialog == Dialog::select);
    frame(0, 0x21);
    assert(menu.dialog == Dialog::alternate);
    frame();
    assert(state.tasks.current().handler == Task::checkAlternate);
    frame(1);
    assert(state.rewardClaimed && state.tasks.current().handler == Task::reward);
    frame(0, 1);
    assert(reward == 1 && state.rewardCount == 1 && state.tasks.current().handler == Task::rewardMessage);
    state.rewardPlaying = true;
    frame(0, 1);
    assert(!state.rewardPage);
    state.rewardPlaying = false;
    frame(0, 1);
    frame(0, 1);
    assert(state.tasks.current().handler == Task::waitBackup);
    frame(1);
    assert(menu.prompt.stage == Menu::Stage::startExit && reward == 1);
    frame();
    assert(menu.prompt.stage == Menu::Stage::finish);
    state.controller.ready = true;
    frame();
    assert(menu.display == 2);
}

#ifdef REFERENCE_TEST
struct ModalProbe {
    int task, result, save, pending, backup, available, claimed, playing, page;
    int count, pressed, touched, phase, choice, stage, sprite, warning, status, mode;
    int events[16];
};

extern "C" void modalTest(ModalProbe* p) {
    SceneState state;
    state.begin(Scene::title, p->save);
    auto& menu = state.controller.menu;
    menu.pendingDialog = p->pending;
    menu.display = 3;
    menu.prompt.spriteStage = SpriteStage::steady;
    state.hasBackup = p->backup;
    state.rewardAvailable = p->available;
    state.rewardClaimed = p->claimed;
    state.rewardPlaying = p->playing;
    state.rewardPage = p->page;
    state.rewardCount = p->count;
    auto out = p->events;
    auto service = [&](Action action, int a = 0, int b = 0) {
        switch (action) {
            case Action::drawText: *out++ = a; break;
            case Action::sound: *out++ = 100 + b; break;
            case Action::confirmSound: *out++ = 200 + b; break;
            case Action::showNotice: *out++ = 300 + a; break;
            case Action::releaseBackup: *out++ = 400; break;
            case Action::freeNotice: *out++ = 401; break;
            case Action::drawWarning: *out++ = 402; break;
            case Action::recordTime: *out++ = 403; break;
            case Action::saveBackup: *out++ = 404; break;
            default: break;
        }
    };
    state.task(0, service);
    state.push(Task(p->task));
    Input controls{{}, 0, uint16_t(p->pressed), bool(p->touched)};
    state.tick(p->result, controls, [](int, spectrobes::Point) { return false; }, service);
    p->task = int(state.tasks.current().handler);
    p->save = menu.prompt.saveState;
    p->backup = state.hasBackup;
    p->claimed = state.rewardClaimed;
    p->page = state.rewardPage;
    p->count = state.rewardCount;
    p->phase = menu.dialog;
    p->choice = menu.choice;
    p->stage = int(menu.prompt.stage);
    p->sprite = int(menu.prompt.spriteStage);
    p->warning = state.warning;
    p->status = state.status;
    p->mode = menu.prompt.mode;
}

struct Probe {
    int phase, choice, page, selection, x, y, ticks, off, hidden;
    int buttons, touch, penX, penY, blend, weights, brightness, stage, sprite;
    int counter, exitSelection, exiting, task, models[9], events[16];
};

extern "C" void dialogTest(Probe* p) {
    SceneState state;
    auto& menu = state.controller.menu;
    auto& d = state.dialog;
    menu.dialog = p->phase;
    menu.choice = p->choice;
    menu.prompt.stage = Menu::Stage(p->stage);
    menu.prompt.spriteStage = SpriteStage(p->sprite);
    menu.prompt.counter = p->counter;
    state.exitSelection = p->exitSelection;
    d.selection = p->selection;
    d.page = p->page;
    d.cursorX = p->x;
    d.cursorY = p->y;
    d.blinkTicks = p->ticks;
    d.blinkOff = p->off;
    d.blend = p->blend;
    d.weights = p->weights;
    d.brightness = p->brightness;
    d.present.fill(p->phase != Dialog::open);
    for (int i = 0; i < 3; ++i) {
        auto& model = menu.prompt.models[i];
        model.hidden = p->models[3*i];
        model.transformMode = p->models[3*i+1];
        model.animationMode = p->models[3*i+2];
    }
    int* out = p->events;
    auto service = [&](Action op, int a = 0, int b = 0) {
        if (op == Action::sound) *out++ = 100+b;
        if (op == Action::drawText) *out++ = a;
        if (op == Action::recordTime) *out++ = 200;
    };
    state.updateDialog({{p->penX,p->penY}, 0, uint16_t(p->buttons), bool(p->touch)}, service);
    p->phase = menu.dialog;
    p->page = d.page;
    p->selection = d.selection;
    p->x = d.cursorX;
    p->y = d.present[Dialog::cursor] ? d.cursorY : 256;
    p->ticks = d.blinkTicks;
    p->off = d.blinkOff;
    p->hidden = d.suppressCursor;
    p->blend = d.blend;
    p->weights = d.weights;
    p->brightness = d.brightness;
    p->stage = int(menu.prompt.stage);
    p->sprite = int(menu.prompt.spriteStage);
    p->counter = menu.prompt.counter;
    p->exitSelection = state.exitSelection;
    p->exiting = state.exitRequested;
    p->task = int(state.tasks.current().handler);
    for (int i = 0; i < 3; ++i) {
        auto& model = menu.prompt.models[i];
        p->models[3*i] = model.hidden;
        p->models[3*i+1] = model.transformMode;
        p->models[3*i+2] = model.animationMode;
    }
}
#endif
} // namespace dialog_test
