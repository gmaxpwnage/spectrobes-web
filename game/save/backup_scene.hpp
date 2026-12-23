#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// Overlay 6. The five entry points at 020AA358, 020AA4E0, 020AA664,
// 020AA7E8 and 020AA95C share the same frame callback (020AACF8).
struct BackupScene {
    enum class Mode { wirelessLoad, wirelessSave, load, saveWithLink, save };
    enum class Task { fadeIn, wait, poll, error, fadeOut, done };
    enum class Event {
        beginLoad, beginSave, pollLoad, pollSave, message, sound,
        progress, serviceLink, closeLayers, resume, changeScene
    };

    Task task = Task::fadeIn;
    std::array<int, 2> brightness{31, 31};
    bool writing = false, wireless = false, serviceLink = false;
    bool started = false, failed = false;
    int phase = 0, request = 0, result = 0, page = 0;
    uint16_t savedValue = 0;

    // The host starts a save with 128 and the roster at save+1120 for
    // wirelessSave, or a null roster for the two ordinary saves.
    template<class Host>
    void begin(Mode mode, uint16_t value, Host&& host) {
        *this = BackupScene{};
        wireless = mode == Mode::wirelessLoad || mode == Mode::wirelessSave;
        writing = mode != Mode::wirelessLoad && mode != Mode::load;
        serviceLink = wireless || mode == Mode::saveWithLink;
        if (writing) host(Event::beginSave, wireless);
        else {
            host(Event::beginLoad, wireless ? 4 : 0);
            savedValue = value;
        }
    }

    // 020ABB04. Only result 3 has a second page. Exhausting the text
    // leaves the error task on the stack.
    template<class Host>
    void nextPage(Host& host) {
        const int count = result == 3 ? 2 : 1;
        if (page < count) ++page;
        if (page < count) host(Event::message, (result == 3 ? 4 : writing ? 6 : 2) + page);
    }

    // 020AB904 and 020AB9C8. The running task is popped before the
    // requested phase is dispatched later in the same frame.
    template<class Host>
    void poll(Host& host) {
        result = host(writing ? Event::pollSave : Event::pollLoad, wireless);
        if (!result) {
            if (writing) host(Event::progress, 136);
            return;
        }
        task = Task::wait;
        if (result == 1) {
            request = 6;
            host(Event::sound, writing ? 8 : 7);
        } else if (result == 2 || result == 3) {
            request = 4;
            failed = true;
        }
    }

    // 020AADC0
    template<class Host>
    void dispatch(Host& host) {
        if (request == phase) return;
        phase = request;
        switch (phase) {
        case 1: request = 2; break;
        case 2:
            host(Event::message, 1);
            started = true;
            task = Task::poll;
            request = 3;
            break;
        case 4:
            page = -1;
            nextPage(host);
            task = Task::error;
            request = 5;
            break;
        case 6: request = 7; break;
        case 7: task = Task::fadeOut; break;
        case 8: task = Task::done; break;
        }
    }

    template<class Host>
    void frame(bool advance, bool resume, uint16_t& value, Host&& host) {
        switch (task) {
        case Task::done: return;
        case Task::fadeIn:
            if (!brightness[0] && !brightness[1]) {
                task = Task::wait;
                if (!phase) request = 1;
            }
            for (int& level : brightness) if (level) --level;
            break;
        case Task::wait: break;
        case Task::poll: poll(host); break;
        case Task::error:
            if (serviceLink) host(Event::serviceLink, 0);
            if (advance) nextPage(host);
            break;
        case Task::fadeOut:
            if (brightness[0] == 31 && brightness[1] == 31) {
                request = 8;
                host(Event::closeLayers, 0);
            }
            for (int& level : brightness) if (level < 31) ++level;
            break;
        }
        dispatch(host);
        if (task == Task::done) {
            if (!writing) value = savedValue;
            host(resume ? Event::resume : Event::changeScene, 0);
        }
    }
};

} // namespace spectrobes
