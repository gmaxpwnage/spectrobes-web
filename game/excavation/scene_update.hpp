#pragma once

#include "scenes.hpp"
#include "scratch.hpp"

namespace spectrobes::excavation {

struct SceneUpdate {
    ScratchState scratch;
    uint32_t wakeOrNameDone = 0;

    template<class Run>
    void updateScratch(Handler handler, Run& run) {
        using Op = Operation;
        // Scratch handlers follow the overlay's step table. A menu opened
        // this frame must resume the dispatched step, even after a restore.
        scratch.step = uint32_t(handler) - uint32_t(Handler::startScratch);
        // Stages 6 and 7 update their graphics before advancing local tasks.
        if (handler != Handler::scratch6 && handler != Handler::scratch7)
            scratch.tickTasks(run);
        switch (handler) {
        case Handler::scratchIntro:
            run(Op::drawIntro);
            if (run(Op::introDone)) {
                run(Op::enterDigging);
                scratch.step = 2;
            }
            scratch.updateField(run);
            return;
        case Handler::digging:
            scratch.updateDigging(run);
            return;
        case Handler::toolPanel:
            run(scratch.resumeStep == 2 ? Op::drawDigging : Op::drawIntro);
            scratch.updateToolPanel(run);
            return;
        case Handler::confirmExit: scratch.updateDialog(false, run); break;
        case Handler::confirmFinish: scratch.updateDialog(true, run); break;
        case Handler::scratch6:
            run(Op::updateHud);
            scratch.result.showFind(scratch.confirmed(), run);
            run(Op::updateSprites);
            break;
        case Handler::scratch7:
            run(Op::updateHud);
            scratch.result.showSummary(run);
            run(Op::updateSprites);
            break;
        case Handler::scratch8: run(Op::stage8); break;
        default: return;
        }
        run(Op::drawOverlay);
        if (handler == Handler::scratch6 || handler == Handler::scratch7)
            scratch.tickTasks(run);
        if (handler == Handler::scratch7 || handler == Handler::scratch8) {
            if (run(Op::atRoot)) scratch.done = 1;
            if (scratch.done == 1) run(Op::returnToCaller);
        }
    }

    template<class Run>
    void updateWakeOrName(Handler handler, Run& run) {
        using Op = Operation;
        run(Op::tickTasks);
        Operation destination;
        switch (handler) {
        case Handler::wakeUp1:
            run(Op::wakeInput);
            run(Op::drawWake);
            destination = Op::returnToCaller;
            break;
        case Handler::wakeUp2:
            run(Op::wakeSecondPhase);
            run(Op::drawSecondPhase);
            return;
        case Handler::nameUpdate:
            run(Op::updateName);
            run(Op::drawName);
            destination = Op::goToOverlay7;
            break;
        case Handler::wifiNameUpdate:
            run(Op::updateWifiName);
            destination = Op::goToWireless;
            break;
        default: return;
        }
        if (run(Op::atRoot)) wakeOrNameDone = 1;
        if (wakeOrNameDone == 1) run(destination);
    }

    // Unlike scene entry and teardown, all twelve updates have the same
    // frame boundaries. The platform owns display buffers and submission.
    template<class Run>
    bool tick(Handler handler, Run&& run) {
        using Op = Operation;
        const bool digging = handler >= Handler::scratchIntro && handler <= Handler::scratch8;
        if (!digging && handler != Handler::wakeUp1 && handler != Handler::wakeUp2 &&
            handler != Handler::nameUpdate && handler != Handler::wifiNameUpdate) return false;
        run(Op::beginFrame);
        if (!digging) run(Op::prepareSprites);
        run(Op::clearBuffer);
        if (digging) updateScratch(handler, run);
        else updateWakeOrName(handler, run);
        run(Op::submit);
        run(Op::flush);
        run(Op::endFrame);
        return true;
    }
};

} // namespace spectrobes::excavation
