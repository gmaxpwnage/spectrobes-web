#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "list_screen.hpp"
#include "../map/transition.hpp"

// The screen with the player's belongings (ASUE, ARM9 overlay 7, scene
// 02095AC4). It opens either with the battle items and the equipment or with
// the fossils and the minerals. Each pair shares two tabs.
namespace spectrobes {

// What a row of the item table says about using the item on this screen.
struct ItemUse {
    static constexpr int16_t fillUp = -1, revive = -3;

    int16_t health = 0;        // Points, or one of the two above.
    bool heals = false;
    bool leavesField = false;  // Item 47 takes the player out of the field.
    bool withPlayer = false;   // Also heals the player, not only the Spectrobes.

    static ItemUse decode(Bytes table, unsigned item) {
        const std::size_t row = 80 * (item - 1u);
        const unsigned flags = table.half(row + 76);
        return {int16_t(table.half(row + 68)), bool(flags >> 5 & 1), bool(flags >> 7 & 1), bool(flags >> 8 & 1)};
    }
};

// 02016F98. Places (save+0x78) that such an item cannot leave.
inline bool canLeaveField(uint16_t place) {
    switch (place) {
    case 0x0100: case 0x0108: case 0x1200: case 0x1208: case 0x1210: case 0x1218:
    case 0x1300: case 0x4400: case 0x4408: case 0x6200: case 0x6208: case 0x6300: return false;
    default: return true;
    }
}

// 020991E4. Returns whether the item helped anybody. Only -3 wakes up the fainted.
inline bool heal(map::Save& save, const ItemUse& use) {
    if (!use.heals) return false;
    bool helped = false;
    auto treat = [&](uint16_t& hp, uint16_t maxHp) {
        if (hp >= maxHp || (!hp && use.health != ItemUse::revive)) return;
        if (use.health >= 0) hp = uint16_t(std::min<int>(hp + use.health, maxHp));
        else if (use.health == ItemUse::fillUp || use.health == ItemUse::revive) hp = maxHp;
        else return;
        helped = true;
    };
    if (use.withPlayer) treat(save.party.hp, save.maxHp);
    for (auto& member : save.vitals) treat(member.hp, member.maxHp);
    return helped;
}

class ItemScreen {
public:
    enum class List : uint8_t { items, equipment, fossils, minerals };
    enum class Step : uint8_t { choose, ask, tell, leave, closed };
    enum class Message : uint8_t { none, leaveField, useless, discard, keepFossils };
    using Sound = list_screen::Sound;
    using Pen = list_screen::Pen;
    using Input = list_screen::Input;

    struct Entry {
        int id = 0, count = 0;
        int quality = 0;         // Only fossils have the last two.
        bool customPart = false;
        explicit operator bool() const { return id; }
    };

    static constexpr unsigned discardEvent = 162; // After it the player can throw fossils away.

    // 02098708
    ItemScreen(const map::Save& save, bool findings) : shown(findings ? List::fossils : List::items) {
        tiles.barTop = 45;
        tiles.barSize = 111;
        fill(save);
    }

    List list() const { return shown; }
    Step step() const { return current; }
    Message message() const { return current == Step::ask || current == Step::tell ? shownMessage : Message::none; }
    Pen pen() const { return held; }
    const std::array<Entry, 99>& entries() const { return entry; }
    unsigned size() const { return count; }
    int selected() const { return selection; }
    int scroll() const { return tiles.scrolled; }
    bool yes() const { return question.yes; }
    int tabDelay() const { return tabWait; }
    // Where the description of the selected entry is.
    int bubbleX() const { return tiles.bubbleX; }
    int bubbleY() const { return tiles.bubbleY; }
    // The player has used the item that leaves the field.
    bool leavesField() const { return leaving; }

    // Once per frame. `use` returns the `ItemUse` of an item and `play` takes a `Sound`.
    template <class Use, class Play>
    void update(const Input& input, map::Save& save, Use&& use, Play&& play) {
        const bool leaves = current == Step::leave || current == Step::closed;
        act(input, save, use, play);
        if (leaves) return;
        turn(input, save, play);
        tiles.scroll(held, input, play);
    }
    // 02098BB0 alone. The sprites of the tabs and of the bar do the rest: they call the two functions below.
    template <class Use, class Play>
    void act(const Input& input, map::Save& save, Use&& use, Play&& play) {
        switch (current) {
        case Step::choose:
            if (held == Pen::free) press(input, play);
            else if (held == Pen::entry) drop(input, save, use, play);
            else if (input.released) held = Pen::free;
            break;
        case Step::ask: answer(input, save, play); break;
        case Step::tell:
            if (input.pressed || input.accept) {
                play(Sound::accept);
                deselect();
            }
            break;
        case Step::leave: // 02099940
            if (--framesLeft <= 0) current = Step::closed;
            return;
        case Step::closed: return;
        }
        if (tabWait) --tabWait;
    }
    void turnTo(List other, const map::Save& save) {
        shown = other;
        tabWait = 8;
        tiles.scrolled = 0;
        fill(save);
    }
    void scrollTo(int place) { tiles.scrolled = place; }

private:
    List shown;
    Step current = Step::choose;
    Message shownMessage = Message::none;
    Pen held = Pen::free;
    std::array<Entry, 99> entry{};
    unsigned count = 0;
    int selection = -1, tabWait = 0, framesLeft = 0;
    list_screen::TileList tiles;
    list_screen::Question question{52, 156};
    bool leaving = false;

