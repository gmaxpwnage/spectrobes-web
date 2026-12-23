#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "list_screen.hpp"
#include "../map/transition.hpp"

// The screen on which the player changes their equipment (ASUE, ARM9 overlay
// 7, scenes 020A2610 and 020A26A0). There is a tab for each of the six slots.
namespace spectrobes {

class EquipmentScreen {
public:
    // The guard adds to the defense, the first weapon to the attack and the armor to the health.
    enum class Slot : uint8_t { guard, firstWeapon, secondWeapon, armor, item, ultimate };
    enum class Step : uint8_t { choose, leave, closed };
    using Sound = list_screen::Sound;
    using Pen = list_screen::Pen;
    using Input = list_screen::Input;

    struct Entry {
        int id = 0, count = 0;
    };
    struct Stats {
        int health = 100, attack = 15, defense = 30;
    };

    // `itemTable` has 80 bytes for each item.
    EquipmentScreen(const map::Save& save, Bytes itemTable) : itemTable(itemTable) {
        for (unsigned i = 0; i < battleItems; ++i)
            ultimates |= save.party.inventory[i] && fits(firstBattleItem + i, Slot::ultimate);
        tiles.barTop = 45;
        tiles.barSize = 111;
        fill(save);
    }

    Slot slot() const { return shown; }
    Step step() const { return current; }
    Pen pen() const { return held; }
    const std::vector<Entry>& entries() const { return listed; }
    int selected() const { return selection; }
    int worn() const { return wornEntry; } // Its place in the list, or -1.
    int scroll() const { return tiles.scrolled; }
    int tabDelay() const { return tabWait; }
    int bubbleX() const { return tiles.bubbleX; }
    int bubbleY() const { return tiles.bubbleY; }
    // The last tab is missing until the player owns an Ultimate form.
    unsigned tabs() const { return ultimates ? 6 : 5; }

    static uint8_t& worn(map::Save& save, Slot slot) {
        switch (slot) {
        case Slot::armor: return save.party.equipment;
        case Slot::item: return save.party.selectedItem;
        case Slot::ultimate: return save.ultimate;
        default: return save.gear[unsigned(slot)];
        }
    }

    // 020A5F2C
    Stats stats(map::Save save) const {
        Stats total;
        if (const auto id = worn(save, Slot::armor)) total.health += health(id);
        if (const auto id = worn(save, Slot::firstWeapon)) total.attack += row(id).half(60);
        if (const auto id = worn(save, Slot::guard)) total.defense += row(id).half(62);
        return total;
    }

    // Once per frame.
    template <class Play>
    void update(const Input& input, map::Save& save, Play&& play) {
        const bool leaves = current != Step::choose;
        act(input, save, play);
        if (leaves) return;
        turn(input, save, play);
        if (tiles.limit > 0) tiles.scroll(held, input, play);
    }
    // 020A43B0 alone. The sprites of the tabs and of the bar do the rest: they call the two functions below.
    template <class Play>
    void act(const Input& input, map::Save& save, Play&& play) {
        if (current == Step::closed) return;
        if (current == Step::leave) { // 020A4964
            if (--framesLeft <= 0) current = Step::closed;
            return;
        }
        if (held == Pen::free) press(input, play);
        else if (held == Pen::entry) drop(input, save, play);
        else if (input.released) held = Pen::free;
        if (tabWait) --tabWait;
    }
    void turnTo(Slot slot, const map::Save& save) {
        shown = slot;
        tabWait = 8;
        tiles.scrolled = 0;
        fill(save);
    }
    void scrollTo(int place) { tiles.scrolled = place; }

private:
    static constexpr unsigned firstBattleItem = 47, battleItems = 30, gearItems = 46;

    Bytes itemTable;
    bool ultimates = false;
    Slot shown = Slot::guard;
    Step current = Step::choose;
    Pen held = Pen::free;
    list_screen::TileList tiles;
    std::vector<Entry> listed;
    int selection = -1, wornEntry = -1, tabWait = 0, framesLeft = 0;

    Bytes row(unsigned id) const { return itemTable.slice(80 * (id - 1u), 80); }
    int health(unsigned id) const { return row(id).half(64); }
    bool fits(unsigned id, Slot slot) const { return row(id).half(76) >> (9 + unsigned(slot)) & 1; }

    // 020A50DC and 020A5248
    void fill(const map::Save& save) {
        listed.clear();
        wornEntry = -1;
        auto copy = save;
        const int wornItem = worn(copy, shown);
        auto add = [&](unsigned id, int count) {
            if (!count || !fits(id, shown)) return;
            if (int(id) == wornItem) wornEntry = int(listed.size());
            listed.push_back({int(id), count});
        };
        if (shown < Slot::item)
            for (unsigned i = 0; i < gearItems; ++i) add(i + 1, save.unlocked[i / 32] >> (i % 32) & 1);
        else
            for (unsigned i = 0; i < battleItems; ++i) add(firstBattleItem + i, save.party.inventory[i]);
        // 020D8FFC. Only the armor needs more than one page.
        tiles.limit = shown == Slot::armor ? 40 : -56;
    }

    // 020A4614
    template <class Play>
    void press(const Input& input, Play&& play) {
        static constexpr list_screen::Box bar{240, 45, 256, 180}, up{240, 30, 256, 45}, down{240, 180, 256, 196};
        static constexpr list_screen::Box back{192, 0, 256, 20};
        if (input.back || (input.pressed && back.contains(input))) {
            held = Pen::back;
            play(Sound::accept);
            framesLeft = 40;
            current = Step::leave;
        } else if (!input.pressed) {
            return;
        } else if (bar.contains(input)) {
            held = Pen::bar;
        } else if (up.contains(input)) {
            held = Pen::up;
        } else if (down.contains(input)) {
            held = Pen::down;
        } else if (input.x < 24 * int(tabs()) && input.y < 32) {
            held = Pen::tab;
        } else if (tiles.contains(input)) {
            const int chosen = tiles.entryAt(input);
            if (chosen >= int(listed.size())) return;
            held = Pen::entry;
            selection = chosen;
            tiles.reveal(chosen);
            play(Sound::move);
        }
    }

    // 020A447C. The player puts on what they drop on the circle at the top.
    template <class Play>
    void drop(const Input& input, map::Save& save, Play&& play) {
        if (!input.released) return;
        if (list_screen::overCircle(input, 159, 16)) {
            const int id = listed[unsigned(selection)].id;
            worn(save, shown) = uint8_t(id);
            if (shown == Slot::armor) {
                save.maxHp = uint16_t(Stats{}.health + health(unsigned(id)));
                save.party.hp = std::min(save.party.hp, save.maxHp);
            }
            wornEntry = selection;
            play(Sound::accept);
        }
        selection = -1;
        held = Pen::free;
    }

    // 020A3150
    template <class Play>
    void turn(const Input& input, const map::Save& save, Play&& play) {
        const auto tab = unsigned(input.x) / 24;
        if (held != Pen::tab || tabWait || input.y >= 32 || tab >= tabs() || Slot(tab) == shown) return;
        turnTo(Slot(tab), save);
        play(Sound::move);
    }
};

} // namespace spectrobes
