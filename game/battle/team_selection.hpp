#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <utility>

#include "../save/collection.hpp"

// The choice of the Spectrobes that the player takes along (ASUE, ARM9 overlay
// 8, scene 02096AA8). The stored Spectrobes are listed on two pages, one for
// the grown ones and one for the children. The player drags them to the places
// of the team at the top of the screen and back.
namespace spectrobes::battle {

class TeamSelection {
public:
    enum Page : uint8_t { grown, children };
    enum class Message : uint8_t { none, fainted, keepChild, emptyTeam, welcome, childHint };
    enum class Sound : uint8_t { step = 1, accept = 2, leave = 3, refuse = 4, message = 11 };

    struct Input {
        bool pressed = false, released = false; // The pen, in this frame.
        int x = 0, y = 0;
        bool accept = false, back = false, left = false, right = false, anyKey = false;
    };
    struct Box {
        int x, y, width, height;
        bool contains(int px, int py) const { return px >= x && px <= x + width && py >= y && py <= y + height; }
    };

    // Six places for grown Spectrobes, of which the first two fight, and one for a child.
    static constexpr unsigned teamSize = 7, childPlace = 6;
    static constexpr int none = -1;

    // Cells 0 to 6 are the places of the team. Cells 9 to 28 are four rows of
    // the list, the visible ones and the next, in which the rows take turns.
    static constexpr unsigned firstListCell = 9, columns = 5, rows = 4, listCells = columns * rows;
    static constexpr unsigned cells = firstListCell + listCells;
    static constexpr int cellSize = 48, listTop = 70, lastRow = 51, scrollLimit = 2388;
    // Entry 0 of both lists stays empty. The player drops a Spectrobe there to take it out of the team.
    static constexpr unsigned listSize = 256, fromTeam = listSize + 1;

    static constexpr uint8_t turnFrames = 20;

    // What the pen is over while it drags a Spectrobe.
    struct Target {
        bool valid = false;
        uint16_t cell = 0;
        uint16_t entry = 0; // `fromTeam` for a place of the team.
    };
    struct Cursor {
        int x = 72, y = 102;
        unsigned cell = firstListCell + 1;
    };

    // 02097C60. `tutorial` is save+0x10F7, `childInParty` is save+0x58.
    TeamSelection(SpectrobeStorage& storage, bool tutorial, bool childInParty)
        : storage(storage), tutorial(tutorial), childInParty(childInParty) {
        for (auto& list : lists) list.fill(none);
        shownIn.fill(none);
        // 02097EBC
        std::array<unsigned, 2> count{};
        for (unsigned i = 0; i < storage.size(); ++i) {
            const auto& record = storage[i];
            if (record.location == 0) {
                // An empty place of the storage counts as grown, see row 69 of the species table.
                const Page page = record.species && record.species < 101 ? children : grown;
                lists[page][++count[page]] = int16_t(i);
            } else if (record.location <= teamSize) {
                shownIn[record.location == 1 ? childPlace : record.location - 2] = int16_t(i);
            }
        }
        startPage(grown);
    }

    // Empty while a page turns.
    std::optional<Page> page() const { return framesLeft ? std::nullopt : std::optional(openPage); }
    Message message() const { return openMessage; }
    bool yes() const { return cursorOnYes; }
    bool dragging() const { return held; }
    bool closed() const { return closing; }
    bool hasChild() const { return childInParty; }
    int scroll() const { return scrolled; }
    const Target& target() const { return over; }
    const Cursor& cursor() const { return frame; }
    unsigned selectedEntry() const { return selected; }
    std::optional<uint8_t> selectedPlace() const { return place; }
    // Indices into the storage, or `none`.
    int inCell(unsigned cell) const { return shownIn[cell]; }
    int inList(Page page, unsigned entry) const { return lists[page][entry]; }
    int selectedInList() const { return chosen; }
    int described() const { return shown; }

    // Once per frame after the screen has faded in. `play` takes a `Sound`.
    template <class Play>
    void update(const Input& input, Play&& play) {
        const bool wasOpened = opened, ready = turnPage(play);
        if (ready) movePen(input, play);
        if (ready && !blocked()) scrollWith(input, play);
        // The frame around the selected Spectrobe moves with the list. While a
        // message is open the last step of the scrolling repeats.
        frame.y -= step;
        if (held && shownIn[frame.cell] != none) storage[shownIn[frame.cell]].flags &= uint8_t(~1);
        if (ready && !blocked() && !closing) pressTabs(input, play);
        if (wasOpened && !framesLeft && !blocked() && !closing) pressDone(input, play);
        if (openMessage != Message::none && !closing) answer(input, play);
    }

