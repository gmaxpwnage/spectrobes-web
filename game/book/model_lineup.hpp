#pragma once

#include <array>
#include <cstdint>

#include "model_viewer.hpp"

namespace spectrobes {

// Seq_SpeViewer2 in overlay 8 (steps at 020B1C34: 020AD1E0, 020ABE8C,
// 020ABE38): a developer's editor for a line of six models, also started
// only by the launcher. A grid of 6 slots by 5 rows (sheet, entry, motion,
// colour, custom part) holds the line. Select loads it and writes it to
// save+0x1BA0, ten bytes a slot. Sheet 2 leaves a slot empty.
struct ModelLineup {
    static constexpr unsigned slots = 6, rows = 5;
    using Task = ModelViewer::Task;
    enum class Event {
        unload,  // 020AC3BC: all models go
        load,    // 020AC728 and 020AC664: slot, sheet, species, colour, part, motion
        animate, // 020198A4
        leave    // 02020054
    };
    enum Keys : uint16_t { select = 4, start = 8, right = 16, left = 32, up = 64, down = 128, y = 1024, x = 2048 };

    struct Slot {
        uint16_t sheet = 0, entry = 22, motion = 3, color = 0, part = 0; // 020AD710
        uint16_t& field(unsigned row) {
            switch (row) {
            case 0: return sheet;
            case 1: return entry;
            case 2: return motion;
            case 3: return color;
            default: return part;
            }
        }
    };
    // What 020AC290 stores in the save for a slot.
    struct Stored {
        uint16_t sheet, species, motion, color, part;
    };

    // The table at 020B3384 is followed by 69 ones, so an empty slot stores species 1.
    static uint16_t species(unsigned sheet, unsigned entry) {
        return sheet < 2 ? ModelViewer::species(sheet, entry) : 1;
    }

    uint16_t cursor = 0, delay = 0; // work+0x11BA4: slot = cursor % 6, row = cursor / 6
    std::array<Slot, slots> line{};
    Task task = Task::fadeIn;
    std::array<int, 2> brightness{31, 31};

    // 020AC1EC
    template<class Host>
    void inspect(uint16_t pressed, std::array<Stored, slots>& save, Host& host) {
        if (pressed & select) {
            host(Event::unload, 0, 0, 0, 0, 0, 0);
            for (unsigned i = 0; i < slots; ++i) {
                const Slot& slot = line[i];
                const uint16_t id = species(slot.sheet, slot.entry);
                if (slot.sheet != 2) host(Event::load, int(i), slot.sheet, id, slot.color, slot.part, slot.motion);
                save[i] = {slot.sheet, id, slot.motion, slot.color, slot.part};
            }
        }
        host(Event::animate, 0, 0, 0, 0, 0, 0);
    }

    // 020ADB9C, the callback of the grid. X lowers and Y raises the field
    // under the cursor, every five frames while held.
    void menu(uint16_t held, uint16_t pressed) {
        if (pressed & up) {
            if (cursor > 5) cursor = uint16_t(cursor - 6);
        } else if (pressed & down) {
            if (cursor < 24) cursor = uint16_t(cursor + 6);
        }
        if (pressed & left) {
            if (cursor) --cursor;
        } else if (pressed & right) {
            if (cursor < 29) ++cursor;
        }
        for (const int step : {-1, 1}) {
            if (!(held & (step < 0 ? x : y)) || delay) continue;
            delay = 5;
            Slot& slot = line[cursor % 6];
            const unsigned row = cursor / 6;
            const unsigned limit = row == 0 ? 3 : row == 1 ? (slot.sheet == 0 ? 69 : 67) : row == 2 ? 16 : 3;
            uint16_t& value = slot.field(row);
            if (step < 0) value = uint16_t(value ? value - 1 : limit - 1);
            else if (value + 1u == limit) value = 0;
            else if (value + 1u < limit) ++value;
            if (row == 0) slot.entry = 0;
        }
        if (delay) --delay;
    }

    template<class Host>
    void update(uint16_t held, uint16_t pressed, bool penDown, std::array<Stored, slots>& save, Host&& host) {
        switch (task) {
        case Task::fadeIn: // 020AC150
            if (ModelViewer::fade(brightness, 0)) task = Task::waitRelease;
            break;
        case Task::waitRelease: // 020AC080
            inspect(pressed, save, host);
            if (!penDown) task = Task::browse;
            break;
        case Task::browse: // 020AC050
            inspect(pressed, save, host);
            if (pressed & start) task = Task::fadeOut;
            break;
        case Task::fadeOut: // 020AC0B0
            if (ModelViewer::fade(brightness, 31)) task = Task::done;
            break;
        case Task::done: break;
        }
        if (task == Task::done) host(Event::leave, 0, 0, 0, 0, 0, 0);
        menu(held, pressed);
    }
};

} // namespace spectrobes
