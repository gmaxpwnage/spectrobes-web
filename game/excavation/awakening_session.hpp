#pragma once

#include "awakening_screen.hpp"
#include "awakening_stage.hpp"
#include "fossil_carousel.hpp"
#include "name_entry.hpp"
#include "scene_update.hpp"
#include "voice_scene.hpp"

namespace spectrobes::excavation {

// WakeUp uses one display and transition state across selection and listening.
// Scene steps change during draw, after the current update has been dispatched.
struct AwakeningSession {
    enum class Event {
        dissolveSelection, loadSelection, buildSelection, buildIcons,
        drawSelectionFrame, checkCapacity, refreshSelection, refreshCursor,
        begin3d, reset3d, drawCameraPath, prepareScene, applyCamera, startListening,
        advanceClips, drawTube, drawMachine, raiseFossil, drawVoice, submit3d
    };
    using Phase = Awakening::Phase;
    using Action = Awakening::Action;
    using Input = FossilCarousel::Input;
    using Inventory = FossilCarousel::Inventory;

    SceneUpdate scenes;
    Transition fade;
    Awakening selection;
    FossilCarousel carousel;
    VoiceScene voice;
    NameEntry naming;
    uint16_t step = 1, bottomBrightness = 0, laserHeading = 0;
    AwakeningStage stage;
    AwakeningScreen screen;
    std::vector<AwakeningSprite> sprites; // As placed when the screen was loaded.
    // The shutter map that is on screen, if one is moving. See Shutters::draw.
    int shutterStep = 0, shutterEdge = 0;
    int32_t fossilY = 0;
    uint16_t descriptor = 0;

    // `bothModes` tells whether the flag AwakeningScreen::bothModesFlag is set.
    explicit AwakeningSession(AwakeningStage::Files files = {}, bool bothModes = false) {
        fade.begin(Scene::wakeUp);
        voice.modesUnlocked = bothModes;
        screen.enter(bothModes);
        voice.mainControl = screen.main.control;
        voice.subControl = screen.sub.control;
        voice.scrollLeft = screen.scrollLeft;
        voice.scrollRight = screen.scrollRight;
        voice.brightness = bottomBrightness = screen.dark;
        stage.files = std::move(files);
        stage.show(MachineStage::carousel);
    }

    // 020A88EC scrolls both layers while blending. The last six frames
    // load in ascending order and are handed to the next screen in reverse.
    template<class Run>
    bool leaveSelection(Run& run) {
        if (voice.scrollRight < 128) {
            voice.scrollLeft -= 8;
            voice.scrollRight += 8;
        }
        if (voice.transition == 0) {
            voice.blend -= 255;
            if ((voice.blend & 255) == 16) {
                voice.transition = 1;
                voice.frame = 0;
            }
        } else if (voice.transition == 1) {
            run(Event::dissolveSelection);
            if (++voice.frame >= 6) {
                voice.transition = 2;
                voice.frame = 6;
                return true;
            }
        }
        return false;
    }

    // 020A89C4 reopens the selection view after cancelling voice input.
    template<class Run>
    void restoreSelection(Run& run) {
        if (voice.transition == 2) {
            if (voice.frame <= 4 && voice.scrollRight < 32) {
                voice.scrollLeft -= 8;
                voice.scrollRight += 8;
            }
            if (voice.frame == 6) {
                run(Event::loadSelection);
                run(Event::buildSelection);
                screen.showSelection(voice.modesUnlocked);
                sprites.clear();
                voice.mainControl = screen.main.control;
                run(Event::buildIcons);
                run(FossilCarousel::Event::refreshLabels);
            }
            --voice.frame;
            run(Event::drawSelectionFrame);
            if (!voice.frame) voice.transition = 3;
        } else if (voice.transition == 3) {
            voice.blend += 255;
            if (voice.blend & 255) return;
            voice.challenge.meter.level = 0;
            selection.phase = run(Event::checkCapacity) ? Phase::selecting : Phase::waiting;
            voice.subControl = 0x11710;
            voice.blendControl = 0x152;
            voice.blend = 0x808;
            run(Event::refreshSelection);
            run(Event::refreshCursor);
        }
    }