    // 0209C68C. The places of the team go to the stored Spectrobes. Those in
    // the incubator keep theirs.
    void store() {
        for (unsigned i = 0; i < storage.size(); ++i) {
            const auto end = shownIn.begin() + teamSize;
            const auto found = std::find(shownIn.begin(), end, int16_t(i));
            auto& location = storage[i].location;
            if (found != end) location = found - shownIn.begin() == childPlace ? 1 : uint8_t(found - shownIn.begin() + 2);
            else if (location < 8) location = 0;
        }
    }

private:
    SpectrobeStorage& storage;
    bool tutorial, childInParty;
    std::array<std::array<int16_t, listSize + 4>, 2> lists;
    std::array<int16_t, cells> shownIn;
    Page openPage = grown, nextPage = grown;
    uint8_t framesLeft = turnFrames; // Until the page is open.
    bool hinted = false, opened = false;
    Message openMessage = Message::none;
    bool cursorOnYes = false, closing = false;

    int scrolled = 0, before = 0, step = 0;
    bool held = false, sliding = false;
    unsigned selected = 1;
    std::optional<uint8_t> place;
    int chosen = none, shown = none;
    Cursor frame;
    Target over, from; // `from` is where the dragged Spectrobe was.

    bool occupied(int index) const { return index != none && storage[index].species; }
    bool fainted(int index) const { return index != none && !storage[index].hp; }
    bool blocked() const { return openMessage != Message::none; }

    template <class Play>
    void say(Message message, Play&& play) {
        openMessage = message;
        play(Sound::message);
    }

    // 0209B550 and 0209B608
    void startPage(Page page) {
        held = sliding = hinted = false;
        scrolled = before = 0;
        selected = 1;
        place.reset();
        frame = {};
        over = from = {};
        chosen = shown = lists[page][1];
        std::copy_n(lists[page].begin(), listCells, shownIn.begin() + firstListCell);
    }

    // 0209DAD8 and 0209D9F0. The list slides out and, with the other page, in
    // again. Returns whether the controls react in this frame.
    template <class Play>
    bool turnPage(Play&& play) {
        if (!framesLeft) return true;
        if (--framesLeft == turnFrames) startPage(nextPage);
        if (!framesLeft) {
            openPage = nextPage;
            // 0209F16C
            if (!opened && tutorial && !childInParty) say(Message::welcome, play);
            opened = true;
        }
        return false;
    }

    // 0209D498
    template <class Play>
    void movePen(const Input& input, Play&& play) {
        if (closing || blocked()) return;
        if (held) {
            if (input.released) {
                if (over.valid) {
                    play(Sound::accept);
                    drop(play);
                }
                held = over.valid = false;
            } else {
                over.valid = hover(input.x, input.y);
            }
        }
        if (!input.pressed) return;
        if (overList(input.x, input.y)) {
            const unsigned entry = entryAt(input.x, input.y);
            if (!entry || entry > listSize) return;
            play(Sound::step);
            select(input.x, input.y);
            from = {true, uint16_t(frame.cell), uint16_t(selected)};
            place.reset();
            shown = chosen;
            held = true;
        } else if (const auto found = placeAt(input.x, input.y)) {
            play(Sound::step);
            from = {true, *found, fromTeam};
            place = found;
            shown = shownIn[*found];
            held = true;
        }
    }

    static bool overList(int x, int y) { return Box{0, listTop, 240, 122}.contains(x, y); }
    int rowAt(int y) const { return std::min((scrolled + y - listTop) / cellSize, lastRow); }
    static int columnAt(int x) { return std::min(x / cellSize, int(columns) - 1); }
    static unsigned cellOf(int row, int column) { return firstListCell + unsigned(row) % rows * columns + unsigned(column); }
    int centerOf(int row) const { return listTop + cellSize / 2 + row * cellSize - scrolled; }
    // 0209B668
    unsigned entryAt(int x, int y) const { return unsigned(rowAt(y) * int(columns) + columnAt(x)); }

