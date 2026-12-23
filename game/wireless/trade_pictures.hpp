// What the offers of a trade over the wireless link show (ASUE, overlay 7): the sprites (020B52F4) and their callbacks
// (020B6CA8 to 020B804C and 020BBB34 to 020BC824), files, numbers, texts and models. The upper screen has both
// offers, or the entry that the pen holds. The rules are in trade_offers.hpp and trade_list.hpp.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "../storage/spectrobe_list_pictures.hpp"
#include "trade_offers.hpp"
#include "wireless_sprites.hpp"

namespace spectrobes {

struct TradePictures {
    using Sprite = sprites::Sprite;
    using Category = TradeList::Category;
    using Phase = TradeOffers::Phase;
    using Pen = TradeOffers::Pen;
    using Panel = list_screen::Panel;
    enum Side { own, other };

    struct Offer {
        bool made = false;
        int element = 0;                 // of a Spectrobe
        int value = 0;                   // of a fossil
        bool flag = false;               // of a fossil
    };
    // What the callbacks see and change
    struct View {
        bool open = true;
        int step = 0;                    // of the scene (+1580)
        Category category = Category::spectrobes;
        Phase phase = Phase::browse;
        Pen pen = Pen::free;
        int order = 0, count = 0, selected = -1;
        TradeList::Entry entry{};        // the one that the pen holds
        std::array<uint8_t, 256> ranks{};   // of all entries, if they are parts
        std::array<int8_t, 4> ratings{};
        uint16_t traits = 0;             // of the species (+78), as in the Spectrobe list
        int bubbleX = 0, bubbleY = 0, barAt = 0, scroll = 0, limit = 1, tabDelay = 0;
        bool yes = false;
        std::array<Offer, 2> offers{};
        int signal = 0;                  // 0204CA74
        bool pressed = false, held = false, shoulder = false;
        int x = 0, y = 0;                // the pen
        constexpr int element() const { return traits & 7; }
        constexpr int form() const { return traits >> 3 & 15; }
        constexpr int family() const { return traits >> 7 & 15; }
        constexpr int talents() const { return traits >> 11; }
    };

    // 020BCC54 and 020BD254. The list, with the paper and the frames of the Spectrobe list. Spectrobes and parts have the color of
    // their element, fossils are filled or empty. The place of the selected entry stays blank, because the pen holds it.
    static constexpr list_screen::Patterns patterns{0x020E6184, 0x020E5E9C, 0x020E438C};
    static constexpr int palette(Category category, int id, int element) {
        if (category == Category::fossils) return id ? 12 : 13;
        return id ? (element + 11) & 15 : 15;
    }
    static constexpr bool blank(int entry, int selected) { return entry == selected; }

    // 020BC6A0
    template <class Word> static void placeTab(Sprite& s, const View& v, Word&& word) {
        const bool front = int(s.data) == v.order;
        s.y = list_screen::tabPlace(front);
        s.active = tabLook(int(s.data), front, word);
        list_screen::restart(s, word);
    }

