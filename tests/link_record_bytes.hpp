#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>

#include "../game/wireless/link_record.hpp"

namespace guest_room_test {

// The save from 0x1640 to 0x1B70 as bytes, for the comparison.
struct LinkSaveBytes {
    std::array<uint8_t, 0x530> bytes{};
    uint32_t saveAt = 0;
    LinkSaveBytes(const uint8_t* save, uint32_t saveAt) : saveAt(saveAt) { std::copy_n(save, bytes.size(), bytes.begin()); }

    template<class T>
    static T at(const uint8_t* bytes, unsigned offset) {
        T value;
        std::memcpy(&value, bytes + offset, sizeof value);
        return value;
    }
    static spectrobes::LinkPlayer player(const uint8_t* bytes, unsigned offset) {
        spectrobes::LinkPlayer player;
        std::copy_n(bytes + offset, 22, player.name.begin());
        std::copy_n(bytes + offset + 22, 6, player.address.begin());
        return player;
    }
    static spectrobes::LinkRecord read(const uint8_t* bytes) {
        spectrobes::LinkRecord record;
        std::copy_n(bytes + 4, 6, record.partnerAddress.begin());
        record.hosted = at<uint16_t>(bytes, 10);
        for (unsigned i = 0; i < 2; ++i) std::copy_n(bytes + 12 + 22 * i, 22, record.pairNames[i].begin());
        std::copy_n(bytes + 0x38, 6, record.start.begin());
        record.startMembers = at<uint16_t>(bytes, 0x3E);
        for (unsigned i = 0; i < 16; ++i) {
            auto& entrant = record.entrants[i];
            entrant.player = player(bytes, 0x40 + 36 * i);
            entrant.slot = at<uint16_t>(bytes, 0x40 + 36 * i + 28);
            for (unsigned j = 0; j < 2; ++j) entrant.counters[j] = at<uint16_t>(bytes, 0x40 + 36 * i + 30 + 2 * j);
            entrant.seed = at<uint16_t>(bytes, 0x40 + 36 * i + 34);
        }
        record.guestOrder.fill(-1); // The comparison starts them empty.
        record.seated = at<uint16_t>(bytes, 0x2C0);
        record.reported = at<uint16_t>(bytes, 0x2C2);
        record.timedOut = at<uint16_t>(bytes, 0x2C4);
        record.ownNumber = at<uint16_t>(bytes, 0x2C6);
        for (unsigned i = 0; i < 16; ++i) record.seats[i] = at<int32_t>(bytes, 0x2C8 + 4 * i);
        record.choice = at<uint32_t>(bytes, 0x308);
        record.backFromGame = at<int32_t>(bytes, 0x30C);
        record.playerLimit = at<int32_t>(bytes, 0x310);
        record.members = at<uint16_t>(bytes, 0x314);
        record.kind = at<uint16_t>(bytes, 0x316);
        for (unsigned i = 0; i < 16; ++i) record.players[i] = player(bytes, 0x318 + 28 * i);
        record.tradeCategory = at<int32_t>(bytes, 0x4D8);
        record.tradePending = at<int32_t>(bytes, 0x4DC);
        record.linkOpen = at<int32_t>(bytes, 0x520);
        record.wirelessOn = at<int32_t>(bytes, 0x524);
        record.guestDropped = at<int32_t>(bytes, 0x528);
        record.beaconBusy = at<int32_t>(bytes, 0x52C);
        return record;
    }
    // The guests' entries as the save points at them; the other comparisons start them empty.
    void readOrder(spectrobes::LinkRecord& record) const {
        for (unsigned i = 0; i < 16; ++i) {
            const uint32_t entry = at<uint32_t>(bytes.data(), 0x280 + 4 * i);
            record.guestOrder[i] = int8_t(entry ? (entry - saveAt - 0x1680) / 36 : -1);
        }
    }
    template<class T>
    void put(unsigned offset, T value) { std::memcpy(&bytes[offset], &value, sizeof value); }
    void putPlayer(unsigned offset, const spectrobes::LinkPlayer& player) {
        std::copy(player.name.begin(), player.name.end(), &bytes[offset]);
        std::copy(player.address.begin(), player.address.end(), &bytes[offset + 22]);
    }
    void write(const spectrobes::LinkRecord& record) {
        std::copy(record.partnerAddress.begin(), record.partnerAddress.end(), &bytes[4]);
        put(10, record.hosted);
        for (unsigned i = 0; i < 2; ++i) std::copy(record.pairNames[i].begin(), record.pairNames[i].end(), &bytes[12 + 22 * i]);
        std::copy(record.start.begin(), record.start.end(), &bytes[0x38]);
        put(0x3E, record.startMembers);
        for (unsigned i = 0; i < 16; ++i) {
            putPlayer(0x40 + 36 * i, record.entrants[i].player);
            put(0x40 + 36 * i + 28, record.entrants[i].slot);
            for (unsigned j = 0; j < 2; ++j) put(0x40 + 36 * i + 30 + 2 * j, record.entrants[i].counters[j]);
            put(0x40 + 36 * i + 34, record.entrants[i].seed);
        }
        for (unsigned i = 0; i < 16; ++i)
            put(0x280 + 4 * i, uint32_t(record.guestOrder[i] < 0 ? 0 : saveAt + 0x1680 + 36 * record.guestOrder[i]));
        put(0x2C0, record.seated);
        put(0x2C2, record.reported);
        put(0x2C4, record.timedOut);
        put(0x2C6, record.ownNumber);
        for (unsigned i = 0; i < 16; ++i) put(0x2C8 + 4 * i, record.seats[i]);
        put(0x308, uint32_t(record.choice));
        put(0x30C, int32_t(record.backFromGame));
        put(0x310, int32_t(record.playerLimit));
        put(0x314, record.members);
        put(0x316, record.kind);
        for (unsigned i = 0; i < 16; ++i) putPlayer(0x318 + 28 * i, record.players[i]);
        put(0x4D8, record.tradeCategory);
        put(0x4DC, record.tradePending);
        put(0x520, int32_t(record.linkOpen));
        put(0x524, int32_t(record.wirelessOn));
        put(0x528, int32_t(record.guestDropped));
        put(0x52C, int32_t(record.beaconBusy));
    }
};

} // namespace guest_room_test
