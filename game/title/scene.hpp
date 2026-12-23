#pragma once

#include "../graphics/brightness.hpp"
#include "../core/scene_manager.hpp"
#include "controller.hpp"
#include "backup.hpp"
#include "intro.hpp"
#include "dialog.hpp"
#include "options.hpp"

namespace spectrobes::title {

enum class Scene { copyright, title, titleMenu };
enum class Handler { none, copyright, title, titleMenu, update, close };

// 02098A18, 02098A98, 02098A58
constexpr Handler route(Scene scene, uint32_t step) {
    if (step == shutdownStep || step == 2) return Handler::close;
    if (step == 1) return Handler::update;
    if (step != 0) return Handler::none;
    switch (scene) {
        case Scene::copyright: return Handler::copyright;
        case Scene::title: return Handler::title;
        case Scene::titleMenu: return Handler::titleMenu;
    }
    return Handler::none;
}

enum class Task {
    idle, begin, fadeOut, fadeIn, check, logos, drawLogo, clearLogo,
    warning, title, firstCheck, secondCheck, readSave,
    waitWrite, checkAlternate, reward, rewardMessage, waitBackup, waitGain
};

struct SceneState {
    using Stage = Menu::Stage;
    SceneStack<Task, Scene> tasks{Task::idle};
    Controller controller;
    Intro intro;
    Dialog dialog;
    Options options;
    bool rewardAvailable = false, rewardClaimed = false, rewardPlaying = false;
    uint8_t rewardPage = 0, rewardCount = 0;
    uint16_t exitSelection = 0;
    uint16_t top = 0x401f, bottom = 0x401f;
    int logo = 0, status = 0;
    static constexpr int stopped = 99; // the result of every job once a message told to turn the power off
    bool warning = false, exitRequested = false, exitReady = false;
    bool hasSave = false, hasBackup = false, backupNeedsPrompt = false;
    uint8_t lastRequest = 0;
    uint16_t scroll = 0;
    std::array<int32_t, 2> arrows{};
    std::array<int32_t, 3> labels{}, labelX{};

    void inspectBackup(const BackupRoster& roster, const BackupRoster::Names& names) {
        backupNeedsPrompt = roster.needsPrompt(names);
    }

    void push(Task task) { tasks.push({0, task, tasks.current().context}); }

    // 020992AC and 02098D7C. The bottom task survives until shutdown.
    void begin(Scene scene, uint16_t saveState) {
        *this = SceneState{};
        tasks.push({0, Task::fadeOut, scene});
        push(Task::begin);
        auto& menu = controller.menu;
        menu.menuEntry = scene == Scene::titleMenu;
        menu.page = menu.requestedPage = menu.menuEntry ? 1 : 0;
        menu.itemCount = menu.counts[menu.page];
        menu.prompt.stage = Stage::hold;
        menu.prompt.spriteStage = SpriteStage::load;
        menu.prompt.saveState = saveState;
        menu.prompt.target.fill(3);
        menu.blend = 0xc4;
        if (scene == Scene::copyright) menu.prompt.remaining = 10000;
    }

    // Check results are supplied by the asynchronous save services.
    template<class Service>
    void task(int result, Service& service) {
        const Task active = tasks.current().handler;
        auto& menu = controller.menu;
        switch (active) {
            case Task::begin:
                tasks.pop();
                if (tasks.current().context == Scene::copyright) {
                    service(Action::resetCheck);
                    push(Task::check);
                    push(Task::fadeIn);
                } else push(Task::title);
                break;
            case Task::fadeOut:
                if (fadeScreens(top, bottom, 31)) tasks.pop();
                break;
            case Task::fadeIn:
                if (fadeScreens(top, bottom, 0)) {
                    tasks.pop();
                    if (!menu.menuEntry) startReveal();
                    else if (menu.pendingDialog) notice(service);
                }
                break;
            case Task::check: check(result, service); break;
            case Task::logos: advanceLogo(); break;
            case Task::drawLogo:
                service(Action::drawLogo, logo);
                tasks.pop();
                break;
            case Task::clearLogo:
                service(Action::clearLogo);
                tasks.pop();
                break;
            case Task::warning:
                status = result;
                if (!status) service(Action::drawWarning);
                else if (status == 1) {
                    service(Action::sound, 1, 8);
                    tasks.pop();
                    service(Action::closeWarning);
                } else if (status == 2 || status == 3) {
                    warning = true;
                    service(Action::showNotice, 13);
                }
                break;
            case Task::firstCheck:
            case Task::secondCheck:
            case Task::readSave: titleCheck(result, active, service); break;
            case Task::idle:
            case Task::waitWrite:
            case Task::checkAlternate:
            case Task::reward:
            case Task::rewardMessage:
            case Task::waitBackup:
            case Task::waitGain:
            case Task::title: break;
        }
    }

