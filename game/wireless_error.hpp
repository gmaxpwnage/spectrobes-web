#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// Seq_WLMenuError in overlay 7 (steps at 020DFF64: 020CC38C, 020CCB8C,
// 020CCCE0). A wireless game that fails ends here. The screen names the
// error, waits until the wireless library has stopped and then for A, and
// leaves for the load at 0207495C, or for the scene at 02074650 when the
// player came from the title.
struct WirelessError {
    // Order of execution on the local stack (pushed in reverse at 020CC49C).
    enum class Task { fadeIn, stopLink, wait, fadeOut, done };
    enum class Event {
        endLink,    // 02024FC8
        cancelLink, // 0202514C
        resetLink,  // 02025058
        scroll,     // 020CB6A0: one of the two text backgrounds moves by one
        leave       // 020200F4 with the scene of the argument
    };
    static constexpr uint32_t loadScene = 0x0207495C, titleScene = 0x02074650;

    // 020CC644 picks the text by the error (save+0x1B60) from 020DFF70.
    static constexpr std::array<uint16_t, 7> messages{0x470, 0x49C, 0x46F, 0x49B, 0x470, 0x493, 0x489};
    static uint16_t message(unsigned kind) { return kind < messages.size() ? messages[kind] : 0; }
    // The title sprites of the three kinds of play (save+0x1948): 0x720 to 0x722.
    static uint16_t title(unsigned choice) { return uint16_t(0x720 + choice); }

    Task task = Task::fadeIn;
    std::array<int, 2> brightness{31, 31}; // 020CCA30 starts both screens white
    int kind = 0;

    // The save words that 020CCDF0 clears (save+0x1B64 and +0x1B68), the
    // flag word at 020844E8 and the entry that 020CCB8C copies on leaving
    // (save+0x1640 to +0x163C).
    struct Save {
        uint32_t linkOpen = 0, linkBusy = 0, flags = 0;
        uint32_t entry = 0, returnEntry = 0, fromLoad = 0;
    };

    explicit WirelessError(int errorKind = 0) : kind(errorKind) {}

    // 020CCF8C and 020CCEEC: one step per frame on both screens. The task
    // ends on the frame that finds both screens at the target.
    static bool fade(std::array<int, 2>& levels, int target) {
        const bool arrived = levels[0] == target && levels[1] == target;
        for (int& level : levels) if (level != target) level += target ? 1 : -1;
        return arrived;
    }

    // One call of 020CCB8C. `status` is 02025D64, the state of the wireless
    // library, `pressed` the visible new buttons (02089B70+14) and `frame`
    // the counter at 027FFC3C.
    template<class Host>
    void update(int status, uint16_t pressed, uint32_t frame, Save& save, Host&& host) {
        switch (task) {
        case Task::fadeIn:
            if (fade(brightness, 0)) task = Task::stopLink;
            break;
        case Task::stopLink: stopLink(status, save, host); break;
        case Task::wait:
            // 020CCD9C. The second error has no way out.
            if (kind != 1 && pressed & 1) task = Task::fadeOut;
            if (frame % 3 == 0) host(Event::scroll, 0), host(Event::scroll, 1);
            break;
        case Task::fadeOut:
            if (fade(brightness, 31)) task = Task::done;
            break;
        case Task::done: break;
        }
        // Once the stack is empty, every frame repeats the request.
        if (task == Task::done) {
            save.entry = save.returnEntry;
            host(Event::leave, save.fromLoad ? loadScene : titleScene);
        }
    }

private:
    // 020CCDF0
    template<class Host>
    void stopLink(int status, Save& save, Host& host) {
        switch (status) {
        case 0:
            if (kind == 4) save.flags |= 2;
            save.linkOpen = save.linkBusy = 0;
            task = Task::wait;
            break;
        case 1:
            host(Event::endLink, 0);
            save.linkOpen = 0;
            break;
        case 3: break;
        case 8: case 9: host(Event::cancelLink, 0); break;
        case 10:
            save.linkOpen = save.linkBusy = 0;
            task = Task::wait;
            break;
        default: host(Event::resetLink, 0); break;
        }
    }
};

} // namespace spectrobes