    template <class Word, class Event> static void update(uint32_t callback, Sprite& s, View& v, Word&& word, Event&& event) {
        using list_screen::move;
        using list_screen::show;
        using wireless::hide;
        if (!wireless::stays(s, v.open)) return;
        const int data = int(s.data);
        const bool chosen = v.pen == Pen::entry;
        // After the exchange only the received offer is left. It stands on the left.
        const bool returned = v.phase == Phase::returned || v.phase == Phase::resuming;
        const auto shownIf = [&](bool shown) { if (!shown) hide(s); };
        const auto lookOf = [&](uint32_t table, int i) { show(s, word(table + 4 * uint32_t(i)), word); };
        const auto stand = [&](int side, int left, int right, int y) {
            if (side == other) move(s, returned ? left : right, y);
            else if (returned) hide(s);
        };
        const auto label = [&](int left, int right, int y) {
            if (chosen) hide(s);
            else stand(data, left, right, y);
        };
        const auto bubble = [&](int dx, int dy) {
            if (chosen) move(s, v.bubbleX + dx, v.bubbleY + dy);
            else hide(s);
        };
        switch (callback) {
        case 0x020CB018: return;
        // The strength of the signal, by what the upper screen shows
        case 0x020B7DB4: return chosen ? lookOf(0x020DAB08, v.signal) : hide(s);
        case 0x020B7E74: return chosen ? lookOf(0x020DAAD8, v.signal) : hide(s);
        case 0x020B7F34: return chosen ? hide(s) : lookOf(0x020DAAC8, v.signal);

        // The offers
        case 0x020B75F8:
            if (chosen) return hide(s);
            if (v.offers[unsigned(data)].made) lookOf(0x020E5D90, v.offers[unsigned(data)].element);
            else hide(s);
            return stand(data, 84, 220, 71);
        case 0x020B6D34:
            if (chosen) return hide(s);
            if (v.offers[unsigned(data)].made) lookOf(0x020E4E50, v.offers[unsigned(data)].flag);
            else hide(s);
            return stand(data, 56, 192, 136);
        case 0x020B6E84: {  // two digits of the value
            if (chosen) return hide(s);
            const Offer& offer = v.offers[unsigned(data / 2)];
            if (offer.made) lookOf(0x020E605C, (data % 2 ? offer.value / 10 : offer.value) % 10);
            else hide(s);
            const int right = 8 * (2 - data % 2);
            return stand(data / 2, 55 + right, 191 + right, 112);
        }
        case 0x020B77E0: return label(31, 167, 136);
        case 0x020B789C: return label(79, 215, 112);
        case 0x020B7958: return label(31, 167, 112);
        case 0x020B7A14: return label(16, 152, 4);
        case 0x020B7AD0: return label(20, 152, 109);
        case 0x020B7B8C: return label(48, 184, 40);
        case 0x020B7C48: return label(68, 204, 32);
        case 0x020B7FF4: return shownIf(v.phase == Phase::exchanging);
        case 0x020B804C: return shownIf(v.phase == Phase::asking || v.phase == Phase::accepted || v.phase == Phase::declined);

        // The entry that the pen holds, on the upper screen
        case 0x020B7D04: case 0x020BC4F0: return shownIf(chosen);
        case 0x020B6CA8: return shownIf(chosen && v.shoulder && v.entry.species >= 101);
        case 0x020B7078: return chosen ? lookOf(0x020E4E48, v.entry.rank) : hide(s);
        case 0x020B7118: return chosen ? digit(s, v.entry.quality, data, 0x020E6034, false, word) : hide(s);
        case 0x020B724C: {
            const int rating = v.ratings[unsigned(data)];
            if (!chosen || !v.form() || !rating || rating < -2 || rating > 2) return hide(s);
            const uint32_t look = word(0x020E5E1C + 4 * uint32_t(rating + 2));
            if (s.active == look) return;
            s.y = int32_t(word(0x020DB54C + 4 * uint32_t(rating + 2)));
            return show(s, look, word);
        }
        case 0x020B7388: return shownIf(chosen && v.form());
        case 0x020B7410: return shownIf(chosen && !v.form());
        case 0x020B7498: return chosen && !v.form() ? lookOf(0x020E600C, v.family()) : hide(s);
        case 0x020B755C: return shownIf(chosen && !v.form() && (v.talents() & data));
        case 0x020B7740: return chosen ? lookOf(0x020E5D80, v.element()) : hide(s);

        // The list on the lower screen
        case 0x020BBB34: {  // the kind of a part
            const int entry = v.scroll / 48 * 5 + data;
            if (entry == v.selected || entry >= v.count) return hide(s);
            move(s, entry % 5 * 48 + 8, entry / 5 * 48 + 42 - v.scroll);
            return lookOf(0x020E4F78, v.ranks[unsigned(entry)]);
        }
        case 0x020BBC80: return chosen ? (bubble(-26, -27), lookOf(0x020E4F78, v.entry.rank)) : hide(s);
        case 0x020BBD5C: return bubble(0, 0);
        case 0x020BBDD4: return bubble(0, 20);
        case 0x020BBE50:  // the level, or how many
            if (!chosen) return hide(s);
            bubble((v.category == Category::spectrobes ? -15 : 23) - 4 * data, -26);
            return digit(s, v.entry.quantity, data, 0x020E5FE4, v.category == Category::spectrobes, word);
        case 0x020BC040:
            return list_screen::updateArrow(s, {0x020E3D30, 0x020E3A0C, false, 10}, v.pen == Pen::down && v.pressed, v.scroll, v.limit, word, event);
        case 0x020BC178:
            return list_screen::updateArrow(s, {0x020E3A90, 0x020E3A84, true, 10}, v.pen == Pen::up && v.pressed, v.scroll, v.limit, word, event);
        case 0x020BC2F0:
            return list_screen::updateBar(s, {246, 48, 110, 0x020E3C10, 0x020E3AB4}, v.pen == Pen::bar, v.y, v.pen == Pen::unused || v.pen == Pen::up || v.pen == Pen::down,
                v.barAt, v.scroll, v.limit, word, event);
        case 0x020BC47C: if (!v.step) show(s, 0x020E3A30, word); return;
        case 0x020BC548: return updateTab(s, v, word, event);
        case 0x020BC718:  // what the pen drags
            if (!chosen) hide(s);
            else if (v.held) move(s, v.x, v.y);
            return;
        case 0x020BC7A4: return shownIf(v.phase >= Phase::asking);
        case 0x020BC824:  // the cursor of the question
            if (v.phase < Phase::asking || v.phase > Phase::declined) return hide(s);
            return move(s, v.yes ? 48 : 160, 172);
        }
    }

