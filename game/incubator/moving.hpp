#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "../save/collection.hpp"
#include "chamber.hpp"

// The screen on which the player moves Spectrobes between a chamber, the team
// and the storage (ASUE, ARM9 overlay 2, scene 020AE1F8).
namespace spectrobes::incubator {

class Moving {
public:
    enum class Step : uint8_t { start, choose, leave, ask, wait, closed };
    enum class Pen : uint8_t { free, partner, bar, arrow };
    enum class Sound : uint8_t { pick = 1, accept = 2, cancel = 3, refuse = 11 };
    // Why a Spectrobe may not move.
    enum class Refusal : uint8_t {
        none,
        unconscious, // One of the two has no health.
        needsChild,  // Only a child can go along with the player,
        childInTeam, // and a child cannot fight.
        notYet,      // Nobody can move before the first child goes along.
    };

    // Two places of the chamber, six in the team, and the child that goes along.
    static constexpr int chamberPlaces = 2, childPlace = 8, places = 9;
    static constexpr int16_t nobody = -1;

    // One of the places above, or an entry of the list. Entry 0 always is free
    // and takes a Spectrobe into the storage.
    struct Spot {
        bool listed = false;
        int index = 0;
        bool inChamber() const { return !listed && index < chamberPlaces; }
        bool operator==(const Spot& o) const { return listed == o.listed && index == o.index; }
    };
    struct Input {
        bool pressed = false, released = false; // The pen, in this frame.
        int x = 0, y = 0;
        bool accept = false, back = false, left = false, right = false;
        bool key = false; // Any key was pressed.
    };

    // 020B061C. Who lives where is only noted in the records.
    Moving(const SpectrobeStorage& storage, unsigned chamber) : chamber(uint8_t(chamber)) {
        shown.fill(nobody);
        list.assign(1, nobody);
        for (std::size_t i = 0; i < storage.size(); ++i) {
            const auto& record = storage[i];
            const auto found = int16_t(i);
            if (record.location == 0) {
                list.push_back(found);
            } else if (record.location < Chamber::firstLocation) {
                shown[record.location == 1 ? childPlace : record.location] = found;
            } else if (record.location == Chamber::firstLocation + chamber) {
                // Should both claim the same place, the second one moves aside.
                const int place = record.flags >> 3 & 1;
                shown[shown[place] == nobody ? place : 1 - place] = found;
            }
        }
        list.resize(listSize, nobody);
        pack(storage);
    }

    Step step() const { return current; }
    Pen pen() const { return held; }
    Spot source() const { return from; }
    // Where the dragged Spectrobe would go now.
    Spot target() const { return to; }
    bool overTarget() const { return held == Pen::partner && hits; }
    // The details on the screen belong to this one.
    Spot selected() const { return chosen; }
    int scroll() const { return scrolled; }
    bool yes() const { return answer; }
    Refusal refusal() const { return refused; }
    // A place in the storage or `nobody`.
    int16_t at(Spot spot) const { return spot.listed ? list[unsigned(spot.index)] : shown[unsigned(spot.index)]; }
    const std::vector<int16_t>& entries() const { return list; }

    // Once per frame. `childJoined` is save+0x58.
    template <class Play>
    void update(const Input& input, const SpectrobeStorage& storage, bool childJoined, Play&& play) {
        switch (current) { // 020B661C
        case Step::start:
            answer = false;
            refused = Refusal::none;
            current = Step::choose;
            break;
        case Step::choose: break;
        case Step::leave: // 020ADF50
            // The player needs at least one fighter.
            if (childJoined && free(storage, {false, 2}) && free(storage, {false, 3})) {
                current = Step::ask;
                play(Sound::refuse);
            } else {
                current = Step::wait;
            }
            break;
        case Step::ask: ask(input, play); break;
        case Step::wait: // 020ADED0
            if (++waited > 30) current = Step::closed;
            break;
        case Step::closed: return;
        }

        // 020B2EB8. The message goes, and the same tap can already do more.
        if (input.key || input.pressed) refused = Refusal::none;
        back(input, play);
        drag(input, storage, childJoined, play);
        pushArrow(input, play);
        moveBar(input);
    }

