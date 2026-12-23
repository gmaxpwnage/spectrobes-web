#pragma once

#include "trade_list.hpp"

namespace spectrobes {

// The DS sends a whole 64-byte record even for a part or a fossil. The first
// four bytes are replaced in those cases. The rest retain the previous data.
struct TradeExchange {
    using Category = TradeList::Category;
    using Packet = std::array<uint8_t, 64>;
    using Team = std::array<SpectrobeRecord, 7>;

    // Encode words explicitly, since the host need not be little endian.
    static void encode(const SpectrobeRecord& record, Packet& bytes) {
        auto half = [&](int at, uint16_t n) {
            bytes[at] = uint8_t(n);
            bytes[at+1] = uint8_t(n >> 8);
        };
        half(0, record.species);
        half(2, record.hp);
        half(4, record.maxHp);
        half(6, record.hpPoints);
        half(8, record.attack);
        half(10, record.attackPoints);
        half(12, record.defense);
        half(14, record.defensePoints);
        bytes[16] = record.color;
        bytes[17] = record.level;
        bytes[18] = record.flags;
        bytes[19] = record.location;
        half(20, uint16_t(record.secondsLeft));
        half(22, uint16_t(record.secondsLeft >> 16));
        half(24, uint16_t(record.value24));
        half(26, uint16_t(record.value24 >> 16));
        half(28, record.number);
        half(30, record.friendNumber);
        for (int i = 0; i < 16; ++i) half(32 + 2*i, record.name[i]);
    }

    static SpectrobeRecord decode(const Packet& packet) {
        const Bytes bytes{packet.data(), packet.size()};
        SpectrobeRecord record{bytes.half(0), bytes.half(2), bytes.half(4), bytes.half(6),
            bytes.half(8), bytes.half(10), bytes.half(12), bytes.half(14), packet[16], packet[17],
            packet[18], packet[19], bytes.word(20), bytes.word(24), bytes.half(28), bytes.half(30)};
        for (int i = 0; i < 16; ++i) record.name[i] = bytes.half(32 + 2*i);
        return record;
    }

    static void prepare(Category category, int index, const Collection& collection,
                        const map::Save& save, Packet& bytes) {
        if (category == Category::spectrobes) {
            encode(collection.stored[index], bytes);
        } else if (category == Category::parts) {
            bytes[0] = uint8_t(index+1);
            bytes[1] = bytes[2] = bytes[3] = 0;
        } else {
            const auto& fossil = save.fossils[index];
            bytes[0] = uint8_t(fossil.id);
            bytes[1] = uint8_t(fossil.id >> 8);
            bytes[2] = fossil.value;
            bytes[3] = fossil.flags;
        }
    }

    // 020B4954, 020B49A0, 020B4A1C. The trade is applied only when the
    // exchange timer expires. Use the same team-only friendship cleanup as
    // the list's release action (0209F474).
    static bool apply(Category category, int index, const Packet& incoming, Collection& collection,
                      Team& team, map::Save& save, Bytes speciesTable, Bytes partTable, uint16_t timer) {
        const Bytes data{incoming.data(), incoming.size()};
        if (category == Category::spectrobes) {
            if (unsigned(index) >= collection.stored.size()) return false;
            const auto number = collection.stored[index].number;
            removeRecord(collection.stored, index, [](const auto& record) { return record.blank(); });
            for (auto& member : team)
                if (member.friendNumber == number) member.friendNumber = 0;
            const auto record = decode(incoming);
            return collection.store(record, speciesTable.half(80 * speciesTableRow(record.species) + 54), timer);
        }
        if (category == Category::parts) {
            const auto give = partTable.slice(54 * unsigned(index), 54);
            const auto take = partTable.slice(54 * (data.half(0) - 1u), 54);
            if (!give.data || !take.data) return false;
            collection.takePart(give.half(2), give.half(52) >> 1 & 3);
            collection.addPart(take.half(2), take.half(52) >> 1 & 3);
            return true;
        }
        if (unsigned(index) >= save.fossils.size()) return false;
        removeRecord(save.fossils, index, [](const auto& record) { return record.blank(); });
        return save.addFossil({data.half(0), incoming[2], incoming[3]});
    }
};

} // namespace spectrobes
