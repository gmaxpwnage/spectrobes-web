#pragma once

#include "field_ui.hpp"
#include "operations.hpp"
#include <algorithm>

namespace spectrobes::excavation {

struct ScratchState {
    // Only the reset writes are known for these tool-specific work areas.
    struct ToolWork {
        uint16_t tool4Count = 0;
        int16_t tool4Index = -1;
        std::array<uint16_t, 20> tool4Samples{};
        std::array<uint32_t, 2> tool5{};
        uint16_t tool6Counter = 0;
        std::array<uint32_t, 4> tool7{};
        std::array<uint16_t, 3> tool7Parameters{16, 0, 0};
    } work;
    enum class ResultTask : uint32_t { none = 0, animation = 6, acknowledge = 7, leave = 8 };
    ResultTask resultTask = ResultTask::none;
    std::array<uint8_t, 11> spriteFlags{};
    uint16_t resultActive = 0;
    FieldUI ui;
    uint32_t done = 0;
    uint32_t resumeStep = 0;
    uint16_t activeTool = 0;
    uint16_t status = 0;
    uint16_t category = 0;
    uint16_t percent = 0;
    uint16_t result = 0;
    uint16_t selection = 0;
    uint16_t timer = 0;
    uint16_t counter = 0;
    uint32_t toolValue = 0;
    uint32_t step = 0;

    bool special() const { return category == 3 || activeTool == 5; }

    // 020957E0, 02095824, 0209586C replace the current local task.
    template<class Run>
    void enterResult(ResultTask task, Run& run) {
        using Op = Operation;
        if (task == ResultTask::animation) run(Op::prepareStage6);
        step = uint32_t(task);
        resultActive = 1;
        run(Op::popTask);
        resultTask = task;
        run(Op::pushTask);
        if (task == ResultTask::animation) run(Op::setupStage6);
        if (task == ResultTask::acknowledge) run(Op::setupStage7);
    }

    // 02096610, 020965BC, 020965B0. These run after drawing stages 6
    // and 7, so a counter change from this frame is visible immediately.
    template<class Run>
    void tickTasks(Run& run) {
        switch (resultTask) {
        case ResultTask::none:
            run(Operation::tickTasks);
            return;
        case ResultTask::animation:
            if (counter != 9) return;
            timer = 0;
            counter = 2;
            for (auto& flags : spriteFlags) flags |= 2;
            enterResult(ResultTask::acknowledge, run);
            return;
        case ResultTask::acknowledge:
            if (counter != 6 || !(ui.input.tapped || ui.input.pressedA)) return;
            break;
        case ResultTask::leave:
            break;
        }
        resultTask = ResultTask::none;
        run(Operation::popTask);
    }

    template<class Run>
    void showResult(Run& run) {
        if (result == 0) {
            enterResult(ResultTask::animation, run);
        } else {
            timer = counter = 0;
            enterResult(ResultTask::acknowledge, run);
        }
    }

    // 0209F384 and 0209F478. Both dialogs start on Resume.
    template<class Run>
    void openDialog(bool finish, Run& run) {
        resumeStep = step == 3 && !finish ? 2 : step;
        step = finish ? 5 : 4;
        ui.panel.phase = ToolPanel::Phase::hidden;
        ui.dialog = {};
        run(Operation::createDialog);
        run(Operation::createLeft);
        run(Operation::createRight);
        run(Operation::confirmSound);
    }

    template<class Run>
    static void stopToolSounds(Run& run) {
        run(Operation::stopSound1);
        run(Operation::stopSound3);
        run(Operation::stopSound4);
    }

    // 020A09C8. Tools 4–8 own extra state and have individual resource
    // callbacks. Stop the old one before changing the active tool index.
    template<class Run>
    void selectTool(uint16_t tool, Run& run) {
        using Op = Operation;
        stopToolSounds(run);
        if (activeTool >= 4 && activeTool <= 8) run(Op::stopTool);
        activeTool = tool;
        ui.locked = false;
        ui.toolState = 0;
        switch (tool) {
        case 4:
            work.tool4Count = 0;
            work.tool4Index = -1;
            work.tool4Samples.fill(0);
            break;
        case 5: work.tool5.fill(0); break;
        case 6: ui.toolTimer = work.tool6Counter = 0; break;
        case 7:
            work.tool7.fill(0);
            work.tool7Parameters = {16, 0, 0};
            break;
        }
        if (tool >= 4 && tool <= 8) run(Op::startTool);
        ui.highlight(tool);
        run(Op::showRemaining);
        run(Op::updateToolIcon);
        run(Op::confirmSound);
        run(Op::refreshTools);
    }

    // 020A06A4. The exit shortcut also works during the introduction.
    template<class Run>
    void handleToolbar(Run& run) {
        using Op = Operation;
        if (ui.locked) return;
        const int button = ui.input.toolbarButton();
        if (button < 0) return;
        if (button == 5) {
            if (status == 15 || percent == 100) return;
        } else if (!run(Op::introDone)) return;
        if (button >= 1 && button <= 3) {
            selectTool(ui.tools[button - 1], run);
            return;
        }
        if (button == 4 && !ui.canFinish) return;
        stopToolSounds(run);
        if (button == 0) {
            resumeStep = step;
            step = 3;
            ui.panel.phase = ToolPanel::Phase::opening;
            ui.panel.ticks = 22;
            ui.panel.cursor = -1;
            ui.displayControl |= 0x1f00;
            run(Op::confirmSound);
        } else {
            ui.toolState = ui.toolTimer = 0;
            openDialog(button == 4, run);
        }
    }

