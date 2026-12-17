#pragma once

#include "voice_meter.hpp"
#include "awakening.hpp"

namespace spectrobes::excavation {

// Overlay 5, WakeUp step 2 (020A35E4). The phase number shares storage
// with the selection screen, but its meaning changes at the step boundary.
struct VoiceScene {
    enum class Phase : uint16_t {
        entering, ready, listening, dissolve, brighten, reveal, playing,
        delay, waitForTap, naming, switching, returning
    };
    enum class Action {
        checkModes, configure, buildMeter, buildScreen, drawEntry,
        beginCapture, createIndicator, createCounter, uploadFirst, uploadSecond,
        createTimedPrompt, createHint, hintSound, switchSound, cancelSound,
        stopCapture, createHoldPrompt, freeScreen, prepareReveal, loadModel,
        setPose, startAnimation, setupEffects, setupCamera, setupLighting,
        beginReveal, successSound, drawDissolve, resetDisplay, createResult,
        loadResult, setupResult, startMusic, finishAnimation,
        clearLayer, stopMusic, setStep, freeFirst, freeSecond, restoreSelection,
        restoreCursor, createMarker, refreshMode
    };
    using Mode = VoiceChallenge::Mode;
    using Input = Awakening::Input;

    Phase phase = Phase::entering;
    VoiceChallenge challenge;
    Awakening::Record record{};
    uint16_t nextStep = 2, nameIndex = 0, nameVariant = 0;
    uint16_t hintTicks = 0;
    uint8_t successes = 0;
    bool modesUnlocked = false, animationFinished = false;
    bool hintHidden = false, promptHidden = false, indicatorHidden = false;
    int switchX = 12;
    int highlightedVariant = -1;
    uint16_t displayedLevel = 0;

    // Display state in the shadow registers at 02089C10 and 02089C80.
    uint32_t mainControl = 0, subControl = 0;
    uint16_t brightness = 0, blendControl = 0, blend = 0;
    uint16_t scrollLeft = 0, scrollRight = 0;
    uint16_t transition = 0, frame = 0;

    // 020A4E2C treats all four edges as inclusive.
    static int button(Input input) {
        if (!input.touch) return input.b ? 3 : -1;
        const int x = input.x, y = input.y;
        if (x >= 64 && x <= 192 && y >= 154 && y <= 186) return 0;
        if (y >= 160 && y <= 176) {
            if (x >= 2 && x <= 22) return 1;
            if (x >= 36 && x <= 56) return 2;
        }
        if (x >= 222 && x <= 254 && y >= 2 && y <= 34) return 3;
        return -1;
    }

    // 020A59E0. Six frames of screen construction precede the crossfade.
    template<class Run>
    void enter(Run& run) {
        if (transition == 2) {
            if (frame == 6) {
                modesUnlocked = run(Action::checkModes) != 0;
                run(Action::configure);
                run(Action::buildMeter);
                run(Action::buildScreen);
            }
            --frame;
            run(Action::drawEntry);
            if (!frame) transition = 3;
        } else if (transition == 3) {
            blend += 255;
            if ((blend & 255) != 0) return;
            subControl = 0x11510;
            challenge.meter.level = 0;
            blendControl = 0x142;
            blend = 0x808;
            phase = Phase::ready;
            hintTicks = 0;
        }
    }

    template<class Run>
    void beginDissolve(Run& run) {
        run(Action::freeScreen);
        transition = 0;
        subControl = 0x11d10;
        blendControl = 0x1748;
        blend = 0x1000;
    }

    // 020A57B8 and 020A5878. Returning to selection also scrolls two layers.
    template<class Run>
    bool dissolve(bool returning, Run& run) {
        if (transition == 0) {
            blend -= 255;
            if ((blend & 255) == 16) {
                transition = 1;
                frame = 0;
            }
            return false;
        }
        if (transition != 1) return false;
        if (returning) {
            if (scrollRight) {
                scrollLeft += 8;
                scrollRight -= 8;
            }
            if (scrollRight >= 32) return false;
        }
        run(Action::drawDissolve);
        if (++frame < 6) return false;
        run(Action::resetDisplay);
        transition = 2;
        frame = 6;
        return true;
    }

    // 020A49BC
    template<class Run>
    void ready(Input input, Run& run) {
        const int hit = button(input);
        if (hit == 0) {
            phase = Phase::listening;
            run(Action::beginCapture);
            challenge.start();
            indicatorHidden = false;
            run(Action::createIndicator);
            run(Action::createCounter);
            subControl = 0x11710;
            run(Action::uploadFirst);
            if (hintTicks >= 60) hintHidden = true;
            hintTicks = 0;
        } else if (modesUnlocked && hit == 1 + int(challenge.mode)) {
            phase = Phase::switching;
            run(Action::switchSound);
        } else if (hit == 3) {
            beginDissolve(run);
            phase = Phase::returning;
            run(Action::cancelSound);
            challenge.elapsed = 0;
        }
        if (successes < 3 && hintTicks <= 60 && ++hintTicks == 60) {
            hintHidden = false;
            run(Action::createHint);
            run(Action::hintSound);
        }
        displayedLevel = challenge.meter.level = 192;
        if (phase == Phase::listening && challenge.mode == Mode::timed) {
            promptHidden = false;
            run(Action::createTimedPrompt);
        }
    }