    struct Record {
        bool lower;
        int16_t x, y;
        uint32_t look, update, data = 0, setup = 0;
    };
    static std::vector<Record> sprites(Category category, int barAt = 0) {
        std::vector<Record> all;
        const auto add = [&](std::initializer_list<Record> more) { all.insert(all.end(), more); };
        const auto both = [&](int left, int right, int y, uint32_t a, uint32_t b, uint32_t update) {
            add({{false, int16_t(left), int16_t(y), a, update, own}, {false, int16_t(right), int16_t(y), b, update, other}});
        };
        constexpr uint32_t still = 0x020CB018;
        constexpr uint32_t ownFrame = 0x020E5884, otherFrame = 0x020E5914;
        const bool spectrobes = category == Category::spectrobes, parts = category == Category::parts;
        if (spectrobes) {
            // 020B69AC, the page of a Spectrobe
            add({{false, 0, 128, 0x020E3ACC, 0x020B6CA8}, {false, 0, 128, 0x020E3AD8, 0x020B6CA8}, {false, 12, 12, 0x020E3BF8, 0x020B7D04},
                {false, 212, 18, 0x020E3B5C, 0x020B7388}, {false, 96, 42, 0x020E3C04, 0x020B7740}, {false, 217, 40, 0x020E3CA0, 0x020B755C, 8},
                {false, 200, 56, 0x020E3BA4, 0x020B755C, 4}, {false, 234, 56, 0x020E3C04, 0x020B755C, 2}, {false, 217, 72, 0x020E3C58, 0x020B755C, 16},
                {false, 219, 8, 0x020E3B2C, 0x020B7498}, {false, 231, 25, 0x020E3AE4, 0x020B7410}});
            for (uint32_t i = 0; i < 4; ++i) add({{false, int16_t(188 + 16 * i), 74, 0x020E3C28, 0x020B724C, i}});
            both(20, 204, 32, ownFrame, otherFrame, 0x020B7C48);
            both(20, 220, 71, 0x020E4FA8, 0x020E4FA8, 0x020B75F8);
            add({{false, 240, 176, 0x020E3CAC, 0x020B7DB4}});
        } else if (parts) {
            add({{false, 4, 140, 0x020E3BF8, 0x020B7D04}});
            both(40, 184, 40, ownFrame, otherFrame, 0x020B7B8C);
            both(8, 152, 109, 0x020E57D0, 0x020E57D0, 0x020B7AD0);
            add({{false, 240, 176, 0x020E3CAC, 0x020B7DB4}});
        } else {
            add({{false, 72, 0, 0x020E3078, 0x020B7D04}, {false, 200, 60, 0x020E2FA0, 0x020B7D04}, {false, 232, 60, 0x020E2BD4, 0x020B7118, 0},
                {false, 224, 60, 0x020E2BD4, 0x020B7118, 1}, {false, 200, 104, 0x020E2AF0, 0x020B7D04}, {false, 218, 104, 0x020E2F70, 0x020B7078},
                {false, 192, 40, 0x020E2BEC, 0x020B7D04}});
            both(40, 184, 40, ownFrame, otherFrame, 0x020B7B8C);
            both(24, 167, 112, 0x020E5A94, 0x020E5A94, 0x020B7958);
            for (uint32_t i : {1, 0, 3, 2}) add({{false, int16_t(63 + 144 * (i / 2) - 8 * (i % 2)), 112, 0x020E54F4, 0x020B6E84, i}});
            both(71, 215, 112, 0x020E5524, 0x020E5524, 0x020B789C);
            both(24, 167, 136, 0x020E5A70, 0x020E5A70, 0x020B77E0);
            both(48, 192, 136, 0x020E5344, 0x020E5344, 0x020B6D34);
            add({{false, 240, 176, 0x020E2E5C, 0x020B7E74}});
        }
        add({{false, 0, 171, 0x020E4EF4, 0x020B7A14, own}, {false, 152, 4, 0x020E4FF0, 0x020B7A14, other}, {false, 104, 72, 0x020E4FD8, 0x020B804C},
            {false, 104, 72, 0x020E5758, 0x020B7FF4}, {false, 240, 176, 0x020E589C, 0x020B7F34}, {true, 160, 172, 0x020E3AA8, 0x020BC824},
            {true, 0, 140, 0x020E3AF0, 0x020BC7A4}, {true, 128, 80, 0x020E3C7C, 0x020BC718}});
        constexpr uint32_t tabs[]{0x020E3C4C, 0x020E3D24, 0x020E3B38, 0x020E3BEC};
        for (uint32_t i = 0; i < 4; ++i) {  // Only Spectrobes have more than one order.
            if (spectrobes) add({{true, int16_t(24 * i), 0, tabs[i], 0x020BC548, i, 0x020BC6A0}});
            else add({{true, int16_t(24 * i), 0, 0x020E3CC4, still}});
        }
        add({{true, 129, 17, 0x020E3A18, 0x020BC4F0}, {true, 113, 1, 0x020E3A48, still}, {true, 208, -8, 0x020E3A3C, 0x020BC47C}, {true, 168, 0, 0x020E3CD0, still},
            {true, 246, int16_t(barAt + 48), 0x020E3C10, 0x020BC2F0}, {true, 246, 38, 0x020E3A90, 0x020BC178}, {true, 246, 182, 0x020E3D30, 0x020BC040}});
        for (uint32_t i = 0; i < 3; ++i) add({{true, 0, 0, 0x020E3A00, 0x020BBE50, i}});
        add({{true, 128, 80, spectrobes ? 0x020E3C64u : 0x020E3B98u, 0x020BBDD4}});
        if (parts) add({{true, 0, 0, 0x020E3CDC, 0x020BBC80}});
        add({{true, 128, 80, spectrobes ? 0x020E3BB0u : 0x020E3A24u, 0x020BBD5C}});
        if (parts) for (uint32_t i = 0; i < 20; ++i) add({{true, 0, 0, 0x020E3CDC, 0x020BBB34, i}});
        return all;
    }

