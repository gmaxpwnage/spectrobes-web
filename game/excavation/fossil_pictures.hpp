// The sprites of the fossil carousel (ASUE, overlay 5, 020A7968, 020A8F80, 020A953C and 020A9688), and the
// files of the awakened Spectrobe (020A9E74). How the carousel moves is in fossil_carousel.hpp.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "../mobile/mobile_pictures.hpp"
#include "fossil_carousel.hpp"

namespace spectrobes::excavation {

struct FossilPictures {
    static constexpr int slots = 9, middle = 4, hidden = 384;
    struct Place {
        uint32_t look;
        int16_t x = 0, y = 0;
        bool operator==(const Place& b) const { return look == b.look && x == b.x && y == b.y; }
    };
    static constexpr std::array<uint32_t, slots> fossilLooks{0x020BB9C0, 0x020BBB10, 0x020BB7A4, 0x020BB9CC, 0x020BB78C, 0x020BBBB8, 0x020BBBC4, 0x020BB87C, 0x020BB798};
    static constexpr std::array<uint32_t, 10> digitLooks{0x020BB930, 0x020BB900, 0x020BBAF8, 0x020BB93C, 0x020BB8E8, 0x020BBAEC, 0x020BB8F4, 0x020BBAE0, 0x020BB8DC, 0x020BBAD4};
    static constexpr std::array<uint32_t, 10> largeDigitLooks{0x020BBB34, 0x020BBAC8, 0x020BB8D0, 0x020BBABC, 0x020BB90C, 0x020BBAB0, 0x020BBAA4, 0x020BB954, 0x020BB8A0, 0x020BBA98};
    // The bar below the carousel is made of pieces for 16 fossils and one for the rest.
    static constexpr std::array<uint32_t, 16> barLooks{0x020BB870, 0x020BBA68, 0x020BB8C4, 0x020BBA5C, 0x020BB7E0, 0x020BBA50, 0x020BB96C, 0x020BB978,
                                                       0x020BB7D4, 0x020BBA44, 0x020BBB58, 0x020BBA38, 0x020BB7C8, 0x020BBA2C, 0x020BBA20, 0x020BB984};

    // 020B4F28. Odd places are in the upper row, even ones in the lower. The one in the middle is chosen.
    static constexpr Place slot(int i) {
        return {0, int16_t(i < middle ? 40 * i - 40 : i == middle ? 128 : 40 * i - 24), int16_t(i % 2 ? 84 : 120)};
    }

    // 020A88A8. The fossils up to the first empty record
    static int count(const FossilCarousel::Inventory& records) {
        int n = 0;
        while (n < FossilCarousel::capacity && records[unsigned(n)].id) ++n;
        return n;
    }

    // 020A7968. All sprites in the order they are made. Those with the place 0 are put there by `arrange`.
    static std::vector<Place> make(const FossilCarousel::Inventory& records, int current, int owned) {
        std::vector<Place> all{{0x020BBBF4, 96, 144}};
        for (int i = 0; i < slots; ++i) {
            const int level = record(records, current, i).value;
            for (uint32_t look : {digitLooks[unsigned(level / 10)], digitLooks[unsigned(level % 10)], 0x020BBA80u, 0x020BBA74u, fossilLooks[unsigned(i)]})
                all.push_back({look});
        }
        const uint32_t tens = unsigned(owned / 10), ones = unsigned(owned % 10);
        for (const Place& p : {Place{0x020BBB1C, -128, 152}, Place{0x020BB918, 128, 56}, Place{0x020BB918, 128, 24}, Place{0x020BB918, 128, -8},
                               Place{0x020BB924, 128, 0}, Place{largeDigitLooks[tens], 44, 6}, Place{largeDigitLooks[ones], 56, 6},
                               Place{digitLooks[0], 17, 179}, Place{digitLooks[1], 22, 179}, Place{digitLooks[tens], 32, 179}, Place{digitLooks[ones], 37, 179},
                               Place{0x020BB8B8, 30, 176}, Place{0x020BBA8C, 30, 175}, Place{0x020BB894, 30, 175}, Place{0x020BB990, 238, 18}})
            all.push_back(p);
        for (int rest = owned - 1, x = 29; rest > 0; rest -= 16, x += 32) all.push_back({rest < 16 ? barLooks[unsigned(rest)] : barLooks[15], int16_t(x), 162});
        return all;
    }

    // 020A9688. One fossil with the two digits of its level, the dot behind them and the sign of a new one
    struct Slot {
        bool visible = false, chosen = false, fresh = false;
        int tens = 0, ones = 0;
        Place fossil, digits, sign;  // the second digit 6 and the dot 12 further to the right
    };
    static Slot arrange(const FossilCarousel::Inventory& records, int current, int i) {
        const auto& r = record(records, current, i);
        Slot s;
        s.visible = r.id != 0;
        if (!s.visible) return s;
        s.chosen = FossilCarousel::wrap(current + i - middle) == current;
        s.fresh = r.flags & 1;
        s.tens = r.value / 10, s.ones = r.value % 10;
        s.fossil = slot(i);
        s.digits = {0, int16_t(s.fossil.x + (s.chosen ? -36 : -20)), int16_t(s.fossil.y + (s.chosen ? 9 : -24))};
        s.sign = {0, int16_t(s.fossil.x + (s.chosen ? 26 : 12)), int16_t(s.fossil.y + (s.chosen ? 9 : -24))};
        return s;
    }

    // 020A8F80. How far everything at a place moves in one step of a turn; `direction` is 1 for the next fossil.
    static constexpr Place step(int i, int direction) {
        const int way = direction == -1 ? 1 : -1;
        return {0, int16_t(way * (i == middle ? 12 : 10)), int16_t(i % 2 ? 9 : -9)};
    }

    // 020A953C. The handle on the bar with its number, all moving by 2 pixels for each fossil
    struct Handle {
        int x = 0, tens = 0, ones = 0;  // the digits of the number at x-13 and x-8, those of the total at x+2 and x+7
        bool left = false, right = false;
    };
    static constexpr Handle handle(int current) {
        return {30 + 2 * current, (current + 1) / 10, (current + 1) % 10, current != 0, current != FossilCarousel::capacity - 1};
    }

    // 020A9E74. The models of the awakened Spectrobe. A grown one wears up to four pieces of its custom part, whose
    // rows are the words at `partRow` of its own row.
    static constexpr uint16_t firstGrown = 101;
    static constexpr int32_t height = 0x4CC, clipSpeed = 2048;
    static constexpr int pieces = 4;
    static constexpr unsigned partRow(uint8_t flags, unsigned piece) { return MobileModels::partRow(flags) + 4 * piece; }

private:
    static const Awakening::Record& record(const FossilCarousel::Inventory& records, int current, int i) {
        return records[unsigned(FossilCarousel::wrap(current + i - middle))];
    }
};

} // namespace spectrobes::excavation