    // 020D66D8
    int places() const {
        static constexpr std::array<int, 4> all{30, 46, 99, 64};
        return all[unsigned(shown)];
    }

    // 0209A290, 0209A214, 0209A160 and 0209A0D0
    void fill(const map::Save& save) {
        static constexpr std::array<int, 4> limits{136, 328, 808, 472}; // 020D6628
        tiles.limit = limits[unsigned(shown)];
        entry = {};
        count = 0;
        for (int i = 0; i < places(); ++i) {
            Entry next;
            switch (shown) {
            case List::items: next = {47 + i, save.party.inventory[unsigned(i)]}; break;
            case List::equipment: next = {i + 1, int(save.unlocked[unsigned(i) / 32] >> (i % 32) & 1)}; break;
            case List::fossils: {
                const auto& fossil = save.fossils[unsigned(i)];
                next = {fossil.id, fossil.id ? 1 : 0, fossil.value, bool(fossil.flags & 1)};
                break;
            }
            case List::minerals: next = {i + 1, save.itemCounts[unsigned(i)]}; break;
            }
            if (next.count) entry[count++] = next;
        }
    }

    // 02099AAC
    void deselect() {
        current = Step::choose;
        selection = -1;
        held = Pen::free;
    }

    void show(Step step, Message message) {
        current = step;
        shownMessage = message;
        if (step == Step::ask) question.yes = false;
    }

    void leave(bool field) {
        leaving = field;
        framesLeft = field ? 0 : 40;
        current = Step::leave;
    }

    // 020993E4
    template <class Play>
    void press(const Input& input, Play&& play) {
        static constexpr list_screen::Box bar{240, 45, 256, 180}, up{240, 30, 256, 45}, down{240, 180, 256, 196};
        static constexpr list_screen::Box tabs{0, 0, 72, 32}, back{192, 0, 256, 20};
        if (input.back || (input.pressed && back.contains(input))) {
            held = Pen::back;
            play(Sound::accept);
            leave(false);
        } else if (!input.pressed) {
            return;
        } else if (bar.contains(input)) {
            held = Pen::bar;
        } else if (up.contains(input)) {
            held = Pen::up;
        } else if (down.contains(input)) {
            held = Pen::down;
        } else if (tabs.contains(input)) {
            held = Pen::tab;
        } else if (tiles.contains(input)) {
            const int chosen = tiles.entryAt(input);
            if (chosen >= places() || !entry[unsigned(chosen)]) return;
            held = Pen::entry;
            selection = chosen;
            tiles.reveal(chosen);
            play(Sound::move);
        }
    }

    // 02098F40. An item is used in the left circle at the top and a fossil is
    // thrown away in the right one.
    template <class Use, class Play>
    void drop(const Input& input, map::Save& save, Use&& use, Play&& play) {
        if (!input.released) return;
        auto ask = [&](bool possible, Message question, Message refusal) {
            show(possible ? Step::ask : Step::tell, possible ? question : refusal);
            play(possible ? Sound::accept : Sound::refuse);
        };
        if (shown == List::items && list_screen::overCircle(input, 82, 16)) {
            const int item = entry[unsigned(selection)].id;
            const ItemUse effect = use(item);
            if (effect.leavesField) {
                save.flies = canLeaveField(save.location.flags);
                ask(save.flies, Message::leaveField, Message::useless);
            } else if (heal(save, effect)) {
                auto& left = save.party.inventory[unsigned(item - 47)];
                if (!--left && save.party.selectedItem == item) save.party.selectedItem = 0;
                fill(save);
                deselect();
                play(Sound::accept);
            } else {
                ask(false, Message::none, Message::useless);
            }
        } else if (shown == List::fossils && list_screen::overCircle(input, 146, 16)) {
            ask(save.flag(discardEvent), Message::discard, Message::keepFossils);
        } else {
            deselect();
        }
    }

    // 02098CA8
    template <class Play>
    void answer(const Input& input, map::Save& save, Play&& play) {
        const auto yes = question.update(input, play);
        if (!yes) return;
        if (!*yes) save.flies = 0;  // 02016F80
        if (*yes && shown == List::items) return leave(true);
        if (*yes) {
            removeRecord(save.fossils, std::size_t(selection), [](const auto& fossil) { return fossil.blank(); });
            fill(save);
        }
        deselect();
    }

    // 02096CB4
    template <class Play>
    void turn(const Input& input, const map::Save& save, Play&& play) {
        if (held != Pen::tab || tabWait || input.y >= 32) return;
        const List first = shown < List::fossils ? List::items : List::fossils;
        const List other = List(unsigned(first) + (shown == first));
        const int tab = other == first ? 0 : 24;
        if (input.x < tab || input.x >= tab + 24) return;
        turnTo(other, save);
        play(Sound::move);
    }
};

} // namespace spectrobes