    // The files of the screen (020B8F28, then 020B6148). `data` is the second address of a layer: palettes for the
    // layers 0 to 3, a map for others.
    enum class To : uint8_t { data, tiles };
    struct File {
        int number;
        To to;
        int layer, tile = 0;
    };
    static std::vector<File> offerFiles(Category category) {
        return {{0x704, To::data, 0}, {0x6F5, To::tiles, 5}, {0x718, To::data, 16}, {0x719, To::data, 17}, {0x715 + int(category), To::data, 15}, {0x705, To::data, 1},
            {0x6F1, To::tiles, 12}};
    }
    static std::vector<File> listFiles(Category category, bool exchanged) {
        std::vector<File> all{{0x6E3, To::data, 2}, {0x6DD, To::tiles, 8}, {0x6ED, To::data, 18}, {0x6EE, To::data, 19}, {0x6E2, To::data, 3}, {0x6D6, To::tiles, 13}};
        if (exchanged) all.insert(all.end(), {{0x71A + int(category), To::data, 15}, {0x71D, To::data, 16}, {0x71E, To::data, 17}});
        return all;
    }
    // 020B9CC8, 020B9EA4 and 020BA044. The page of an entry, which for the first two categories is the one of the
    // Spectrobe list. A fossil's map has a picture of 12 by 3 tiles from (10,0) added, and three lines cleared.
    static std::vector<File> pageFiles(Category category, bool grown) {
        using List = SpectrobeListPictures;
        if (category == Category::fossils)
            return {{0x6C9, To::data, 0}, {0x6C1, To::tiles, 5}, {0x6D4, To::data, 15}, {0x6D1, To::data, 16}, {0x6CE, To::data, 17}, {0x6C6, To::data, 1}, {0x6BB, To::tiles, 12}};
        std::vector<File> all;
        if (category == Category::spectrobes) {
            const auto f = List::pageFiles(grown);
            all = {{f[0], To::data, 0}, {f[1], To::tiles, 5}, {List::marksFile, To::tiles, 5, List::marksTile}, {f[2], To::tiles, 5, 576}, {f[3], To::data, 15},
                {f[4], To::data, 16}, {f[5], To::data, 17}};
        } else {
            for (const auto& f : List::partFiles) all.push_back({f.number, f.slot == 5 ? To::tiles : To::data, f.slot});
        }
        all.insert(all.end(), {{0x6DE, To::data, 1}, {0x6D5, To::tiles, 12}});
        return all;
    }

