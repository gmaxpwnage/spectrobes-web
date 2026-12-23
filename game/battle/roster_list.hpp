// The two lists of Seq_TeamSel (overlay 8) as its sprites work on them: which record each cell and place shows, how the
// list scrolls, and what happens to a Spectrobe that the player drops. TeamSelection has the same rules without the state
// that the sprites share.
#pragma once

#include <algorithm>
#include <array>

#include "roster_sprites.hpp"

namespace spectrobes::team_list {

struct RosterList {
    enum class Refusal { none, fainted, keepChild, nothing };  // 020B1E28, 020B1E1C and a sound

    static constexpr int16_t limit = 2388, fromTeam = 257;
    static constexpr unsigned listed = 256, room = 260, nobody = 256;  // the record after the stored ones is blank (020AF3D0)

    Roster& r;
    Records& pool;
    std::array<std::array<unsigned, room>, 2> lists{};  // +0xB8

    // 02097FB8 and 02097EBC. `category` is the halfword at +78 of the row in the species table.
    template <class Category>
    void open(Category&& category) {
        for (auto& list : lists) list.fill(nobody);
        r.entries.fill(nobody);
        std::array<unsigned, 2> count{};
        for (unsigned i = 0; i < listed; ++i) {
            r.stored[i] = i;
            const Record& one = pool[i];
            if (const uint8_t at = one[0x13]; at == 0) {
                const unsigned page = category(speciesTableRow(pages::number(one))) >> 3 & 15 ? 0 : 1;
                lists[page][++count[page]] = i;
            } else if (at <= 7) {
                r.entries[at == 1 ? 6 : at - 2u] = i;
            }
        }
    }
    // 0209B550 and 0209B608
    void reset(int16_t page) {
        r.flags = r.wait = r.scroll = r.scrolled = r.step = 0;
        r.frameX = 72, r.frameY = 102, r.cell = 10, r.entry = 1;
        r.touchX = r.touchY = r.fromCell = r.fromEntry = 0, r.fromMark = roster::noMark;
        r.overX = r.overY = r.overCell = r.overEntry = 0, r.overMark = roster::noMark;
        r.place = r.fromPlace = Roster::noPlace, r.rowY = 74;
        const auto& list = lists[unsigned(page)];
        r.entries[Roster::chosen] = r.entries[Roster::onShow] = list[1];
        std::copy_n(list.begin(), Roster::cells, r.entries.begin() + Roster::firstCell);
    }

    bool filled(int16_t cell) const { return pages::number(pool[r.entries[unsigned(cell)]]); }
    bool awake(int16_t cell) const { return halfword(pool[r.entries[unsigned(cell)]], 2); }
    void showAgain(unsigned entry) { r.entries[Roster::chosen] = r.entries[Roster::onShow] = entry; }

    // 0209BA40: the cells take the rows in view.
    void refresh() {
        const auto& list = lists[r.page & 1];
        const unsigned top = unsigned(r.scroll / 48);
        for (unsigned i = 0; i < Roster::cells; ++i) {
            const unsigned entry = top * Roster::columns + i;
            r.entries[(top % Roster::rows * Roster::columns + i) % Roster::cells + Roster::firstCell] = list[entry > listed ? 0 : entry];
        }
    }
    // 0209BC64: a row near an edge comes into view.
    void showRow(int y, bool dragged) {
        if (y < 94) r.scroll = int16_t(std::max(r.scroll - (94 - y), 0));
        else if (y > (dragged ? 168 : 160)) r.scroll = int16_t(std::min<int>(r.scroll + y - (dragged ? 168 : 152), limit));
    }
    struct Spot { int column, row, cell, x, y; };
    Spot spot(int x, int y) const {
        const int column = std::min(x / 48, 4), row = std::min((r.scroll + y - 70) / 48, 51);
        return {column, row, row % 4 * 5 + column + int(Roster::firstCell), column * 48 + 24, (row - r.scroll / 48) * 48 + 94 - r.scroll % 48};
    }
    // 0209BB00
    void select(int16_t x, int16_t y) {
        const auto at = spot(x, y);
        r.entry = roster::entryAt(r, {0, x, y});
        showRow(at.y, false);
        r.frameX = int16_t(at.x + (at.column == 0 ? 8 : at.column == 4 ? -8 : 0)), r.frameY = int16_t(at.y + 8);
        r.cell = int16_t(at.cell);
        showAgain(r.entries[unsigned(at.cell)]);
    }
    // 0209B6DC. False if the pen is not over the list.
    bool hover(int16_t x, int16_t y) {
        const Pen pen{0, x, y};
        if (!pages::within(pen, 0, 70, 240, 122)) return false;
        if (roster::entryAt(r, pen) >= fromTeam) return false;
        const bool own = pages::within(pen, r.frameX - 32, r.frameY - 32, 64, 64);
        const auto at = spot(x, y);
        const int cell = own ? r.cell : at.cell;
        showRow(own ? r.frameY : at.y, !own);
        r.overX = int16_t(own ? r.frameX : at.x), r.overY = int16_t(own ? r.frameY : at.y);
        if (cell == r.fromCell) {
            r.overMark = roster::noMark, r.flags &= ~2;
            return true;
        }
        r.overCell = int16_t(cell), r.overEntry = own ? r.entry : roster::entryAt(r, pen);
        r.overMark = own || r.overEntry ? 3 : 4;
        r.fromPlace = Roster::noPlace, r.flags |= 2;
        return true;
    }
    // 0209E6C4 and 0209E4E8
    void scrollUp() {
        const int beyond = r.scroll % 48;
        r.scroll = int16_t(std::max(r.scroll - (beyond ? beyond : 48), 0));
        refresh();
    }
    void scrollDown() {
        r.scroll = int16_t(std::min<int>(r.scroll + 48 - r.scroll % 48, limit));
        refresh();
    }

