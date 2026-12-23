#pragma once

#include <array>
#include <bitset>
#include <cstdint>

// What the save keeps of a wireless game, and the players in it (ASUE ARM9
// overlay 7). The guest's and the host's rooms fill it in.
namespace spectrobes {

// A player of a wireless game: a name of 22 bytes and the station's address.
struct LinkPlayer {
    std::array<uint8_t, 22> name{};
    std::array<uint8_t, 6> address{};
};

// What a station shares with the others every frame (work+0x12A2, four bytes a station).
struct LinkShared {
    uint16_t state = 0;
    uint16_t linked = 0; // From the host: the stations linked, bit 0 the host.
};

// 020CA99C: every guest the host counts as linked shows the state.
inline bool guestsShow(const std::array<LinkShared, 16>& shared, uint16_t state) {
    const uint16_t guests = shared[0].linked >> 1;
    for (unsigned slot = 1; slot < 16; ++slot)
        if (guests >> (slot - 1) & 1 && shared[slot].state != state) return false;
    return true;
}

// What the save keeps of a wireless game (save+0x1644 to save+0x1B70).
struct LinkRecord {
    // A one-on-one game, kept when it starts (0x1644): the other player's
    // address, whether this DS hosted, and both players' names.
    std::array<uint8_t, 6> partnerAddress{};
    uint16_t hosted = 0;
    std::array<std::array<uint8_t, 22>, 2> pairNames{};
    // The rules of the game about to start (0x1678): the number of rounds, a
    // second setting (0 to 5 one-on-one, 0 to 3 for 16 players), two switches
    // (bits 0 and 1), and three bytes cleared before the rules are set: in a
    // game of 16 the two players' scores of a match, then the round being
    // played, counted from 0.
    std::array<uint8_t, 6> start{};
    uint16_t startMembers = 0; // 0x167E: who took part when it started.
    // The rounds of a game of 16, by the number of players (020DB0D8).
    static constexpr std::array<uint8_t, 17> rounds{1, 1, 1, 3, 3, 3, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 7};
    // The table of a game of 16 (0x1680, 36 bytes each).
    struct Entrant {
        LinkPlayer player;
        uint16_t slot = 0;
        std::array<uint16_t, 2> counters{}; // Filled in during the game.
        uint16_t seed = 0;                  // 16 less the player's slot.
    };
    std::array<Entrant, 16> entrants{};
    // The guests' entries in slot order (0x18C0; pointers in the game, slots here).
    std::array<int8_t, 16> guestOrder{};
    uint16_t seated = 0;            // 0x1900: the guests given a place in the table of a game of 16.
    uint16_t reported = 0;          // 0x1902: the guests whose results of the round are in.
    uint16_t timedOut = 0;          // 0x1904: the guests dropped when the round ran out of time.
    uint16_t ownNumber = 0;         // 0x1906: this station's number in the game.
    std::array<int32_t, 16> seats{}; // 0x1908: their slots, in the table's order.
    unsigned choice = 0;     // 0x1948: the kind of play.
    int backFromGame = 0;    // 0x194C: the scene comes back from a game.
    int playerLimit = 0;     // 0x1950
    uint16_t members = 0;    // 0x1954: the slots that are taken.
    uint16_t kind = 0;       // 0x1956: the kind of play that guests must ask for.
    std::array<LinkPlayer, 16> players{}; // 0x1958, 28 bytes each.
    int32_t tradeCategory = 0; // 0x1B18: choice from the three trade buttons.
    int32_t tradePending = 0;  // 0x1B1C: set on leaving the offer list for another scene.
    int linkOpen = 0;        // 0x1B60, cleared when the scene gives up on the link.
    int wirelessOn = 0;      // 0x1B64: the wireless library runs.
    int guestDropped = 0;    // 0x1B68: a guest left after the start.
    int beaconBusy = 0;      // 0x1B6C: the host's beacon is being changed.

    // 020CB050: a new player takes the lowest free slot within the limit.
    void addPlayer(const LinkPlayer& player) {
        const std::bitset<16> taken(members);
        if (int(taken.count()) >= playerLimit) return;
        for (int slot = 0; slot < playerLimit && slot < 16; ++slot) {
            if (taken[slot]) continue;
            players[slot] = player;
            members |= uint16_t(1u << slot);
            return;
        }
    }

    // The game starts (020C52AC for a guest, 020C5E90 for the host): the save
    // keeps who takes part.
    void begin(bool hosting, uint16_t ownNumber) {
        if (choice <= 1) {
            hosted = hosting;
            partnerAddress = players[hosting ? 1 : 0].address;
            for (unsigned i = 0; i < 2; ++i) pairNames[i] = players[i].name;
        } else if (choice == 2) {
            enterAll(ownNumber);
        }
        // 020CABB8
        if (choice == 0 || choice == 2) {
            start[0] = choice == 0 ? 1 : rounds[std::bitset<16>(startMembers).count()];
            start[1] = 2;
            for (unsigned i = 2; i < start.size(); ++i) start[i] = 0;
        }
    }

private:
    // 020CA9F4: the table of a game of 16.
    void enterAll(uint16_t number) {
        entrants = {};
        for (int slot = 0; slot < playerLimit && slot < 16; ++slot) {
            if (!(members >> slot & 1)) continue;
            auto& entrant = entrants[slot];
            entrant.player = players[slot];
            entrant.slot = uint16_t(slot);
            entrant.seed = uint16_t(16 - slot);
        }
        unsigned count = 0;
        guestOrder.fill(-1);
        for (int slot = 1; slot < 16; ++slot)
            if (members >> slot & 1) guestOrder[count++] = int8_t(slot);
        startMembers = members;
        ownNumber = number;
    }
};

} // namespace spectrobes