    template<class Run>
    void updateSelection(Input input, const Inventory& records, Run& run) {
        using Request = FossilCarousel::Request;
        const Awakening::Input keys{input.cancel, input.tap, input.x, input.y};
        selection.tick(fade, keys, records.data(), records.size(),
                       [&](Action action, unsigned index = 0) -> int {
            switch (action) {
            case Action::updateSelection: {
                const auto request = carousel.input(input, records, voice.successes, run);
                if (request == Request::confirm) selection.phase = Phase::confirming;
                if (request == Request::cancel) {
                    selection.phase = Phase::closing;
                    selection.exitTicks = 0;
                    selection.cancelAnimation = true;
                }
                break;
            }
            case Action::updateCursor:
                carousel.advance(records, run);
                selection.selection = carousel.current;
                break;
            case Action::confirmed:
                fossilY -= 8 * 65536;
                return fossilY < -32 * 65536;
            case Action::finishSelection:
                voice.subControl = 0x11f10;
                voice.transition = 0;
                voice.blendControl = 0x1748;
                voice.blend = 0x1000;
                break;
            case Action::prepared: return leaveSelection(run);
            case Action::restoreCarousel: restoreSelection(run); break;
            case Action::releaseItem: return run(action, index);
            default: return run(action);
            }
            return 0;
        });
    }

    // 020A5B30 waits for bit 1 of the model's animation status. The
    // transition can finish before the model does.
    template<class Run>
    void drawSelection(Run& run) {
        run(Event::begin3d);
        run(Event::reset3d);
        if (stage.part(MachinePart::cameraPath)) run(Event::drawCameraPath);
        run(Event::prepareScene);
        run(Event::applyCamera);
        if (selection.phase == Phase::preparing) {
            laserHeading += 91;
            const auto& path = stage.part(MachinePart::fossilPath);
            if (path && path->finished()) {
                step = voice.nextStep = 2;
                voice.record = selection.selected;
                voice.phase = VoiceScene::Phase::entering;
                run(Event::startListening);
            }
        }
        run(Event::advanceClips);
        run(Event::drawTube);
        if (stage.part(MachinePart::room))
            for (unsigned i = 0; i < 6; ++i) run(Event::drawMachine, i);
        run(Event::submit3d);
    }

    // 020A2ED8
    template<class Run>
    void drawVoice(Run& run) {
        run(Event::begin3d);
        run(Event::reset3d);
        run(Event::prepareScene);
        run(Event::applyCamera);
        laserHeading += 91;
        if (voice.phase == VoiceScene::Phase::brighten) run(Event::raiseFossil);
        run(Event::advanceClips);
        run(Event::drawVoice);
        run(Event::submit3d);
    }

    // The stage and the shutters follow the events before the host sees them.
    void follow(Awakening::Action action) {
        if (action == Awakening::Action::prepareRecord) stage.placeFossil(selection.selected.id);
        if (action == Awakening::Action::prepareSprites) stage.show(MachineStage::opening);
    }
    void follow(VoiceScene::Action action) {
        using Action = VoiceScene::Action;
        using Pose = AwakenedSpectrobe::Pose;
        switch (action) {
        case Action::drawEntry:
        case Action::drawDissolve: moveShutters(voice.frame, 17); break;
        case Action::showRevealLaser: stage.show(MachineStage::reveal, MachinePart::laser); break;
        case Action::hideFossilPath: stage.part(MachinePart::fossilPath).reset(); break;
        case Action::showSetup: stage.show(MachineStage::reveal, MachinePart::setup); break;
        case Action::loadListening:
            screen.showListening(voice.modesUnlocked);
            voice.subControl = screen.sub.control;
            break;
        case Action::loadReveal:
            screen.showReveal();
            sprites = {AwakeningSprite::reveal()};
            voice.mainControl = screen.main.control;
            break;
        case Action::hideSetup: stage.part(MachinePart::setup).reset(); break;
        case Action::hideFossil: stage.fossil.reset(); break;
        case Action::loadSpectrobe: stage.loadSpectrobe(voice.record.id, voice.challenge.variant); break;
        case Action::spectrobeAppears: stage.pose(Pose::appear); break;
        case Action::spectrobeStands: stage.pose(Pose::stand); break;
        case Action::hideMachine: stage.hideMachine(); break;
        case Action::hideLaser: stage.part(MachinePart::laser).reset(); break;
        default: break;
        }
    }
    void follow(NameEntry::Event event) {
        using Event = NameEntry::Event;
        if (event == Event::drawExit) moveShutters(naming.frame, 17);
        if (event == Event::unloadSpectrobe) stage.spectrobe.reset();
        if (event == Event::hideMachine) stage.hideMachine();
        if (event == Event::hideLaser) stage.part(MachinePart::laser).reset();
    }
    void follow(Event event) {
        switch (event) {
        case Event::dissolveSelection:
        case Event::drawSelectionFrame: moveShutters(voice.frame, 18); break;
        case Event::startListening: stage.startListening(); break;
        case Event::raiseFossil: stage.raiseFossil(); break;
        case Event::advanceClips: stage.advance(); break;
        default: break;
        }
    }
    template<class Other>
    void follow(Other) {}

