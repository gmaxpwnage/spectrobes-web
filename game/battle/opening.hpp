#pragma once

#include <array>
#include <cstdint>

// How a battle begins (Seq_Battle, overlay 4, the end of 020959FC and 020A3578 to 020A3AA0): the clock, the stage and both
// teams by the kind of battle. The fourth kind are six battles of the developers with fixed teams.
namespace spectrobes::battle {

struct Opening {
    enum Mode : uint16_t { field, course, linked, trial };
    static constexpr uint16_t resumed = 2;              // Bit of save+0x10A8: the battle goes on after another scene.

    // A battle of the developers. The numbers are what 020A3844, 020A98B8, 020B6AA0, 020BB108, 020BD44C and 020BE624 store.
    struct Trial {
        uint16_t stage;
        std::array<uint8_t, 6> equipment;               // Save+0x1574
        std::array<uint16_t, 3> opponents;              // Save+0x1080, four bytes each
        std::array<uint16_t, 2> partners;               // The first two Spectrobes of the party; 0 keeps the saved one.
        uint16_t health;                                // Theirs, if not 0
    };
    static constexpr std::array<Trial, 6> trials{{
        {16, {1, 20, 30, 38, 55, 67}, {47, 48, 49}, {210, 206}, 999},
        {17, {1, 20, 21, 31, 61, 67}, {39, 39, 39}, {0, 0}, 0},
        {0, {10, 20, 30, 46, 61, 75}, {38, 38, 38}, {110, 112}, 0},
        {23, {5, 16, 30, 45, 55, 67}, {401, 402, 403}, {203, 207}, 100},
        {0, {10, 20, 30, 46, 61, 75}, {701, 0, 0}, {110, 112}, 0},
        {35, {6, 16, 26, 39, 55, 67}, {53, 0, 0}, {218, 0}, 0}}};

    // `save` is the saved game. The host has clock(limit), 0209E868, limit(), 02012064 and 02012054 for the link's rule,
    // refresh() and clear(), 0209CD30 and 0209CDB8 for both sides' records, stage(), 020981D4 with the number at
    // save+0x10B2, player(side), 020168A0, opponents(side), 0209CBC8, and stored(side), 0209CA58.
    template<class Host> static void start(uint8_t* save, uint32_t number, Host& host) {
        const auto half = [&](unsigned at) { return uint16_t(save[at] | save[at + 1] << 8); };
        const auto put = [&](unsigned at, uint16_t value) { save[at] = uint8_t(value), save[at + 1] = uint8_t(value >> 8); };
        const auto formation = [&](unsigned side, uint16_t value) { put(0x990 + 888 * side + 0x310, value); };
        const uint16_t mode = half(0x10AA), own = half(0x10CC), foe = half(0x10CE);
        const bool again = half(0x10A8) & resumed;
        if (mode > trial) return;
        if (!again) mode == linked ? host.clock(host.limit()) : host.clock({0, 0});
        again ? host.refresh() : host.clear();
        if (mode == linked) {
            if (!again) put(0x10B2, 18);
            host.stage();
            if (!again) formation(own, 1), formation(foe, 1);
            host.stored(own), host.stored(foe);
            return;
        }
        if (!again && mode == trial) {
            if (number >= trials.size()) return;
            const Trial& t = trials[number];
            if (!number) {  // It opens all parts and has one of every battle item.
                for (unsigned i = 0; i < 8; ++i) save[0x154C + i] = 255;
                for (unsigned i = 0; i < 30; ++i) save[0x1554 + i] = 1;
            }
            put(0x10B2, t.stage);
            host.stage();
            formation(own, 1), formation(foe, 4);
            for (unsigned i = 0; i < t.equipment.size(); ++i) save[0x1574 + i] = t.equipment[i];
            if (!number) put(0x15FC, 999), put(0x15FE, 999);
            for (unsigned i = 0; i < 2; ++i) {
                const unsigned member = 0x1164 + 64 * i;
                if (t.partners[i]) put(member, t.partners[i]);
                if (t.health) put(member + 2, t.health);
                if (number) continue;
                put(member + 4, 999), put(member + 8, 300), put(member + 12, 999);
                // The color and the custom part come from the second and third place of the model viewer's line.
                const unsigned model = 0x1BAA + 10 * i;
                save[member + 16] = save[model + 6];
                save[member + 18] = uint8_t((save[member + 18] & ~6) | (save[model + 8] & 3) << 1);
            }
            for (unsigned i = 0; i < 7; ++i) put(0x1080 + 4 * i, i < 3 ? t.opponents[i] : 0);
        } else {
            if (!again) put(0x10B2, uint16_t(half(0x109C) + 16));
            host.stage();
            if (!again) formation(own, 1), formation(foe, half(0x109E));
        }
        host.player(own), host.opponents(foe);
        // Always the second record, even if that is the player's
        if (!again && mode == trial && !number) put(0x990 + 888 + 48, 94);
    }
};

} // namespace spectrobes::battle
