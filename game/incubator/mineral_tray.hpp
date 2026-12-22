#pragma once

#include <optional>

#include "mineral.hpp"

// "Seq_VR_mine": choosing up to five minerals to take into the chamber (ASUE,
// ARM9 overlay 2).
namespace spectrobes::incubator {

struct MineralTray {
    static constexpr unsigned places = 5, cells = 45;

    using Stock = std::array<uint8_t, Mineral::kinds>; // save+0x1504, by number minus 1
    using Saved = std::array<uint8_t, places>;         // save+0x1BE0

    struct Cell {
        uint8_t mineral = 0; // 0 once all of them are on the tray.
        uint16_t left = 0;
    };
    // Texts 0x4B6 and following.
    enum class Refusal : uint8_t { none, nothingChosen, full, precious, alone };

    std::array<Cell, cells> list{};
    Saved tray{};
    unsigned count = 0;

    // 020A353C and 020A0CD4. What is left from the last time goes back to the
    // stock, but stays on the tray of this screen.
    void open(Stock& stock, Saved& saved) {
        for (const uint8_t mineral : saved)
            if (mineral) ++stock[mineral - 1];
        list = {};
        unsigned cell = 0;
        for (unsigned number = 1; number <= Mineral::kinds; ++number) {
            if (!stock[number - 1] || (number >= Mineral::alpha && number <= Mineral::upsilon)) continue;
            list[cell++] = {uint8_t(number), stock[number - 1]};
        }
        home = list;
        tray = {};
        count = 0;
        for (const uint8_t mineral : saved) {
            if (!mineral) continue;
            for (auto& each : list)
                if (each.mineral == mineral) take(each);
            tray[count++] = mineral;
        }
        saved = {};
    }

    // 020A3428. The minerals for evolution and color must be eaten alone.
    Refusal check(uint8_t mineral) const {
        if (mineral == Mineral::diamond) return Refusal::precious;
        if (mineral >= Mineral::evolve) return count ? Refusal::alone : Refusal::none;
        if (count >= places) return Refusal::full;
        for (const uint8_t other : tray)
            if (other >= Mineral::evolve) return Refusal::alone;
        return Refusal::none;
    }

    // 020A16E0 and 020A3374
    Refusal add(unsigned cell) {
        const auto refusal = check(list[cell].mineral);
        if (refusal != Refusal::none) return refusal;
        tray[count++] = list[cell].mineral;
        take(list[cell]);
        return refusal;
    }

    // 020A2D24. The others move up.
    void remove(unsigned place) {
        putBack(tray[place]);
        for (--count; place + 1 < places; ++place) tray[place] = tray[place + 1];
        tray.back() = 0;
    }

    // The two buttons, 020A00B0.
    void clear() {
        for (const uint8_t mineral : tray)
            if (mineral) putBack(mineral);
        tray = {};
        count = 0;
    }
    Refusal confirm(Stock& stock, Saved& saved) const {
        if (!count) return Refusal::nothingChosen;
        for (unsigned i = 0; i < places; ++i) {
            if (!tray[i]) continue;
            saved[i] = tray[i];
            --stock[tray[i] - 1];
        }
        return Refusal::none;
    }

private:
    std::array<Cell, cells> home{}; // The list with a full stock.

    static void take(Cell& cell) {
        if (!--cell.left) cell.mineral = 0;
    }
    // 020A32C0
    void putBack(uint8_t mineral) {
        for (unsigned i = 0; i < cells; ++i) {
            if (home[i].mineral != mineral) continue;
            list[i].mineral = mineral;
            ++list[i].left;
            return;
        }
    }
};

} // namespace spectrobes::incubator