    // 0209A0E4. Requests made by a handler take effect next frame.
    template<class Service>
    void requests(Service& service) {
        auto& menu = controller.menu;
        if (lastRequest != menu.request) {
            lastRequest = menu.request;
            if (lastRequest == 1) {
                service(Action::resetCheck);
                push(menu.menuEntry ? Task::secondCheck : Task::firstCheck);
            } else if (lastRequest == 2) {
                if (menu.menuEntry) startReveal();
                else push(Task::fadeIn);
            }
        }
        menu.page = menu.requestedPage;
    }

    // 0209A088. The sprite task precedes model input, which means a
    // prompt that becomes ready can accept a touch on that same frame.
    template<class HitTest, class Service>
    void tick(int result, Input controls, HitTest hit, Service& service) {
        const auto active = tasks.current().handler;
        const bool modal = active == Task::waitWrite || active == Task::checkAlternate ||
                           active == Task::reward || active == Task::rewardMessage ||
                           active == Task::waitBackup || active == Task::waitGain;
        if (active != Task::title && !modal) {
            task(result, service);
            return;
        }
        if (!modal) requests(service);
        display(service);
        sprites(service);
        auto invoke = [&](Action action, int a = 0, int b = 0) {
            if (action == Action::timeout) tasks.pop();
            else if (action == Action::fadeIn) push(Task::fadeIn);
            else service(action, a, b);
        };
        controller.tick(controls, {&arrows[0], &arrows[1]}, hit, invoke);
        if (modal) {
            updateModal(active, result, controls, service);
            return;
        }
        updateDialog(controls, service);
        auto updateOptions = [&](Action action, int a = 0, int b = 0) {
            service(action, a, b);
            if (action == Action::saveGain) push(Task::waitGain);
        };
        options.tick(controller.menu, controls, updateOptions);
        if (exitRequested && exitReady) tasks.pop();
    }

    // 0209CD54. A newly pushed task runs on the next frame.
    template<class Service>
    void updateDialog(Input controls, Service& service) {
        auto& menu = controller.menu;
        if (menu.dialog == Dialog::write) {
            menu.dialog = Dialog::idle;
            menu.prompt.stage = Stage::hold;
            service(Action::prepareWrite);
            service(Action::beginWrite);
            dialog.present[Dialog::banner] = dialog.present[Dialog::detail] = true;
            push(Task::waitWrite);
            if (menu.choice == 2) {
                service(Action::replaceNotice);
                dialog.present[Dialog::notice] = false;
            }
            exitRequested = true;
            exitSelection = menu.prompt.counter = 0;
        } else if (menu.dialog == Dialog::alternate) {
            service(Action::prepareReward);
            dialog.present[Dialog::frame] = dialog.present[Dialog::panel] = true;
            dialog.present[Dialog::notice] = true;
            dialog.draw(4, false, service);
            service(Action::resetCheck);
            push(Task::checkAlternate);
            menu.dialog = Dialog::idle;
        } else dialog.tick(menu, controls, service);
    }

    // 020A10A8. The sprite callbacks use the byte at B18 independently
    // of the main handler at 1C84.
    template<class Service>
    void sprites(Service& service) {
        auto& menu = controller.menu;
        auto& prompt = menu.prompt;
        service(Action::updateSprites);
        switch (prompt.spriteStage) {
            case SpriteStage::load:
                service(Action::loadSprites);
                prompt.spriteStage = SpriteStage::steady;
                menu.request = 1;
                break;
            case SpriteStage::show:
                for (int i = 0; i < menu.itemCount && i < 3; ++i) labels[i] = 182 << 16;
                if (menu.itemCount > 1) arrows.fill(182 << 16);
                else if (menu.page != 2) arrows.fill(256 << 16);
                prompt.current.fill(0);
                prompt.target = {0, 3, 3};
                prompt.spriteStage = SpriteStage::steady;
                prompt.stage = Stage::input;
                break;
            case SpriteStage::intro:
                if (intro.tick(menu, service)) {
                    prompt.spriteStage = SpriteStage::steady;
                    if (menu.pendingDialog) notice(service);
                }
                break;
            case SpriteStage::hide: labels.fill(256 << 16); break;
            case SpriteStage::idle: break;
            case SpriteStage::steady:
                if (menu.page == 2) service(Action::updateLabels);
                break;
            case SpriteStage::slide: slideLabels(); break;
            case SpriteStage::restore:
                for (int i = 0; i < menu.itemCount && i < 3; ++i) {
                    labelX[i] = (128 + i*228) * 65536;
                    labels[i] = 256 << 16;
                }
                service(Action::restoreSprites);
                if (menu.page == 2) menu.options = Options::open;
                prompt.spriteStage = SpriteStage::show;
                break;
            case SpriteStage::dispose: service(Action::disposeSprites); break;
        }
    }

private:
    void leaveMenu() {
        controller.menu.prompt.stage = Stage::startExit;
        controller.menu.prompt.spriteStage = SpriteStage::dispose;
    }