    // Texts. Rows of the panels `offer...` and `page...` on layer 5 are 32 tiles apart if they have two lines.
    static constexpr int title(Category category) { return category == Category::spectrobes ? 0x43F : category == Category::parts ? 0x440 : 0x443; }
    static constexpr Panel titlePanel{8, 672, 1, 8, 17, 2, 0, 0};
    static constexpr Panel message{8, 480, 6, 28, 0, 0, 4, 0};               // 020B8B44
    static constexpr int question = 0x473;                                  // 020B8CB0, with the two answers after it
    static constexpr int received(Category category) { return 0x477 + int(category); }  // once the exchange is done
    // 020BAEAC: name, species and part of a Spectrobe. 020BACE8: a part and its species. 020BABF8: a fossil
    static constexpr std::array<Panel, 3> offerTexts(int side) {
        const auto at = [&](int tile) { return uint16_t(tile + 64 * side); };
        return {{{5, at(0x220), 1, 6, 17, 2, 0, 0}, {5, at(0x229), 1, 8, 17, 2, 0, 0}, {5, at(0x231), 1, 8, 17, 2, 0, 0}}};
    }
    static constexpr std::array<Panel, 2> partTexts(int side) {
        const auto at = [&](int tile) { return uint16_t(tile + 64 * side); };
        return {{{5, at(0x2A0), 2, 12, 17, 0, 0, 0}, {5, at(0x2AC), 2, 12, 17, 0, 0, 0}}};
    }
    // 020BA880. The other pages have the texts of the Spectrobe list.
    static constexpr Panel fossilName{5, 800, 3, 12, 0, 0, 0, 6};
    // 020B90E0, 020B922C and 020B9390. The portrait of an offer on layer 12, four strips of four tiles, and its palette
    static constexpr int portrait(int side, int strip) { return 0x2C + 16 * side - 4 * strip; }
    static constexpr int portraitPalette(int side) { return 12 + side; }