    // Step 3 borrows the name editor and returns to the same carousel.
    template<class Run>
    bool tickNaming(NameKeyboard::Input input, const KeyboardTables& tables,
                    const NameFilter& filter, Run&& host) {
        if (step != 3) return false;
        auto run = [&](auto event, auto... details) {
            follow(event);
            return host(event, details...);
        };
        return scenes.tick(Handler::nameUpdate, [&](Operation op) -> int {
            switch (op) {
            case Operation::tickTasks: fade.tick(voice.brightness, bottomBrightness); break;
            case Operation::atRoot: return fade.tasks.atRoot();
            case Operation::updateName:
                naming.tick(fade.ready, input, tables, filter, run);
                if (naming.returnToSelection) {
                    step = 1;
                    selection.phase = Phase::restoring;
                    voice.transition = naming.transition;
                    voice.frame = naming.frame;
                    voice.scrollLeft = naming.scrollLeft;
                    voice.scrollRight = naming.scrollRight;
                    voice.blend = naming.blend;
                }
                break;
            default: return run(op);
            }
            return 0;
        });
    }

    // Unrecovered services receive a typed event and optional resource index.
    template<class Run>
    bool tick(Input input, const Inventory& records, const VoiceSamples& samples, Run&& host) {
        if (step == 3) return false;
        auto run = [&](auto event, auto... details) {
            follow(event);
            return host(event, details...);
        };
        using Op = Operation;
        return scenes.tick(selectHandler(Scene::wakeUp, step), [&](Op op) -> int {
            switch (op) {
            case Op::tickTasks: fade.tick(voice.brightness, bottomBrightness); break;
            case Op::atRoot: return fade.tasks.atRoot();
            case Op::wakeInput: updateSelection(input, records, run); break;
            case Op::drawWake: drawSelection(run); break;
            case Op::wakeSecondPhase:
                voice.animationFinished = stage.spectrobe && stage.spectrobe->finished();
                voice.tick({input.cancel, input.tap, input.x, input.y}, samples,
                           [&](VoiceScene::Action action) {
                    if (action == VoiceScene::Action::placeSprites) {
                        voice.challenge.configure(descriptor);
                        voice.switchX = 12;
                        sprites = AwakeningSprite::listening(voice.challenge, voice.modesUnlocked);
                    }
                    return run(action);
                });
                step = voice.nextStep;
                if (step == 1) selection.phase = Phase::restoring;
                if (step == 3) {
                    naming = {};
                    naming.fossilId = voice.record.id;
                    naming.recordFlag = voice.record.flags;
                    naming.variant = uint8_t(voice.nameVariant);
                    naming.transition = voice.transition;
                    naming.frame = voice.frame;
                    naming.blend = voice.blend;
                }
                break;
            case Op::drawSecondPhase: drawVoice(run); break;
            default: return run(op);
            }
            return 0;
        });
    }

private:
    void moveShutters(uint16_t frame, int edge) {
        shutterStep = frame;
        shutterEdge = edge;
    }
};

} // namespace spectrobes::excavation
