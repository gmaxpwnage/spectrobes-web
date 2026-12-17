#pragma once

#include "../name_filter.hpp"
#include "name_keyboard.hpp"

namespace spectrobes::excavation {

// 020AA54C and 020AA430 share an editor but commit to different destinations.
struct NameEntry {
    enum class Kind : uint16_t { awakened, rename, wireless };
    enum class Phase : uint16_t { entering, editing, rejected, result, leaving, cancel, closed = 0xffff };
    enum class Event {
        initialize, loadGraphics, drawEntry, finishEntry, showError, clearError,
        saveRecord, registerFirst, registerSecond, setFlag, clearLayer, resetEditor,
        loadBackdrop, drawExit, resetDisplay, unloadModel, restoreSelection,
        releaseResources, returnToSelection, finish, showInfo, hideInfo
    };
    Kind kind = Kind::awakened;
    Phase phase = Phase::entering;
    NameKeyboard keyboard;
    bool returnToSelection = false;
    NameKeyboard::Text saved{};
    uint16_t ticks = 0, wirelessResult = 0;
    uint16_t transition = 0, frame = 0, blend = 0, blendControl = 0;
    uint16_t scrollLeft = 0, scrollRight = 0;
    uint32_t mainControl = 0, subControl = 0;
    uint16_t fossilId = 0, recordFlag = 0, info = 0, infoAvailable = 0;
    uint8_t category = 0, variant = 0, registrationId = 0, registrationVariant = 0;

    template<class Run>
    void enter(Run& run) {
        if (transition == 2) {
            if (frame == 6) {
                keyboard.page = 1;
                keyboard.shift = keyboard.column = keyboard.row = info = 0;
                run(Event::initialize);
                run(Event::loadGraphics);
            }
            --frame;
            run(Event::drawEntry);
            if (!frame) {
                transition = 3;
                run(Event::finishEntry);
            }
        } else if (transition == 3) {
            blend += 255;
            if ((blend & 255) == 0) {
                phase = Phase::editing;
                blendControl = 0;
                subControl = 0x11710;
            }
        }
    }

    template<class Run>
    void close(Run& run) {
        run(Event::finish);
        phase = Phase::closed;
        if (kind == Kind::wireless) wirelessResult = 1;
    }

    template<class Run>
    void submit(const NameFilter& filter, Run& run) {
        if (filter.rejects(keyboard.text)) {
            run(Event::showError);
            phase = Phase::rejected;
            return;
        }
        run(NameKeyboard::Sound::accept);
        if (kind == Kind::wireless) {
            for (std::size_t i = 0; i < saved.size(); ++i) {
                saved[i] = keyboard.text[i];
                if (saved[i] == NameKeyboard::end) break;
            }
            close(run);
            return;
        }
        // Both local paths copy the full configured field and its terminator.
        std::copy_n(keyboard.text.begin(), std::min<std::size_t>(keyboard.limit + 1, saved.size()),
                    saved.begin());
        if (kind == Kind::rename) {
            close(run);
            return;
        }
        run(Event::saveRecord);
        if (recordFlag == 1) {
            registrationId = uint8_t(fossilId - 500 + (category ? 200 : 100));
            registrationVariant = uint8_t(variant + 1);
            run(Event::registerFirst);
            run(Event::registerSecond);
        }
        run(Event::setFlag);
        run(Event::clearLayer);
        run(Event::resetEditor);
        phase = Phase::result;
        transition = 0;
        mainControl = 0x10118;
        subControl = 0x11f10;
        scrollLeft = uint16_t(-160);
        scrollRight = 160;
        blendControl = 0x1248;
        blend = 0x1000;
    }

    // 020AED24 starts the six-frame wipe at 32 pixels remaining.
    template<class Run>
    void leave(Run& run) {
        mainControl = 0x10718;
        if (transition == 0) {
            blend -= 255;
            if ((blend & 255) == 16) {
                transition = 1;
                frame = 0;
            }
            return;
        }
        if (transition != 1) return;
        if (scrollRight) {
            scrollLeft += 8;
            scrollRight -= 8;
        }
        if (scrollRight > 32) return;
        run(Event::drawExit);
        if (++frame < 6) return;
        run(Event::resetDisplay);
        transition = 2;
        frame = 6;
        run(Event::unloadModel);
        run(Event::restoreSelection);
        run(Event::releaseResources);
        run(Event::resetDisplay);
        returnToSelection = true;
        run(Event::returnToSelection);
    }

    template<class Run>
    void tick(bool ready, NameKeyboard::Input input, const KeyboardTables& tables,
              const NameFilter& filter, Run&& run) {
        if (!ready) return;
        switch (phase) {
        case Phase::entering:
            if (kind != Kind::wireless) enter(run);
            break;
        case Phase::editing: {
            // 020AC994 only shows the shoulder-button info panel on rename.
            if (kind == Kind::rename && info != 2 && (infoAvailable & 0x78)) {
                if ((input.held & 0x300) && info == 0) {
                    run(Event::showInfo);
                    info = 1;
                } else if (!(input.held & 0x300) && info == 1) {
                    run(Event::hideInfo);
                    info = 0;
                }
            }
            const auto result = keyboard.tick(tables, input, kind != Kind::awakened, run);
            if (result == NameKeyboard::Result::submit) submit(filter, run);
            if (result == NameKeyboard::Result::cancel) {
                phase = Phase::cancel;
                ticks = 0;
            }
            break;
        }
        case Phase::rejected:
            if (input.tap || (input.pressed & NameKeyboard::a)) {
                run(Event::clearError);
                phase = Phase::editing;
            }
            break;
        case Phase::result:
            if (kind != Kind::wireless) {
                run(Event::loadBackdrop);
                phase = Phase::leaving;
            }
            break;
        case Phase::leaving:
            if (kind != Kind::wireless) leave(run);
            break;
        case Phase::cancel:
            if (++ticks >= 40) {
                close(run);
                if (kind == Kind::wireless) wirelessResult = 2;
            }
            break;
        case Phase::closed: break;
        }
    }
};

} // namespace spectrobes::excavation