    // 020BA138 and 020BA2D4 with 020BA414. Numbers on the map of layer 15 keep their leading zeros.
    struct Number {
        int value, digits, first, column, line;  // `first` is the map entry of a zero, `column` is the last digit's.
    };
    // `raised` is -17 for the one that was received.
    template <class Record> static std::vector<Number> offerNumbers(const Record& r, int side, int moved = 0) {
        constexpr int tiles = 0x20A;
        const auto at = [&](int left, int right) { return (side ? right : left) + moved; };
        return {{r.level, 3, tiles, at(12, 24), 7}, {r.health, 3, tiles, at(5, 24), 13}, {r.maximum, 3, tiles, at(9, 28), 13}, {r.attack, 3, tiles, at(7, 26), 16},
            {r.defense, 3, tiles, at(7, 26), 19}};
    }
    template <class Record> static std::vector<Number> pageNumbers(const Record& r, int first, int second) {
        std::vector<Number> all;
        for (const auto& n : SpectrobeListPictures::numbers(r, first, second)) all.push_back({n.value, n.digits, 0xA000 + n.style, n.column, n.line});
        return all;
    }
    template <class Put> static void draw(const Number& n, Put&& put) {
        int value = n.value < 0 ? -n.value : n.value;
        for (int i = 0; i < n.digits; ++i, value /= 10) put(n.column - i, n.line, uint16_t(n.first + value % 10));
    }

    // 020B9A8C and 020B987C. Spectrobes and parts have the models of the Spectrobe list. A fossil's stands still.
    struct FossilModel {
        int model, texture;
        int32_t scale = 0x2000;
    };
    static constexpr FossilModel fossilModel(int id) { return {0x45F + id - 501, 0x449 + id - 501}; }
    // A window with a picture for the language, if it has one, shows during the exchange (020B7D5C).
    static constexpr uint32_t windowLook(int language) { return language == 1 ? 0x020E5398 : language >= 2 && language <= 5 ? 0x020E4FC0 : 0; }

private:
    template <class Word> static uint32_t tabLook(int tab, bool front, Word&& word) { return word((front ? 0x020E5D30 : 0x020E5D40) + 4 * uint32_t(tab)); }
    template <class Word> static void digit(Sprite& s, int value, int place, uint32_t looks, bool zeros, Word&& word) {
        for (int i = 0; i < place; ++i) value /= 10;
        if (zeros || value || !place) list_screen::show(s, word(looks + 4 * uint32_t(value % 10)), word);
        else wireless::hide(s);
    }
    template <class Word, class Event> static void updateTab(Sprite& s, View& v, Word&& word, Event&& event) {
        const int tab = int(s.data);
        if (v.pen == Pen::sort && !v.tabDelay && tab == v.x / 24 && tab != v.order) {
            v.tabDelay = 8;
            v.order = tab;
            event.turned();
            event.sound(1);
        }
        if (v.tabDelay <= 0) return;
        const bool front = tab == v.order;
        list_screen::show(s, tabLook(tab, front, word), word);
        list_screen::slideTab(s, front, v.tabDelay);
    }
};

} // namespace spectrobes