    // 0209B990
    std::optional<uint8_t> placeAt(int x, int y) const {
        static constexpr Box places[] = {{4, 9, 32, 32},   {44, 9, 32, 32},  {84, 28, 32, 32}, {124, 28, 32, 32},
                                         {164, 28, 32, 32}, {204, 28, 32, 32}, {52, 24, 32, 32}};
        for (uint8_t i = openPage == children ? childPlace : 0; i < (openPage == children ? teamSize : childPlace); ++i)
            if (places[i].contains(x, y)) return i;
        return {};
    }

    // 0209BC64. Scrolls until the center of a row is well inside the list.
    void showRow(int center, int lowest, int target) {
        if (center < 94) scrolled = std::max(scrolled - (94 - center), 0);
        else if (center > lowest) scrolled = std::min(scrolled + center - target, scrollLimit);
    }

    // 0209BA40. Missing while the player drags a Spectrobe. The list then only
    // moves until the row at its edge is in view, which is loaded. But when the
    // selected cell is just above the list and the pen comes near, the list jumps
    // back to it, and the cells still hold the row four further down.
    void refresh() {
        const int top = scrolled / cellSize;
        for (unsigned i = 0; i < listCells; ++i)
            shownIn[firstListCell + (unsigned(top) % rows * columns + i) % listCells] =
                lists[openPage][unsigned(top) * columns + i > listSize ? 0 : unsigned(top) * columns + i];
    }

    // 0209BB00
    void select(int x, int y) {
        const int row = rowAt(y), column = columnAt(x), center = centerOf(row);
        selected = entryAt(x, y);
        showRow(center, 160, 152);
        const int edge = column == 0 ? 8 : column == int(columns) - 1 ? -8 : 0;
        frame = {column * cellSize + cellSize / 2 + edge, center + 8, cellOf(row, column)};
        chosen = shownIn[frame.cell];
        refresh();
    }

    // 0209B6DC. The list scrolls when the pen is near its upper or lower edge.
    bool hover(int x, int y) {
        if (overList(x, y) && entryAt(x, y) <= listSize) {
            unsigned cell = frame.cell, entry = selected;
            if (Box{frame.x - 32, frame.y - 32, 64, 64}.contains(x, y)) {
                showRow(frame.y, 160, 152);
            } else {
                const int row = rowAt(y);
                cell = cellOf(row, columnAt(x));
                entry = entryAt(x, y);
                showRow(centerOf(row), 168, 168);
            }
            return aim(cell, entry);
        }
        const auto found = placeAt(x, y);
        return found && aim(*found, fromTeam);
    }
    bool aim(unsigned cell, unsigned entry) {
        if (cell == from.cell) return false;
        over.cell = uint16_t(cell);
        over.entry = uint16_t(entry);
        return true;
    }

    // 0209BFDC
    template <class Play>
    void drop(Play&& play) {
        if (!occupied(shownIn[from.cell]) && !occupied(shownIn[over.cell])) return;
        if (!over.entry) putAway(play);
        else exchange(play);
        refresh();
        for (const auto& side : {from, over})
            if (side.entry == selected) chosen = shown = shownIn[side.cell];
        if (!childInParty && occupied(shownIn[childPlace])) childInParty = true;
    }

    void describeSelected() { chosen = shown = lists[openPage][selected]; }

    // 0209C0E4. Moves a Spectrobe to the start of the list.
    template <class Play>
    void putAway(Play&& play) {
        auto& list = lists[openPage];
        unsigned end = from.entry;
        int16_t moved;
        if (from.entry == fromTeam) {
            moved = shownIn[from.cell];
            if (childInParty && fainted(moved)) return say(Message::fainted, play);
            if (childInParty && openPage == children) return say(Message::keepChild, play);
            if (!occupied(moved)) return play(Sound::refuse);
            for (end = 1; end < fromTeam && occupied(list[end]);) ++end;
            storage[moved].location = 0;
            shownIn[from.cell] = list[0];
        } else {
            moved = list[from.entry];
            if (!occupied(moved)) return play(Sound::refuse);
        }
        std::copy_backward(list.begin() + 1, list.begin() + end, list.begin() + end + 1);
        list[1] = moved;
        if (from.entry == fromTeam) describeSelected();
    }