    // 0209BFDC. `child` tells whether the player has a child along, and becomes true with the first one.
    Refusal drop(bool& child) {
        if (r.page >= 2) return Refusal::none;
        const int16_t from = r.fromCell, over = r.overCell, fromEntry = r.fromEntry, overEntry = r.overEntry;
        if (!filled(from) && !filled(over)) return Refusal::none;
        const auto refusal = !fromEntry ? putAway(over, overEntry, child) : !overEntry ? putAway(from, fromEntry, child) : exchange(child);
        refresh();
        if (fromEntry == r.entry) showAgain(r.entries[unsigned(from)]);
        if (overEntry == r.entry) showAgain(r.entries[unsigned(over)]);
        if (!child && filled(6)) child = true;
        return refusal;
    }
    // 0209C68C: where each Spectrobe is. Those in the incubator, from 8 on, stay there.
    void store() {
        for (unsigned i = 0; i < listed; ++i) {
            const auto end = r.entries.begin() + 7, found = std::find(r.entries.begin(), end, i);
            auto& at = pool[i][0x13];
            if (found != end) at = found - r.entries.begin() == 6 ? 1 : uint8_t(found - r.entries.begin() + 2);
            else if (at < 8) at = 0;
        }
    }

private:
    // 0209C0E4: to the start of the list
    Refusal putAway(int16_t cell, int16_t entry, bool child) {
        auto& list = lists[unsigned(r.page)];
        auto& own = r.entries[unsigned(cell)];
        int end = entry;
        unsigned moved;
        if (entry == fromTeam) {
            if (child && !awake(cell)) return Refusal::fainted;
            if (child && r.page == 1) return Refusal::keepChild;
            if (!filled(cell)) return Refusal::nothing;
            for (end = 1; end < fromTeam && pages::number(pool[list[unsigned(end)]]);) ++end;
            moved = own;
        } else {
            moved = list[unsigned(entry)];
            if (!pages::number(pool[moved])) return Refusal::nothing;
        }
        std::copy_backward(list.begin() + 1, list.begin() + std::max(end, 1), list.begin() + std::max(end, 1) + 1);
        list[1] = moved;
        if (entry == fromTeam) pool[moved][0x13] = 0, own = list[0];
        if (entry == fromTeam || r.entry < entry) showAgain(list[unsigned(r.entry)]);
        return Refusal::none;
    }
    // 0209C31C
    Refusal exchange(bool child) {
        auto& list = lists[unsigned(r.page)];
        const bool fromPlace = r.fromEntry == fromTeam, overPlace = r.overEntry == fromTeam;
        auto &from = r.entries[unsigned(r.fromCell)], &over = r.entries[unsigned(r.overCell)];
        if (fromPlace && overPlace) return std::swap(from, over), Refusal::none;
        if (!fromPlace && !overPlace) return std::swap(list[unsigned(r.fromEntry)], list[unsigned(r.overEntry)]), Refusal::none;
        const int16_t place = fromPlace ? r.fromCell : r.overCell, cell = fromPlace ? r.overCell : r.fromCell;
        const int16_t entry = fromPlace ? r.overEntry : r.fromEntry;
        auto& own = r.entries[unsigned(place)];
        if (r.page == 0 && !awake(place)) return Refusal::fainted;
        if (r.page == 1 && !filled(cell) && child) return Refusal::keepChild;
        if (filled(place)) return std::swap(own, list[unsigned(entry)]), Refusal::none;
        own = list[unsigned(entry)];
        std::copy(list.begin() + entry + 1, list.begin() + listed + 1, list.begin() + entry);
        list[listed] = list[0];
        if (r.entry >= entry) showAgain(list[unsigned(r.entry)]);
        return Refusal::none;
    }
};

} // namespace spectrobes::team_list
