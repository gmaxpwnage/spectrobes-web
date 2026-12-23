#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../save/collection.hpp"
#include "../items/list_screen.hpp"
#include "../core/resources.hpp"

// The list of the stored Spectrobes (ASUE, ARM9 overlay 7, scene 0209CB8C). The
// player picks one to look at or to release. The same scene lists the custom
// parts that the player has collected.
namespace spectrobes {

class SpectrobeList {
public:
    enum class Purpose : uint8_t { view, release, parts };
    enum class Order : uint8_t { family, species, element, level };
    enum class Step : uint8_t { choose, ask, tell, leave, closed };
    using Sound = list_screen::Sound;
    using Pen = list_screen::Pen;
    using Team = std::array<SpectrobeRecord, 7>;
    struct Input : list_screen::Input {
        bool held = false; // The pen touches the screen, or L or R is down.
    };

    // `speciesTable` has 80 bytes for each species.
    SpectrobeList(Purpose purpose, const Collection& collection, Bytes speciesTable)
        : purpose(purpose), speciesTable(speciesTable) {
        tiles.limit = purpose == Purpose::parts ? 1192 : 2344;
        tiles.barTop = 48;
        tiles.barSize = 110;
        fill(collection);
    }

    Step step() const { return current; }
    Pen pen() const { return held; }
    Order order() const { return sorted; }
    // Places in the storage, or numbers in `Collection::partCounts`.
    const std::vector<uint16_t>& entries() const { return listed; }
    int selected() const { return selection; }
    int scroll() const { return tiles.scrolled; }
    bool yes() const { return question.yes; }
    int tabDelay() const { return tabWait; }
    int bubbleX() const { return tiles.bubbleX; }
    int bubbleY() const { return tiles.bubbleY; }
    // The player leaves to look at the selected Spectrobe.
    bool opensViewer() const { return opened; }

    // Once per frame. The player can release Spectrobes after event 162.
    template <class Play>
    void update(const Input& input, Collection& collection, Team& team, bool mayRelease, Play&& play) {
        const bool leaves = current == Step::leave || current == Step::closed;
        act(input, collection, team, mayRelease, play);
        if (leaves) return;
        turn(input, collection, play);
        tiles.scroll(held, input, play);
    }
    // 0209F10C alone. The sprites of the tabs and of the bar do the rest: they call the two functions below.
    template <class Play>
    void act(const Input& input, Collection& collection, Team& team, bool mayRelease, Play&& play) {
        switch (current) {
        case Step::choose:
            if (held == Pen::free) press(input, play);
            else if (held == Pen::entry) drop(input, mayRelease, play);
            else if (input.released) held = Pen::free;
            break;
        case Step::ask:
            if (const auto yes = question.update(input, play)) {
                if (*yes) release(collection, team);
                deselect();
            }
            break;
        case Step::tell:
            if (input.pressed || input.accept) {
                play(Sound::accept);
                deselect();
            }
            break;
        case Step::leave: // 0209FE08
            if (--framesLeft <= 0) current = Step::closed;
            return;
        case Step::closed: return;
        }
        if (tabWait) --tabWait;
    }
    void turnTo(Order other, const Collection& collection) {
        sorted = other;
        tabWait = 8;
        sort(collection);
    }
    void scrollTo(int place) { tiles.scrolled = place; }
    int limit() const { return tiles.limit; }

private:
    Purpose purpose;
    Bytes speciesTable;
    std::vector<uint16_t> listed;
    Order sorted = Order::family;
    Step current = Step::choose;
    Pen held = Pen::free;
    list_screen::TileList tiles;
    list_screen::Question question{48, 160};
    int selection = -1, tabWait = 0, framesLeft = 0;
    bool opened = false;

    // 020A00B4 and 0209FFB8
    void fill(const Collection& collection) {
        listed.clear();
        if (purpose == Purpose::parts) {
            for (uint16_t i = 0; i < partKinds; ++i)
                if (collection.partCounts[i]) listed.push_back(i);
            return; // These are in order already.
        }
        for (uint16_t i = 0; i < collection.stored.size(); ++i)
            if (collection.stored[i].species && !collection.stored[i].location) listed.push_back(i);
        sort(collection);
    }

    // 020A039C with the comparisons at 020A04C8, 020A04A8, 020A0488 and
    // 020A0468. Equal ones keep the order they had before.
    void sort(const Collection& collection) {
        auto key = [&](uint16_t place) {
            const auto& record = collection.stored[place];
            switch (sorted) {
            case Order::family: return record.species % 100 * 10 + record.species / 100 % 10;
            case Order::species: return int(record.species);
            case Order::element: return speciesTable.half(80 * speciesTableRow(record.species) + 78) & 7;
            case Order::level: return -record.level;
            }
            return 0;
        };
        std::stable_sort(listed.begin(), listed.end(), [&](uint16_t a, uint16_t b) { return key(a) < key(b); });
    }

    void deselect() {
        current = Step::choose;
        selection = -1;
        held = Pen::free;
    }

    void leave(bool toViewer) {
        opened = toViewer;
        framesLeft = toViewer ? 0 : 40;
        current = Step::leave;
    }

    // 0209F708
    template <class Play>
    void press(const Input& input, Play&& play) {
        static constexpr list_screen::Box bar{240, 48, 256, 182}, up{240, 35, 256, 48}, down{240, 182, 256, 192};
        static constexpr list_screen::Box tabs{0, 0, 96, 32}, back{192, 0, 256, 20};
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
            if (chosen >= int(listed.size())) return;
            held = Pen::entry;
            selection = chosen;
            tiles.reveal(chosen);
            play(Sound::move);
        }
    }

    // 0209F570. With L or R the description stays open after the player lets go.
    template <class Play>
    void drop(const Input& input, bool mayRelease, Play&& play) {
        if (input.held) return;
        if (purpose == Purpose::parts || !input.released || !list_screen::overCircle(input, 129, 17)) return deselect();
        if (purpose == Purpose::release && !mayRelease) {
            current = Step::tell;
            play(Sound::refuse);
            return;
        }
        play(Sound::accept);
        if (purpose == Purpose::view) return leave(true);
        current = Step::ask;
        question.yes = false;
    }

    // 0209F388 and 0209F474. A Spectrobe of the team forgets its friend.
    //
    // The stored ones should forget it too. But for each used place i of the
    // storage, the original looks for the number at save+0x1142+64*i, where the
    // team is, and not in the storage. From place 7 on it can so clear a number
    // that has nothing to do with Spectrobes. This is not copied.
    void release(Collection& collection, Team& team) {
        const auto place = listed[unsigned(selection)];
        const auto number = collection.stored[place].number;
        removeRecord(collection.stored, place, [](const auto& record) { return record.blank(); });
        for (auto& member : team)
            if (member.friendNumber == number) member.friendNumber = 0;
        fill(collection);
    }

    // 0209D900. The four tabs sort the list.
    template <class Play>
    void turn(const Input& input, const Collection& collection, Play&& play) {
        const auto tab = Order(input.x / 24);
        if (purpose == Purpose::parts || held != Pen::tab || tabWait || tab > Order::level || tab == sorted) return;
        turnTo(tab, collection);
        play(Sound::move);
    }

    static constexpr unsigned partKinds = 138;
};

} // namespace spectrobes