    // 020B02E0 and 020B02A0. Once the player has left.
    void store(SpectrobeStorage& storage) const {
        auto locate = [&](int16_t who, unsigned location) {
            if (who != nobody) storage[unsigned(who)].location = uint8_t(storage[unsigned(who)].species ? location : 0);
        };
        for (const auto who : list) locate(who, 0);
        for (int place = 0; place < places; ++place)
            locate(shown[unsigned(place)], place < chamberPlaces ? Chamber::firstLocation + chamber : place == childPlace ? 1 : unsigned(place));
        for (unsigned place = 0; place < chamberPlaces; ++place)
            if (shown[place] != nobody) {
                auto& flags = storage[unsigned(shown[place])].flags;
                flags = uint8_t((flags & ~8) | place << 3);
            }
        for (auto& record : storage) record.flags &= ~1;
    }

    // For a caller with the pictures of moving_pictures.hpp, which move the list and the pen themselves.
    bool pick(int x, int y, int& scroll) {
        scrolled = scroll;
        const bool any = pick(Input{false, false, x, y});
        scroll = scrolled;
        return any;
    }
    bool aim(int x, int y, int scroll) {
        scrolled = scroll;
        return aim(Input{false, false, x, y});
    }
    Refusal release(const SpectrobeStorage& storage, bool childJoined) {
        const auto why = check(storage, childJoined);
        if (why == Refusal::none) exchange(storage);
        return why;
    }

private:
    static constexpr int listSize = 261, lastEntry = 256, columns = 5, tile = 48, listTop = 96;
    static constexpr int barTop = 104, barSteps = 62, rowsPerStep = 39, maximumScroll = barSteps * rowsPerStep;

    uint8_t chamber;
    std::array<int16_t, places> shown{};
    std::vector<int16_t> list;
    Step current = Step::start;
    Pen held = Pen::free;
    Spot from, to, chosen{true, 1};
    bool hits = false, answer = false;
    Refusal refused = Refusal::none;
    int scrolled = 0, waited = 0;

    int16_t& spot(Spot s) { return s.listed ? list[unsigned(s.index)] : shown[unsigned(s.index)]; }
    const SpectrobeRecord& record(const SpectrobeStorage& storage, Spot s) const {
        static const SpectrobeRecord none{};
        return at(s) == nobody ? none : storage[unsigned(at(s))];
    }
    bool free(const SpectrobeStorage& storage, Spot s) const { return !record(storage, s).species; }

    // 020B0494. Closes the gaps of the list.
    void pack(const SpectrobeStorage& storage) {
        auto used = [&](int16_t who) { return who != nobody && storage[unsigned(who)].species; };
        for (auto gap = list.begin() + 1;; ++gap) {
            gap = std::find_if_not(gap, list.end(), used);
            const auto next = std::find_if(gap, list.end(), used);
            if (next == list.end()) return;
            std::iter_swap(gap, next);
        }
    }

    // 020AF944 and 020AFA34 with the table at 020B73B0.
    static int placeAt(const Input& at) {
        static constexpr struct { int x, y; } corners[places] = {
            {82, 2}, {134, 2}, {2, 46}, {35, 46}, {75, 46}, {108, 46}, {141, 46}, {174, 46}, {214, 46}};
        for (int i = 0; i < places; ++i)
            if (at.x >= corners[i].x && at.x < corners[i].x + 32 && at.y >= corners[i].y && at.y < corners[i].y + 32) return i;
        return -1;
    }
    // 020AF9C4
    int entryAt(const Input& at) const {
        if (at.x < 0 || at.x >= columns * tile || at.y < listTop || at.y >= 192) return -1;
        const int entry = (at.y + scrolled - listTop) / tile * columns + at.x / tile;
        return entry <= lastEntry ? entry : -1;
    }

    // 020B2CBC
    template <class Play>
    void back(const Input& input, Play&& play) {
        if (current != Step::choose || held != Pen::free) return;
        if (!input.back && !(input.pressed && input.x >= 216 && input.y < 21)) return;
        current = Step::leave;
        play(Sound::cancel);
    }

    // 020B1060
    template <class Play>
    void drag(const Input& input, const SpectrobeStorage& storage, bool childJoined, Play&& play) {
        if (current != Step::choose) return;
        if (held == Pen::partner) {
            if (input.released) {
                if (hits) drop(storage, childJoined, play);
                held = Pen::free;
                hits = false;
            } else {
                hits = aim(input);
            }
        }
        if (input.pressed && pick(input)) {
            held = Pen::partner;
            play(Sound::pick);
        }
    }