    // 0209B408 and 0209A9EC share the wait, error and cleanup paths.
    template<class Service>
    void finishWrite(bool backup, Service& service) {
        auto& menu = controller.menu;
        if (!status) {
            service(Action::drawWarning);
        } else if (status == 1) {
            if (!backup && menu.pendingDialog) {
                service(Action::blockEffectInput, 0);
                menu.prepareModels(false);
                menu.prompt.mode = 2;
                service(Action::setMode, 2);
                menu.prompt.stage = Stage::grow;
                service(Action::setupDefault);
                dialog.dismiss(service);
                for (auto sprite : {Dialog::banner, Dialog::notice, Dialog::detail}) {
                    if (dialog.present[sprite]) service(Action::removeDialogSprite, sprite);
                    dialog.present[sprite] = false;
                }
                dialog.restoreBlend();
            } else leaveMenu();
            service(Action::sound, 1, 8);
            service(Action::freeNotice);
            tasks.pop();
        } else if (status == 2 || status == 3) {
            warning = true;
            service(Action::showNotice, 12);
        }
    }

    // 0209A1B4. The alternate choice can grant a one-time item if
    // the save has reached state 3 and event 169 is available.
    template<class Service>
    void checkAlternate(Service& service) {
        auto& menu = controller.menu;
        if (status == 1) {
            service(Action::sound, 1, 7);
            tasks.pop();
            if (menu.prompt.saveState == 3 && !rewardClaimed && rewardAvailable) {
                rewardClaimed = true;
                dialog.draw(15, false, service);
                push(Task::reward);
            } else menu.prompt.saveState = 5;
            if (dialog.present[Dialog::notice]) {
                service(Action::removeDialogSprite, Dialog::notice);
                dialog.present[Dialog::notice] = false;
            }
            if (menu.prompt.saveState != 3 && hasBackup) {
                service(Action::releaseBackup);
                hasBackup = false;
            }
            if (menu.prompt.saveState == 5 || menu.prompt.saveState == 1) leaveMenu();
        } else if (status == 2) {
            warning = false;
            service(Action::showNotice, 12);
        } else if (status == 3) {
            tasks.pop();
            menu.dialog = Dialog::close;
            menu.choice = 2;
        }
    }

    // 0209A42C, 0209A630 and 0209A78C
    template<class Service>
    void updateModal(Task active, int result, Input input, Service& service) {
        if (active == Task::waitGain) {
            status = result;
            if (status == 1) {
                tasks.pop();
                service(Action::restoreMenu);
            } else if (status == 2 || status == 3) {
                warning = true;
                service(Action::showNotice, 12);
                controller.menu.prompt.stage = Stage::hold;
            }
        } else if (active == Task::waitWrite || active == Task::waitBackup) {
            status = result;
            finishWrite(active == Task::waitBackup, service);
        } else if (active == Task::checkAlternate) {
            status = result;
            checkAlternate(service);
        } else if (active == Task::reward) {
            if (!(input.pressed & 1) && !input.touched) return;
            service(Action::prepareTextBuffers);
            tasks.pop();
            if (controller.menu.prompt.saveState == 3) {
                service(Action::grantReward, 34);
                if (++rewardCount > 99) rewardCount = 99;
                service(Action::stopSound, 0);
                service(Action::confirmSound, 0, 49);
            }
            rewardPage = 0;
            push(Task::rewardMessage);
            dialog.draw(16, false, service);
        } else if (!rewardPlaying) {
            service(Action::confirmSound, 0, 25);
            if (!(input.pressed & 1) && !input.touched) return;
            if (!rewardPage) {
                rewardPage = 1;
                dialog.draw(17, false, service);
            } else if (rewardPage == 1) {
                tasks.pop();
                controller.menu.dialog = Dialog::idle;
                controller.menu.prompt.stage = Stage::hold;
                service(Action::prepareWrite, 1);
                dialog.draw(4, false, service);
                service(Action::recordTime);
                service(Action::saveBackup, 128, 1);
                push(Task::waitBackup);
            }
        }
    }

