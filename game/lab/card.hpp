#pragma once

// Cards of plastic with holes in them were sold with the game. The player lays
// one on the touch screen and taps through its holes: first the four corners,
// whose order tells the side of the card, then three holes of its own.
// 020A4C68, scene Seq_Card of overlay 6.

#include <array>
#include <cstdint>
#include <optional>

#include "../save/collection.hpp"

namespace spectrobes {

constexpr int cardCount = 45;

// Places 0 to 3 are the corners, 4 to 15 the other holes in rows of four.
struct CardCodes {
    std::array<std::array<uint8_t, 4>, 4> sides{};         // 020CE2A4
    std::array<std::array<uint8_t, 3>, cardCount> holes{}; // 020D03C8
    std::array<uint8_t, cardCount> side{};                 // 020CE91C

    // 020A6C0C and 020A6C5C. The order of the taps counts.
    std::optional<int> sideOf(const int8_t* taps) const {
        for (unsigned i = 0; i < sides.size(); ++i)
            if (std::equal(sides[i].begin(), sides[i].end(), taps)) return int(i);
        return std::nullopt;
    }
    std::optional<int> cardOf(int tappedSide, const int8_t* taps) const {
        for (unsigned i = 0; i < holes.size(); ++i)
            if (side[i] == tappedSide && std::equal(holes[i].begin(), holes[i].end(), taps)) return int(i);
        return std::nullopt;
    }
};

// The host supplies sound(id).
class CardReader {
public:
    static constexpr int tapSound = 151, foundSound = 153, refusedSound = 154;

    enum class State : uint8_t { corners, checkingCorners, holes, checkingHoles, found, refused, waiting };

    struct Input {
        int x = 0, y = 0;
        bool pressed = false; // The pen, in this frame.
        bool accept = false;  // Button A, in this frame.
    };

    explicit CardReader(const CardCodes& codes) : codes(codes) {}

    template<class Host>
    void update(const Input& input, Host& host) {
        switch (state) {
        case State::corners:
            tap(input, 4, State::checkingCorners, host);
            break;
        case State::checkingCorners:
            if (const auto found = codes.sideOf(taps.data())) {
                side = *found;
                state = State::holes;
            } else {
                refuse(host);
            }
            break;
        case State::holes:
            tap(input, 7, State::checkingHoles, host);
            break;
        case State::checkingHoles:
            if (const auto found = codes.cardOf(side, taps.data() + 4)) {
                number = *found;
                state = State::found;
                host.sound(foundSound);
            } else {
                refuse(host);
            }
            break;
        case State::refused:
            if (--wait == 0) state = State::waiting;
            break;
        case State::waiting:
            if (input.pressed || input.accept) reset();
            break;
        case State::found:
            break;
        }
    }

    void reset() {
        state = State::corners;
        count = 0;
    }

    State current() const { return state; }
    int card() const { return number; } // Valid once it is found.
    int tapCount() const { return count; }
    int place(int tapped) const { return taps[unsigned(tapped)]; }

private:
    const CardCodes& codes;
    State state = State::corners;
    std::array<int8_t, 7> taps{};
    int count = 0, side = 0, number = 0, wait = 0;

    // 020D9758
    static std::optional<int> placeAt(int x, int y) {
        auto near = [&](int centerX, int centerY, int half) {
            return x >= centerX - half && x < centerX + half && y >= centerY - half && y < centerY + half;
        };
        constexpr int corners[4][2]{{10, 10}, {246, 10}, {246, 182}, {10, 182}};
        for (int i = 0; i < 4; ++i)
            if (near(corners[i][0], corners[i][1], 10)) return i;
        for (int i = 0; i < 12; ++i)
            if (near(53 + i % 4 * 50, 46 + i / 4 * 50, 25)) return 4 + i;
        return std::nullopt;
    }

    // 020A64B0 and 020A62A4. Every place counts once.
    template<class Host>
    void tap(const Input& input, int needed, State next, Host& host) {
        if (input.pressed) {
            const auto place = placeAt(input.x, input.y);
            if (!place || std::find(taps.begin(), taps.begin() + count, *place) != taps.begin() + count) return;
            taps[unsigned(count++)] = int8_t(*place);
            host.sound(tapSound);
        }
        if (count >= needed) state = next;
    }

    template<class Host>
    void refuse(Host& host) {
        state = State::refused;
        wait = 120;
        host.sound(refusedSound);
    }
};

// An entry of the table of cards, 48 bytes each.
struct CardPrize {
    enum Kind : uint8_t { spectrobe, ultimate, customPart, mineral };

    uint16_t number = 0, item = 0;
    uint8_t kind = spectrobe;
    uint8_t limit = 0;       // How often a save accepts the card.
    uint16_t partItem = 0;   // Of a Spectrobe: the custom part that it wears, or 0.
    uint8_t color = 0, level = 0;
    uint16_t hp = 0, attack = 0, defense = 0;
    std::array<uint16_t, 16> name{};
};
static_assert(sizeof(CardPrize) == 48);

struct CardOwner {
    Collection& collection;
    std::array<uint8_t, 35>& battleItems; // save+0x1554, from item 47
    std::array<uint8_t, 72>& minerals;    // save+0x1504, from item 1
    uint8_t& chosenUltimate;              // save+0x1578
    std::array<uint8_t, cardCount>& uses; // save+0x1598
};

// What the other tables say about a prize.
struct CardTables {
    uint16_t partSpecies = 0; // The row of the custom part: the prize itself or the one it wears.
    uint16_t partFlags = 0;   // Bits 1 and 2 are the part's number.
    uint16_t secondsLeft = 0; // The row of the Spectrobe.
};

enum class CardResult : uint8_t { used, storageFull, tooEarly, owned, given }; // The order of the messages.

// 020A6CB0. Ultimate forms can only be received once the story has introduced them (flag 622).
inline CardResult redeem(const CardPrize& prize, unsigned card, const CardTables& tables, bool ultimateKnown, uint16_t timer, CardOwner owner) {
    uint8_t& uses = owner.uses[card];
    if (uses >= prize.limit || (prize.kind == CardPrize::ultimate && uses == 1)) return CardResult::used;

    const uint8_t part = tables.partFlags >> 1 & 3;
    switch (prize.kind) {
    case CardPrize::spectrobe: {
        SpectrobeRecord record;
        record.species = prize.item;
        record.hp = record.maxHp = prize.hp;
        record.attack = prize.attack;
        record.defense = prize.defense;
        record.color = prize.color;
        record.level = prize.level;
        if (prize.partItem) record.flags = uint8_t(part << 1);
        record.name = prize.name;
        if (!owner.collection.store(record, tables.secondsLeft, timer)) return CardResult::storageFull;
        break;
    }
    case CardPrize::ultimate: {
        if (!ultimateKnown) return CardResult::tooEarly;
        uint8_t& owned = owner.battleItems[prize.item - 47u];
        if (owned) return CardResult::owned;
        owned = 1;
        if (!owner.chosenUltimate) owner.chosenUltimate = uint8_t(prize.item);
        break;
    }
    case CardPrize::customPart:
        owner.collection.addPart(tables.partSpecies, part);
        break;
    case CardPrize::mineral: {
        uint8_t& held = owner.minerals[prize.item - 1u];
        if (++held > 99) held = 99;
        break;
    }
    }
    ++uses;
    return CardResult::given;
}

} // namespace spectrobes