    // 0209C31C
    template <class Play>
    void exchange(Play&& play) {
        auto& list = lists[openPage];
        if (from.entry == fromTeam && over.entry == fromTeam) return std::swap(shownIn[from.cell], shownIn[over.cell]);
        if (from.entry != fromTeam && over.entry != fromTeam) return std::swap(list[from.entry], list[over.entry]);

        const bool fromList = from.entry != fromTeam;
        const auto& listed = fromList ? from : over;
        auto& inTeam = shownIn[fromList ? over.cell : from.cell];
        if (openPage == grown && fainted(inTeam)) return say(Message::fainted, play);
        if (openPage == children && childInParty && !occupied(shownIn[listed.cell])) return say(Message::keepChild, play);
        if (occupied(inTeam)) return std::swap(inTeam, list[listed.entry]);
        // Into an empty place. The rest of the list moves up.
        inTeam = list[listed.entry];
        std::copy(list.begin() + listed.entry + 1, list.begin() + listSize + 1, list.begin() + listed.entry);
        list[listSize] = list[0];
        if (selected >= listed.entry) describeSelected();
    }

    // 0209E6C4, 0209E4E8 and 0209E8C4
    template <class Play>
    void scrollWith(const Input& input, Play&& play) {
        static constexpr Box up{243, 67, 13, 10}, down{243, 183, 13, 10}, bar{243, 78, 13, 104};
        const int beyond = scrolled % cellSize;
        if (input.pressed && up.contains(input.x, input.y)) {
            play(Sound::step);
            scrolled = std::max(scrolled - (beyond ? beyond : cellSize), 0);
            refresh();
        }
        if (input.pressed && down.contains(input.x, input.y)) {
            play(Sound::step);
            scrolled = std::min(scrolled + cellSize - beyond, scrollLimit);
            refresh();
        }
        if (input.released) sliding = false;
        if (input.pressed && bar.contains(input.x, input.y)) sliding = true;
        if (sliding) {
            scrolled = std::min((std::clamp(input.y, 86, 174) - 86) * 28, scrollLimit);
            refresh();
        }
        step = scrolled - before;
        before = scrolled;
    }

    // 0209ECA4, 0209F074 and 0209EF10. The arrow and the tab of the other page turn it.
    template <class Play>
    void pressTabs(const Input& input, Play&& play) {
        static constexpr Box arrow{181, 0, 16, 16}, tabs[] = {{92, 0, 44, 16}, {136, 0, 44, 16}};
        const Page other = openPage == grown ? children : grown;
        const bool onArrow = input.pressed && arrow.contains(input.x, input.y);
        if (onArrow) play(Sound::accept);
        if (openPage == children && tutorial && !childInParty && !hinted) {
            say(Message::childHint, play);
            hinted = true;
        }
        if (!onArrow) {
            if (!input.pressed || !tabs[other].contains(input.x, input.y)) return;
            play(Sound::accept);
        }
        held = over.valid = false;
        nextPage = other;
        framesLeft = 2 * turnFrames + 1;
    }

    // 0209E9D0. Without one of the first two Spectrobes the game asks first.
    template <class Play>
    void pressDone(const Input& input, Play&& play) {
        const bool done = input.pressed && Box{208, 0, 48, 24}.contains(input.x, input.y);
        if (!done && !input.back) return;
        if (!occupied(shownIn[0]) && !occupied(shownIn[1])) return say(Message::emptyTeam, play);
        play(Sound::leave);
        closing = true;
    }

    // 020A0030 and 020A0408
    template <class Play>
    void answer(const Input& input, Play&& play) {
        if (openMessage != Message::emptyTeam) {
            if (input.pressed || input.anyKey) openMessage = Message::none;
            return;
        }
        static constexpr Box yesBox{60, 173, 40, 20}, noBox{133, 173, 40, 20};
        std::optional<bool> picked;
        if (input.pressed) {
            if (yesBox.contains(input.x, input.y)) picked = true;
            else if (noBox.contains(input.x, input.y)) picked = false;
            if (!picked) return;
            if (*picked != cursorOnYes) {
                play(Sound::step);
                cursorOnYes = *picked;
                return;
            }
        } else {
            if (input.left || input.right) {
                if (cursorOnYes != input.left) play(Sound::step);
                cursorOnYes = input.left;
            }
            if (!input.accept) return;
        }
        play(Sound::accept);
        if (cursorOnYes) closing = true;
        else openMessage = Message::none;
    }
};

} // namespace spectrobes::battle
