#pragma once

#include <array>
#include <cstdint>

namespace spectrobes {

// Seq_DS2SpeFont in overlay 7 (steps at 020DFF8C: 020CD2FC, 020CDA44,
// 020CDB54). A developer's page of the font: the table at 020E8A00 lists 36
// pages of 16 Unicode characters, from the game's private symbols through
// Latin, punctuation and the kana. Each row shows the glyph that 020120BC
// finds for a character, which is 31 for a character the font lacks.
// Nothing in the game starts this scene.
struct FontViewer {
    static constexpr int pages = 36, rows = 16;
    enum class Task { fadeIn, browse, fadeOut, done };
    enum class Event {
        draw,  // 020CDD98 redraws the page; the argument is the page
        leave  // 02020054
    };

    Task task = Task::fadeIn;
    std::array<int, 2> brightness{31, 31}; // 020CD8E8
    uint32_t page = 0;                     // work+0x1794

    // The character of a row, or 0 for an empty row that 020CDD98 skips.
    static uint16_t character(const uint16_t* table, uint32_t page, int row) {
        return table[page * rows + unsigned(row)];
    }

    static bool fade(std::array<int, 2>& levels, int target) {
        const bool arrived = levels[0] == target && levels[1] == target;
        for (int& level : levels) if (level != target) level += target ? 1 : -1;
        return arrived;
    }

    // One call of 020CDA44 with the visible new buttons (02089B70+14).
    template<class Host>
    void update(uint16_t pressed, Host&& host) {
        switch (task) {
        case Task::fadeIn:
            if (fade(brightness, 0)) task = Task::browse;
            break;
        case Task::browse:
            // 020CDBF8. A turns the page, B leaves; both can happen at once.
            if (pressed & 1) {
                if (++page >= pages) page = 0;
                host(Event::draw, int(page));
            }
            if (pressed & 2) task = Task::fadeOut;
            break;
        case Task::fadeOut: // 020CDC5C
            if (fade(brightness, 31)) task = Task::done;
            break;
        case Task::done: break;
        }
        if (task == Task::done) host(Event::leave, 0);
    }
};

} // namespace spectrobes