    template<class Run>
    void notify(Run& run) {
        if (ui.notificationPending && !ui.notificationShown) {
            ui.notificationShown = true;
            run(Operation::showNotification);
        }
    }

    // 0209D86C. Input eligibility uses the step from the start of this update.
    template<class Run>
    void updateField(Run& run) {
        if (!ui.ready) return;
        const bool allowInput = step != 8;
        notify(run);
        ui.clock.advance();
        if (ui.clock.running) run(Operation::drawClock);
        run(Operation::updateHud);
        if (allowInput) handleToolbar(run);
        ui.angle += 256;
        run(Operation::rotateBackground);
        run(Operation::updateSprites);
    }

    // 020A02C4. Resolve the previous drag before processing a new tap.
    template<class Run>
    void panelInput(Run& run) {
        using Phase = ToolPanel::Phase;
        auto& panel = ui.panel;
        const auto& input = ui.input;
        if (panel.cursor != -1 && input.released) {
            panel.phase = Phase::active;
            const int slot = DigInput::panelButton(input.releaseX, input.releaseY) - 1;
            const int tool = panel.cursor - 6;
            if (tool >= 0 && tool < 9 && slot >= 0 && slot < 3 &&
                std::find(ui.tools.begin(), ui.tools.end(), tool) == ui.tools.end()) {
                ui.tools[slot] = uint16_t(tool);
                run(Operation::confirmSound);
                ui.highlight(activeTool);
            }
        }
        if (!input.tapped) return;
        panel.cursor = int16_t(DigInput::panelButton(input.x, input.y));
        if (panel.cursor == 0) {
            run(Operation::refreshTools);
            panel.phase = Phase::closing;
            panel.ticks = 22;
            run(Operation::confirmSound);
        } else if (panel.cursor >= 1 && panel.cursor <= 3) {
            selectTool(ui.tools[panel.cursor - 1], run);
        } else if (panel.cursor == 5) {
            ui.displayControl &= ~0x400u;
            panel.hide();
            openDialog(false, run);
        } else if (panel.cursor >= 6) {
            const uint16_t tool = panel.cursor - 6;
            if (!panel.remaining[tool]) {
                panel.cursor = -1;
                return;
            }
            selectTool(tool, run);
            panel.phase = Phase::dragging;
            run(Operation::startDrag);
        }
    }

    // 0209D734. The clock continues while the tool panel is open.
    template<class Run>
    void updateToolPanel(Run& run) {
        using Phase = ToolPanel::Phase;
        ui.clock.advance();
        if (ui.clock.running) run(Operation::drawClock);
        run(Operation::updateHud);
        notify(run);
        auto& panel = ui.panel;
        switch (panel.phase) {
        case Phase::opening:
            if (panel.slide(-8)) {
                panel.phase = Phase::active;
                panel.cursor = -1;
            }
            break;
        case Phase::dragging:
            panel.dragX = ui.input.released ? -64 : ui.input.x;
            panel.dragY = ui.input.released ? -64 : ui.input.y;
            [[fallthrough]];
        case Phase::active:
            panelInput(run);
            break;
        case Phase::closing:
            if (panel.slide(8)) {
                panel.phase = Phase::hidden;
                step = resumeStep;
                ui.displayControl &= ~0x400u;
            }
            break;
        case Phase::hidden: break;
        }
        run(Operation::updateSprites);
    }

    template<class Run>
    void updateDialog(bool finish, Run& run) {
        using Op = Operation;
        run(Op::updateHud);
        run(Op::updateSprites);
        if (!ui.dialog.accepted(ui.input)) {
            if (ui.dialog.highlightChanged) run(Op::moveSound);
            return;
        }
        run(Op::confirmSound);
        if (ui.dialog.choice == 0) {
            step = resumeStep;
            ui.dialog.hide();
            ui.dialogState = 0;
        } else if (!finish) {
            enterResult(ResultTask::leave, run);
        } else {
            if (percent < 95) run(Op::handleStatus15);
            else if (percent != 100) run(Op::finishSpecial);
            else run(Op::finishNormal);
            ui.dialog.hide();
            showResult(run);
        }
    }

    // 020961E8. The status-15 path takes precedence over a simultaneous
    // 100% reading. Keep the final draw even when a transition starts.
    template<class Run>
    void updateDigging(Run& run) {
        using Op = Operation;
        toolValue = run(activeTool == 7 ? Op::readTool7 : Op::readTool);
        updateField(run);
        if (status == 15) {
            run(Op::handleStatus15);
            timer = counter = 0;
            enterResult(ResultTask::acknowledge, run);
            if (!special()) run(Op::updateResult);
        }
        if (percent == 100 && status != 15) {
            selection = 0;
            run(special() || status != 0 ? Op::finishSpecial : Op::finishNormal);
            showResult(run);
        }
        run(Op::drawDigging);
    }
};

} // namespace spectrobes::excavation