    // 020B00A0
    bool pick(const Input& input) {
        const int entry = entryAt(input), place = placeAt(input);
        if (entry > 0) {
            // The list moves until the whole row is in view, 020AF69C.
            const int row = entry / columns * tile;
            scrolled = std::clamp(scrolled, std::max(row - 40, 0), row);
            from = {true, entry};
        } else if (place >= 0) {
            from = {false, place};
        } else {
            return false;
        }
        chosen = from;
        return true;
    }

    // 020AFEE0. Every move starts or ends in the chamber.
    bool aim(const Input& input) {
        const int entry = entryAt(input), place = placeAt(input);
        if (from.inChamber() && entry >= 0) to = {true, entry};
        else if (place >= 0 && Spot{false, place}.inChamber() != from.inChamber()) to = {false, place};
        else return false;
        return true;
    }

    // 020AFE70
    template <class Play>
    void drop(const SpectrobeStorage& storage, bool childJoined, Play&& play) {
        refused = check(storage, childJoined);
        if (refused == Refusal::none) exchange(storage);
        play(refused == Refusal::none ? Sound::accept : Sound::refuse);
    }

    // 020AFCB8. Species below 100 are children.
    Refusal check(const SpectrobeStorage& storage, bool childJoined) const {
        const auto& a = record(storage, from);
        const auto& b = record(storage, to);
        if (!childJoined) return Refusal::notYet;
        if ((a.species && !a.hp) || (b.species && !b.hp)) return Refusal::unconscious;
        if (from.listed || to.listed) return Refusal::none;
        const auto leaving = (from.inChamber() ? a : b).species;
        const bool child = leaving && leaving < 100;
        if ((from.inChamber() ? to : from).index == childPlace) return child ? Refusal::none : Refusal::needsChild;
        return child ? Refusal::childInTeam : Refusal::none;
    }

    // 020AFAD8
    void exchange(const SpectrobeStorage& storage) {
        const auto first = list.begin();
        if (to == Spot{true, 0} && !free(storage, from)) {
            // It becomes the first one, and the others move up to the next gap.
            auto gap = first + 1;
            while (gap < first + lastEntry && !free(storage, {true, int(gap - first)})) ++gap;
            std::copy_backward(first + 1, gap, gap + 1);
            list[1] = spot(from);
            spot(from) = list[0];
            return;
        }
        std::swap(spot(from), spot(to));
        // The gap that it leaves in the list moves to the end.
        if (from.listed && free(storage, from) && !free(storage, to))
            std::rotate(first + from.index, first + from.index + 1, first + lastEntry + 1);
    }

    // 020B1568
    template <class Play>
    void pushArrow(const Input& input, Play&& play) {
        if (held == Pen::arrow && input.released) held = Pen::free;
        if (current != Step::choose || held != Pen::free || !input.pressed || input.x < 242) return;
        const bool up = input.y >= 92 && input.y < 108, down = input.y >= 176 && input.y < 194;
        if (!up && !down) return;
        held = Pen::arrow;
        play(Sound::pick);
        const int beyond = scrolled % tile;
        scrolled = up ? std::max(scrolled - (beyond ? beyond : tile), 0) : std::min(scrolled + tile - beyond, maximumScroll);
    }

    // 020B16F4
    void moveBar(const Input& input) {
        if (held == Pen::bar && input.released) held = Pen::free;
        else if (current == Step::choose && held == Pen::free && input.pressed && std::abs(input.x - 250) <= 6 &&
                 input.y >= barTop && input.y <= 182)
            held = Pen::bar;
        if (held == Pen::bar) scrolled = std::clamp(input.y - 8 - barTop, 0, barSteps) * rowsPerStep;
    }

    // 020AE000. Whether to leave without a fighter. The first tap on an answer
    // selects it and the second one confirms it.
    template <class Play>
    void ask(const Input& input, Play&& play) {
        bool confirmed = false;
        if (input.pressed) {
            const bool row = std::abs(input.y - 178) <= 16;
            const bool onYes = row && std::abs(input.x - 60) <= 16, onNo = row && std::abs(input.x - 180) <= 16;
            if (onYes || onNo) {
                confirmed = answer == onYes;
                answer = onYes;
            }
            if (confirmed) play(answer ? Sound::accept : Sound::cancel);
        } else {
            if (input.accept) play(answer ? Sound::accept : Sound::cancel);
            // An arrow in the same frame wins, but the sound was already heard.
            const bool moves = answer ? input.right : input.left;
            confirmed = input.accept && !moves;
            if (moves) answer = !answer;
        }
        if (confirmed) current = answer ? Step::wait : Step::start;
    }
};

} // namespace spectrobes::incubator
