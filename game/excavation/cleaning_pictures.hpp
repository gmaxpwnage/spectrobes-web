// The sprites and files of the screen where a fossil is cleaned (ASUE, overlay 5, 02095A00, 0209D9C0 to 0209E768,
// 0209ED28 and 020A0CA4), with the tools the player owns. The rules are in tools.hpp, scratch.hpp and result.hpp.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "awakening_screen.hpp"

namespace spectrobes::excavation {

struct CleaningPictures {
    static constexpr int tools = 9, language_count = 6;
    struct Sprite {
        uint32_t look;
        int16_t x, y;
        bool operator==(const Sprite& b) const { return look == b.look && x == b.x && y == b.y; }
    };
    // The language of the save to the order of the texts
    static constexpr std::array<uint8_t, language_count> languages{0, 1, 5, 4, 2, 3};  // 020A1A78

    // 02095A00. What is left of each tool: -1 for no end, 0 for one that the player does not own. `counts` are the
    // bytes at 4096 + 1364 of the save, and only the last tool is used up.
    static std::array<int16_t, tools> toolkit(const uint8_t* counts) {
        constexpr std::array<uint16_t, tools> item{0, 0, 0, 0x42, 0x41, 0x40, 0, 0x3F, 0x3E};  // 020AFADC
        std::array<int16_t, tools> left{};
        for (unsigned i = 0; i < tools; ++i) {
            const int count = item[i] ? counts[item[i] - 47] : 0;  // 02013AC0
            left[i] = int16_t(!item[i] ? -1 : i == tools - 1 ? count : -(count != 0));
        }
        return left;
    }
    // 0209F7D0. The rank of the player by the experience
    static constexpr int rank(unsigned experience) {
        constexpr std::array<uint16_t, 6> steps{1500, 5000, 12000, 30000, 50000, 65535};
        int r = 0;
        while (r < 6 && experience >= steps[unsigned(r)]) ++r;
        return r;
    }
    // 0209DA7C. The upper screen: a pointer, three buttons, the three tools at hand with a frame each, and all tools
    static std::vector<Sprite> upper(const std::array<uint16_t, 3>& hand, const std::array<int16_t, tools>& kit) {
        std::vector<Sprite> all{{0x020BA938, -64, -64}, {0x020BA9A4, 240, 11}, {0x020BAAA0, 240, 157}, {0x020BAAAC, 240, 181}};
        for (int i = 0; i < 3; ++i) {
            all.push_back({handLooks[hand[unsigned(i)]], 240, int16_t(44 + 40 * i)});
            all.push_back({0x020BAB54, 240, int16_t(19 + 40 * i)});
        }
        for (int i = 0; i < tools; ++i)
            all.push_back({(kit[unsigned(i)] ? ownedLooks : missingLooks)[unsigned(i)], int16_t(240 + 48 * (i % 3)), int16_t(44 + 40 * (i / 3))});
        return all;
    }

    // 0209DCB8. The lower screen, in the order of making; what is at -64 or 256 is out of sight. `slabs` is the number
    // of layers of rock.
    static std::vector<Sprite> lower(int tool, int rank, int slabs) {
        std::vector<Sprite> all{{pointerLooks[unsigned(tool)], -64, 144}, {0x020BAC5C, -64, 144}, {0x020BAC5C, -64, 144}};
        for (int i = 0; i < 10; ++i) all.push_back({0x020BA890, int16_t(148 + 8 * i), 72});
        all.push_back({0x020BAE6C, 140, 72});
        for (int i = 0; i < 9; ++i)
            all.push_back({i < 3 ? 0x020BAE3Cu : i < 6 ? 0x020BAE30u : 0x020BAE18u, int16_t(i < 4 ? 96 + 8 * i : 72 + 16 * i), 88});
        all.push_back({0x020BAE00, 88, 88});
        for (int i = 0; i < 3; ++i) all.push_back({0x020BA86C, int16_t(192 - 16 * i), 40});
        for (int i = 0; i < 3; ++i) all.push_back({0x020BAE24, int16_t(64 + 16 * i), 152});
        all.push_back({0x020BADF4, 208, 16});
        all.push_back({0x020BAC50, 204, 140});
        for (int i = 0; i < 3; ++i) all.push_back({0x020BAC38, int16_t(152 + 16 * i), 136});
        all.push_back({0x020BABF0, 48, 88});
        for (int i = 0; i < 6; ++i) all.push_back({0x020BAC44, int16_t(18 + 32 * (i / 2) + 12 * (i % 2)), 11});
        all.push_back({rankLooks[unsigned(rank)], 88, 60});
        all.push_back({slabLooks[unsigned(slabs)], 32, 80});
        all.push_back({0x020BABB4, 48, 88});
        all.push_back({curtain, 256, 96});
        all.push_back({0x020BACF8, 1, 175});
        all.push_back({0x020BAD40, 167, 175});
        return all;
    }
    // 020A1AE0. This one runs from right to left without end.
    static constexpr uint32_t curtain = 0x020BAD28;
    static constexpr int run(int x) { return x - 1 < -8 ? 256 : x - 1; }  // in pixels, for a place without a fraction

