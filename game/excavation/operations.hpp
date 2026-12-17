#pragma once

namespace spectrobes::excavation {

// The update functions call these subsystems synchronously. A callback
// can change scene state before the next branch (for example, a fade
// can finish or a tool can expose the last pixel).
enum class Operation {
    beginFrame, prepareSprites, clearBuffer, tickTasks, atRoot,
    drawIntro, introDone, enterDigging, readTool, readTool7, updateHud,
    handleStatus15, setupStage7, updateResult, finishSpecial, finishNormal,
    setupStage6, drawDigging, startTool, startDrag, updateSprites, stage6, stage7, stage8,
    drawOverlay, returnToCaller, wakeInput, drawWake, wakeSecondPhase,
    drawSecondPhase, updateName, drawName, updateWifiName, goToOverlay7,
    goToWireless, submit, flush, endFrame, prepareStage6, popTask, pushTask,
    showNotification, stopSound1, stopSound3, stopSound4, confirmSound,
    moveSound, stopTool, refreshTools, createDialog, createLeft, createRight,
    drawClock, rotateBackground, showRemaining, updateToolIcon
};

} // namespace spectrobes::excavation
