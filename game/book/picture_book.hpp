#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <optional>

#include "../save/collection.hpp"

// The picture book, in which the player chooses a Spectrobe to look at (ASUE,
// ARM9 overlay 3, scene 020A2E94). The lower screen lists the families on one
// page and the special forms on another. The upper screen shows their names.
namespace spectrobes {

class PictureBook {
public:
    enum Page : uint8_t { families, specials };
    enum class Step : uint8_t { turning, choosing, opening, leaving, arriving };
    enum class Sound : uint8_t { step = 1, accept = 2, leave = 3 };

    struct Input {
        bool pressed = false, released = false; // The pen, in this frame.
        int x = 0, y = 0;
        bool back = false;
    };
    // What the viewer opens, and where the book opens again (save+0x1BFC).
    struct Choice {
        Page page = families;
        uint8_t entry = 0; // A family, or the number of a special form.
        int16_t names = 0, list = 0;
    };

    // The first 22 families have a child, a grown and an evolved form, the last three only one form.
    static constexpr unsigned familyCount = 25, wholeFamilies = 22, specialCount = 7;
    static constexpr int cellSize = 48, columns = 5, listTop = 48, scrollLimit = 108;
    static constexpr int nameHeight = 40, nameSpeed = 12;

    // 020A3C58. The player owns a special form as a battle item, from number 55 on.
    // `last` is the choice that the player comes back from.
    PictureBook(const Collection& collection, const std::array<bool, specialCount>& owned)
        : PictureBook(collection, owned, Choice{}) {}
    PictureBook(const Collection& collection, const std::array<bool, specialCount>& owned, const Choice& last)
        : openPage(last.page), wantedPage(last.page), list(last.list), names(last.names), namesTarget(last.names) {
        for (unsigned i = 0; i < familyCount; ++i)
            known[i] = collection.knows(uint16_t(i + 201)) ||
                       (i < wholeFamilies && (collection.knows(uint16_t(i + 1)) || collection.knows(uint16_t(i + 101))));
        for (uint8_t i = 0; i < specialCount; ++i)
            if (owned[i]) special[specialsOwned++] = i;
        for (unsigned i = 0; i < tabs.size(); ++i) tabs[i].pending = i == openPage, tabs[i].seen = openPage;
    }

    Step step() const { return current; }
    Page page() const { return openPage; }
    bool dragging() const { return held; }
    // A whole family of which the player has seen nobody can be selected but not
    // opened. A single form cannot even be selected.
    bool opens() const { return openable; }
    bool overBox() const { return over; }
    unsigned selected() const { return entry; }
    int scroll() const { return list; }
    int namesScroll() const { return names; }
    const Choice& choice() const { return chosen; }
    bool closed() const { return done; }
    unsigned specialsShown() const { return specialsOwned; }
    // What only the pictures need, see book_scene.hpp.
    Page wanted() const { return wantedPage; }
    bool knowsFamily(unsigned i) const { return known[i]; }
    int namesMoving() const { return namesSpeed; }
    int namesGoal() const { return namesTarget; }
    bool barHeld() const { return sliding; }
    bool arrowHeld(unsigned which) const { return arrows[which]; }
    bool backUsed() const { return backPressed; }
    bool tabMoving(unsigned i) const { return tabs[i].moving; }
    bool tabLowered(unsigned i) const { return tabs[i].lowered; }

    // Once per frame. `play` takes a `Sound`.
    template <class Play>
    void update(const Input& input, Play&& play) {
        advance();
        scrollNames();
        drag(input, play);
        pressBack(input, play);
        slide(input);
        pressArrow(input, play, 0);
        pressArrow(input, play, 1);
        for (unsigned i = 0; i < (specialsOwned ? 2u : 1u); ++i) moveTab(i, input, play);
    }

    // The stages of a frame, in the order of `update`. The scene draws in between them.
    enum Dragged : unsigned { nothing = 0, dropped = 1, moved = 2, picked = 4 };
    // 020A28CC
    void advance() {
        switch (current) {
        case Step::turning: // 020A2B20
            list = names = 0;
            openPage = wantedPage;
            current = Step::choosing;
            break;
        case Step::opening: // 020A2A70
            if (!done) chosen = {openPage, openPage == families ? uint8_t(entry) : special[entry], int16_t(names), int16_t(list)};
            done = true;
            break;
        case Step::leaving: // 020A2A34
            if (++waited >= 50) done = true;
            break;
        case Step::arriving: current = Step::choosing; break;
        case Step::choosing: break;
        }
    }

    // 020A527C
    void scrollNames() {
        names += namesSpeed;
        if ((namesSpeed < 0 && names <= namesTarget) || (namesSpeed > 0 && names >= namesTarget)) {
            names = namesTarget;
            namesSpeed = 0;
        }
        const int limit = openPage == families ? 840 : 120;
        if (names <= 0 || names >= limit) {
            names = std::clamp(names, 0, limit);
            namesSpeed = 0;
        }
    }