    template<class Run>
    void switchMode(Run& run) {
        const bool toTimed = challenge.mode == Mode::sustain;
        switchX += toTimed ? 2 : -2;
        if (switchX != (toTimed ? 46 : 12)) return;
        challenge.mode = toTimed ? Mode::timed : Mode::sustain;
        if (!toTimed) {
            run(Action::createMarker);
            if (challenge.high < 16) run(Action::createMarker);
        }
        run(Action::refreshMode);
        phase = Phase::ready;
    }

    template<class Run>
    void listen(Input input, const VoiceSamples& samples, Run& run) {
        const auto out = challenge.update(samples, button(input) == 0);
        displayedLevel = challenge.meter.level;
        if (challenge.mode == Mode::timed) {
            highlightedVariant = out.stop ? -1 : challenge.meter.variant();
            if (out.success || out.stop) promptHidden = true;
        } else if (out.prompt == VoiceChallenge::Prompt::hide) {
            promptHidden = true;
        } else if (out.prompt != VoiceChallenge::Prompt::none) {
            promptHidden = false;
            run(Action::createHoldPrompt);
        }
        if (out.stop) {
            run(Action::stopCapture);
            challenge.meter.level = 0;
            phase = Phase::ready;
            indicatorHidden = true;
            subControl = 0x11510;
            if (challenge.held) promptHidden = true;
        }
        // 020A4D58 alternates the two 2 KiB uploads every four ticks.
        if (challenge.elapsed % 8 == 4) run(Action::uploadSecond);
        if (challenge.elapsed % 8 == 0) run(Action::uploadFirst);
        if (!out.success) return;
        run(Action::stopCapture);
        challenge.meter.level = challenge.elapsed = 0;
        phase = Phase::dissolve;
        brightness = (brightness & 31) | 0x4000;
        indicatorHidden = true;
        subControl = 0x11510;
        beginDissolve(run);
        run(Action::prepareReveal);
        run(Action::loadModel);
        run(Action::setPose);
        run(Action::startAnimation);
        run(Action::setupEffects);
        run(Action::setupCamera);
        run(Action::successSound);
    }

    template<class Run>
    void tick(Input input, const VoiceSamples& samples, Run&& run) {
        auto& ticks = challenge.elapsed;
        switch (phase) {
        case Phase::entering: enter(run); break;
        case Phase::ready: ready(input, run); break;
        case Phase::listening: listen(input, samples, run); break;
        case Phase::dissolve:
            if ((++ticks & 1) && dissolve(false, run)) {
                phase = Phase::brighten;
                ticks = 0;
            }
            break;
        case Phase::brighten:
            if (!(++ticks & 1)) break;
            brightness &= 0xc01f;
            if ((brightness & 31) < 31) {
                ++brightness;
                break;
            }
            if (successes < 3) ++successes;
            phase = Phase::reveal;
            run(Action::setupLighting);
            run(Action::beginReveal);
            run(Action::createResult);
            run(Action::loadResult);
            break;
        case Phase::reveal:
            brightness &= 0xc01f;
            if (brightness & 31) {
                --brightness;
                break;
            }
            brightness = 0x4000;
            run(Action::setupResult);
            phase = Phase::playing;
            run(Action::startMusic);
            ticks = 0;
            break;
        case Phase::playing:
            ++ticks;
            if (animationFinished) {
                run(Action::finishAnimation);
                phase = Phase::delay;
            }
            break;
        case Phase::delay:
            if (++ticks <= 240) break;
            phase = Phase::naming;
            if (record.flags == 1) {
                phase = Phase::waitForTap;
                mainControl = 0x11918;
            }
            break;
        case Phase::waitForTap:
            if (!input.touch) break;
            phase = Phase::naming;
            mainControl = 0x10118;
            run(Action::clearLayer);
            break;
        case Phase::naming:
            run(Action::stopMusic);
            run(Action::resetDisplay);
            phase = Phase::entering;
            nameIndex = uint16_t(record.id - 500);
            nameVariant = challenge.variant;
            nextStep = 3;
            run(Action::setStep);
            run(Action::freeFirst);
            run(Action::freeSecond);
            break;
        case Phase::switching: switchMode(run); break;
        case Phase::returning:
            if (++ticks < 40 || !dissolve(true, run)) break;
            run(Action::resetDisplay);
            run(Action::beginReveal);
            run(Action::restoreSelection);
            run(Action::restoreCursor);
            // The shared phase halfword now belongs to WakeUp step 1.
            phase = Phase(Awakening::Phase::restoring);
            nextStep = 1;
            run(Action::setStep);
            break;
        }
    }
};

} // namespace spectrobes::excavation