    // 0209ED28. The result: three words in the language, the number with its sign, and two of the frame
    static std::vector<Sprite> result(int language, int number, bool other) {
        struct Words { uint32_t second, first, third; std::array<uint32_t, 2> last; };
        constexpr std::array<Words, language_count> words{{
            {0, 0, 0, {0x020BAB18, 0x020BA83C}},
            {0x020BADD0, 0x020BADB8, 0x020BA7C4, {0x020BADDC, 0x020BAE90}},
            {0x020BA7E8, 0x020BA8B4, 0x020BA7DC, {0x020BA7B8, 0x020BA80C}},
            {0x020BACC8, 0x020BACA4, 0x020BACB0, {0x020BACE0, 0x020BACD4}},
            {0x020BA968, 0x020BA998, 0x020BA950, {0x020BAB00, 0x020BA974}},
            {0x020BA788, 0x020BAAF4, 0x020BA770, {0x020BA7A0, 0x020BAE48}},
        }};
        const Words& w = words[unsigned(language)];
        std::vector<Sprite> all{{w.first, 376, 56}, {w.second, 318, 80}, {w.third, 318, 104}};
        const std::array<int, 3> digits{number / 100, number % 100 / 10, number % 10};
        bool shown = false;
        for (int i = 0; i < 3; ++i) {
            shown = shown || i == 2 || digits[unsigned(i)];
            all.push_back({digitLooks[unsigned(digits[unsigned(i)])], int16_t(shown ? 449 + 8 * i : -64), 80});
        }
        all.push_back({0x020BAAD0, 473, 80});
        all.push_back({w.last[other], 465, 104});
        all.push_back({0x020BAB0C, 376, 64});
        all.push_back({0x020BA854, 316, 88});
        all.push_back({0x020BA854, 316, 112});
        return all;
    }

    // 0209E300. The files; the lower 6 rows of main background 1 are cleared before the last map of that screen.
    static std::vector<AwakeningScreen::File> files() {
        using Slot = DisplaySlot;
        return {{0x677, Slot::mainColors}, {0x674, Slot::mainTiles + 1}, {0x67D, Slot::mainMap + 1}, {0x67F, Slot::mainMap + 3}, {0x67E, Slot::mainMap + 2},
                {0x678, Slot::mainSpriteColors}, {0x670, Slot::mainSpriteTiles}, {0x676, Slot::subColors}, {0x672, Slot::subTiles}, {0x67C, Slot::subMap},
                {0x67A, Slot::subMap + 1}, {0x679, Slot::subMap + 2}, {0x673, Slot::subTiles + 3}, {0x67B, Slot::subMap + 3},
                {0x675, Slot::subSpriteColors}, {0x66F, Slot::subSpriteTiles}};
    }
    // A mineral has another set of six pictures of 512 bytes: the first or second half of file 0x671 by a bit of its
    // traits. They replace tiles of the lower screen.
    static constexpr uint16_t minerals = 0x671;
    static constexpr int mineralPart(uint32_t traits, int i) { return 512 * (i + (traits & 4 ? 6 : 0)); }
    static constexpr std::array<uint16_t, 6> mineralTiles{0x0AA, 0x0BA, 0x0CA, 0x0DA, 0x0FA, 0x0EA};

private:
    static constexpr std::array<uint32_t, tools> handLooks{0x020BAB6C, 0x020BAA28, 0x020BA8F0, 0x020BA8CC, 0x020BA9EC, 0x020BA9F8, 0x020BA8D8, 0x020BA8E4, 0x020BA908};
    static constexpr std::array<uint32_t, tools> ownedLooks{0x020BA9BC, 0x020BAA88, 0x020BAA7C, 0x020BA92C, 0x020BA9C8, 0x020BAA70, 0x020BA914, 0x020BA8FC, 0x020BA9D4};
    static constexpr std::array<uint32_t, tools> missingLooks{0x020BA848, 0x020BAB30, 0x020BA824, 0x020BAB3C, 0x020BAC68, 0x020BA818, 0x020BA830, 0x020BAB48, 0x020BAC74};
    static constexpr std::array<uint32_t, tools> pointerLooks{0x020BAE84, 0x020BAC20, 0x020BAD88, 0x020BAC14, 0x020BAD94, 0x020BAC08, 0x020BAD70, 0x020BABFC, 0x020BAD7C};
    static constexpr std::array<uint32_t, 6> rankLooks{0x020BABE4, 0x020BAD58, 0x020BABD8, 0x020BAD4C, 0x020BABCC, 0x020BAD64};
    static constexpr std::array<uint32_t, 9> slabLooks{0x020BAD1C, 0x020BABA8, 0x020BAD10, 0x020BAB9C, 0x020BAD34, 0x020BAB90, 0x020BAD04, 0x020BAB84, 0x020BACEC};
    static constexpr std::array<uint32_t, 10> digitLooks{0x020BA89C, 0x020BA8A8, 0x020BA8C0, 0x020BAA04, 0x020BAA10, 0x020BA884, 0x020BAA1C, 0x020BAA58, 0x020BAA64, 0x020BAA94};
};

} // namespace spectrobes::excavation