    // 020A6860. The player drags an entry to the box at the top to open it.
    template <class Play>
    unsigned drag(const Input& input, Play&& play) {
        unsigned event = nothing;
        if (current != Step::choosing || openPage != wantedPage) return event;
        if (held && input.released) {
            event |= dropped;
            if (over) {
                play(Sound::accept);
                current = Step::opening;
            } else {
                held = openable = false;
                entry = 0;
            }
        } else if (held && openable) {
            event |= moved;
            over = Box{112, 0, 32, 32}.contains(input.x, input.y);
        }
        if (!input.pressed) return event;
        const auto found = entryAt(input.x, input.y);
        if (!found) return event;
        play(Sound::step);
        entry = *found;
        openable = openPage == specials || known[entry];
        held = true;
        namesTarget = (entry - 1) * nameHeight;
        namesSpeed = names < namesTarget ? nameSpeed : -nameSpeed;
        // 020A4800
        const int center = entry / columns * cellSize + listTop + cellSize / 2 - list;
        if (center < 72) list -= 72 - center;
        else if (center > 154) list = std::min(list + center - 154, scrollLimit);
        return event | picked;
    }

    // 020A7100. The button works once. If a tab is still moving, it cancels the
    // leaving when it arrives, and the player can only get out through the viewer.
    template <class Play>
    void pressBack(const Input& input, Play&& play) {
        if (current != Step::choosing || backPressed) return;
        if (!input.back && !(input.pressed && Box{208, 0, 49, 17}.contains(input.x, input.y))) return;
        play(Sound::leave);
        backPressed = true;
        current = Step::leaving;
    }

    // 020A6D38
    void slide(const Input& input) {
        if (openPage == specials) return;
        if (sliding && input.released) {
            sliding = false;
            return;
        }
        if (!sliding && current == Step::choosing && input.pressed) sliding = Box{246, listTop, 8, 132}.contains(input.x, input.y);
        if (sliding) list = std::clamp(input.y - 12 - listTop, 0, scrollLimit);
    }

    // 020A6BA8. Up and down to the next row.
    template <class Play>
    void pressArrow(const Input& input, Play&& play, unsigned which) {
        if (current != Step::choosing || openPage == specials) return;
        if (input.released) arrows[which] = false;
        if (!input.pressed || sliding || arrows[0] || arrows[1]) return;
        if (!Box{242, which ? 178 : 34, 17, 17}.contains(input.x, input.y)) return;
        arrows[which] = true;
        play(Sound::step);
        const int beyond = list % cellSize;
        list = std::clamp(list + (which ? cellSize - beyond : -(beyond ? beyond : cellSize)), 0, scrollLimit);
    }

    // 020A64D8
    template <class Play>
    void moveTab(unsigned index, const Input& input, Play&& play) {
        auto& tab = tabs[index];
        if (namesSpeed) return;
        auto start = [&] { tab.moving = true, tab.frames = 0; };
        if (!tab.moving) {
            if (tab.pending) {
                tab.pending = false;
                start();
            } else if (index == openPage) {
                if (tab.seen != wantedPage) start();
            } else if (current == Step::choosing && input.pressed &&
                       std::abs(input.x - int(12 + 24 * index)) <= 13 &&
                       std::abs(input.y - (tab.lowered ? 38 : 24)) <= 13) {
                play(Sound::step);
                start();
                wantedPage = Page(index);
            }
            tab.seen = wantedPage;
            return;
        }
        if (++tab.frames < 14) return;
        tab.moving = false;
        tab.lowered = !tab.lowered;
        // The first tab arrives while the scene fades in, before the first `advance`. Then the lists stay where they are.
        if (tab.lowered && current != Step::arriving) current = Step::turning;
    }

private:
    struct Box {
        int x, y, width, height;
        bool contains(int px, int py) const { return px >= x && px < x + width && py >= y && py < y + height; }
    };
    // The tab of the open page hangs 14 pixels lower.
    struct Tab {
        bool pending = false, moving = false, lowered = false;
        uint8_t frames = 0, seen = 0;
    };

    std::array<bool, familyCount> known{};
    std::array<uint8_t, specialCount> special{};
    uint8_t specialsOwned = 0;
    Page openPage, wantedPage;
    Step current = Step::arriving;
    std::array<Tab, 2> tabs{};
    std::array<bool, 2> arrows{};
    bool held = false, openable = false, over = false, sliding = false, backPressed = false, done = false;
    int entry = 0, list = 0, names = 0, namesTarget = 0, namesSpeed = 0;
    unsigned waited = 0;
    Choice chosen;

    // 020A4954 and 020A4A7C
    std::optional<int> entryAt(int x, int y) const {
        if (!Box{0, listTop, 240, 192}.contains(x, y)) return {};
        const int found = (y + list - listTop) / cellSize * columns + x / cellSize;
        if (found >= int(openPage == families ? familyCount : specialsOwned)) return {};
        if (openPage == families && found >= int(wholeFamilies) && !known[found]) return {};
        return found;
    }

};

} // namespace spectrobes