    // 020A158C. Label positions use 16 fractional bits.
    void slideLabels() {
        const int count = controller.menu.itemCount;
        auto& input = controller.input;
        if (input.motion == MenuInput::Motion::turning && count > 0 && count <= 3) {
            const int ticks = 65536 / count / 1820;
            const int delta = (228 / ticks) * input.speed * input.direction * 65536;
            const int width = count * 228 * 65536;
            const int left = (128 - (count / 2) * 228) * 65536;
            const int right = (128 + (count / 2) * 228) * 65536;
            for (int i = 0; i < count; ++i) {
                auto& x = labelX[i];
                x += delta;
                if (x <= left) x += width;
                else if (x >= right) x -= width;
            }
        }
        input.backX = input.backY = 256 << 16;
    }

    void startReveal() {
        auto& menu = controller.menu;
        menu.request = 3;
        menu.display = 1;
        menu.prompt.stage = Stage::reveal;
    }

    template<class Service>
    void notice(Service& service) {
        if (status == 2) service(Action::showNotice, 12);
        if (status == 3) {
            controller.menu.dialog = 6;
            controller.menu.choice = 2;
        }
    }

    // 02099654, 02099710
    template<class Service>
    void check(int result, Service& service) {
        status = result;
        if (status == 2) {
            service(Action::clearPalettes);
            warning = false;
            service(Action::showNotice, 13);
        } else if (status == 1 || status == 3 || status == 4) {
            tasks.pop();
            push(Task::logos);
            push(Task::fadeIn);
            push(Task::drawLogo);
            push(Task::clearLogo);
            push(Task::fadeOut);
            if (status != 1) {
                service(Action::prepareWarning);
                push(Task::warning);
            }
        }
    }

    // 02099DE0. Check the old time so crossing zero costs one tick.
    void advanceLogo() {
        auto& remaining = controller.menu.prompt.remaining;
        if (remaining > 0) remaining -= 167;
        else if (++logo >= 3) tasks.pop();
        else {
            remaining = 10000;
            push(Task::fadeIn);
            push(Task::drawLogo);
            push(Task::fadeOut);
        }
    }

    // 0209AAB4, 0209AB80 and 0209ACB4. The last check supplies
    // hasSave. The backup service supplies the roster if it is available.
    template<class Service>
    void titleCheck(int result, Task active, Service& service) {
        status = result;
        if (status == 1 && active != Task::readSave) {
            tasks.pop();
            service(Action::resetCheck);
            push(active == Task::firstCheck ? Task::secondCheck : Task::readSave);
            return;
        }
        if (status < 1 || status > 3) return;
        auto& menu = controller.menu;
        tasks.pop();
        menu.prompt.stage = Stage::initialize;
        if (status != 1) {
            if (active != Task::secondCheck || status == 2) warning = false;
            menu.pendingDialog = true;
        }
        menu.prompt.alternate = status == 1 && hasSave;
        if (menu.prompt.alternate) {
            if (hasBackup) service(Action::releaseBackup);
            hasBackup = false;
            menu.firstAction = Stage::firstChoice;
            menu.counts[0] = 3;
            menu.returnFlag = 2;
            if (!menu.menuEntry && !menu.prompt.saveState) menu.prompt.saveState = 5;
        } else {
            backupNeedsPrompt = false;
            if (status == 1 && hasBackup) service(Action::validateBackup);
            menu.firstAction = backupNeedsPrompt ? Stage::thirdChoice : Stage::startExit;
            menu.counts[0] = 2;
            menu.returnFlag = status == 1 && menu.menuEntry ? 2 : 0;
            menu.prompt.saveState = 5;
        }
        menu.itemCount = menu.counts[menu.page];
    }

    // 020A0498
    template<class Service>
    void display(Service& service) {
        auto& menu = controller.menu;
        switch (menu.display) {
            case 0:
                service(Action::loadBackground, menu.menuEntry);
                menu.display = 3;
                break;
            case 1:
                service(Action::scroll, scroll / 2);
                scroll = (scroll + 1) % 512;
                break;
            case 2:
                bottom = stepBrightness(bottom, 31);
                service(Action::updateEffect);
                if (controller.effect.complete && (bottom & 31) == 31) {
                    top |= 31;
                    tasks.pop();
                    menu.display = 4;
                    exitRequested = true;
                    exitSelection = menu.prompt.counter;
                }
                break;
        }
    }
};

} // namespace spectrobes::title
