// The keyboard for names in the app (overlay 5, 020AA858 and 020ADFE0 to 020AEC40): its tables, sheets and sprites on the
// lower screen. The rules are in game/excavation/name_keyboard.hpp. The awakening and the page of a stored Spectrobe use it.
#pragma once

#include <cstring>

#include "../excavation/name_pictures.hpp"
#include "../console/console.hpp"

namespace app {
namespace dig = excavation;

class NameKeys {
public:
    using Sprite = sprites::Sprite;
    using Keyboard = dig::NameKeyboard;
    using Names = dig::NamePictures;
    using Slot = dig::DisplaySlot;

    dig::KeyboardTables tables;
    Sprite* exit = nullptr;

    NameKeys(Console& c, std::vector<Sprite>& all, sprites::Host& h, dig::NameEntry::Kind k, Keyboard& rules)
        : console(c), sprites(all), host(h), kind(k), keyboard(rules) {
        auto* to = reinterpret_cast<uint8_t*>(&tables);
        constexpr std::pair<uint32_t, uint32_t> parts[] = {
            {0x020B9390, 600}, {0x020B8B00, 60}, {0x020B95E8, 624}, {0x020B9258, 312}, {0x020B9168, 240}, {0x020B9858, 636}, {0x020B9AD4, 672},
            {0x020B8C2C, 84}, {0x020B8AD0, 48}, {0x020B83BC, 24}, {0x020B8ED8, 208}, {0x020B8D98, 104}, {0x020B8B8C, 80}, {0x020B8E00, 106},
            {0x020B9088, 224}, {0x020B8FA8, 224}, {0x020B8B3C, 80}, {0x020B8E6C, 108}};
        for (const auto& [from, bytes] : parts) std::memcpy(to, console.memory.at(from, bytes), bytes), to += bytes;
    }
    // 020AB6E8, after the files of Names::lowerFiles
    void load() {
        for (unsigned i = 0; i < sheets.size(); ++i) sheets[i] = Console::need(console.localized, Names::sheets[i]);
        showPage(), showName();
    }
    void place() {  // 020AA858
        std::vector<Sprite*> all;
        for (const auto& s : Names::lower(kind)) all.push_back(add(s.x, s.y, s.look));
        auto next = all.begin();
        for (auto** s : {&flash, &cursor, &caret, &tab, &shiftKey, &accept}) *s = *next++;
        for (auto*& s : strip) s = *next++;
        exit = *next;
        keyboard.typed = 0;
        showCursor(), showCaret(), showTab();
    }
    void showPage() {  // 020AE340
        const auto& k = keyboard;
        for (const auto& p : Names::page(k.page, k.shift)) {
            const auto& from = sheets[unsigned(p.sheet)];
            std::vector<uint8_t> tiles(from.data, from.data + from.size);
            tiles.resize(unsigned(p.size));  // some sheets are shorter, and the game sends what lies behind them in memory
            console.send(tiles.data(), console.slot(unsigned(Slot::subTiles + 2)) + uint32_t(p.offset), uint32_t(p.size));
        }
        const int map = Names::map(k.page);
        console.send(Console::need(console.localized, Names::frames(kind, map)).data, console.slot(unsigned(Slot::subMap + 1)), 2048);
        console.send(Console::need(console.localized, Names::glyphs(map)).data, console.slot(unsigned(Slot::subMap + 2)), 2048);
    }
    void showName() {  // 020ADFE0
        std::array<const uint8_t*, Names::sheets.size()> from;
        for (unsigned i = 0; i < from.size(); ++i) from[i] = sheets[i].data;
        std::vector<uint16_t> places(2 * 572);  // the last key of the last page writes 571
        std::memcpy(places.data(), console.memory.at(0x020B9D74, uint32_t(2 * places.size())), 2 * places.size());
        const uint32_t to = console.slot(unsigned(Slot::subTiles + 2));
        std::vector<uint8_t> tiles(2048);
        std::memcpy(tiles.data(), console.memory.at(to, 2048), tiles.size());
        Names::drawName(keyboard, places.data(), from.data(), tiles.data());
        console.put({tiles.data(), tiles.size()}, to);
    }
    void showCursor() {  // 020AEA68
        const auto& k = keyboard;
        if (k.code(tables) < 0) return;
        const auto s = Names::cursor(k, tables, kind);
        play(cursor, s.look), move(cursor, s.x, s.y);
    }
    void showCaret() { caret->x = Names::caretX(keyboard.length, keyboard.limit) * 65536; }
    void showTab() {  // 020AE83C
        const auto& k = keyboard;
        move(tab, Names::tabX(k.page), Names::tabY), play(tab, console.memory.word(Names::tabLooks[k.page]));
        const auto s = Names::shiftKey(k.page, k.shift, kind);
        move(shiftKey, s.x, s.y);
        if (s.look) play(shiftKey, s.look);
    }
    // What the keys of this frame changed. 020ACDE0 draws after each of its steps.
    void redraw(const Keyboard& before, bool tap, uint16_t newKeys) {
        const auto& k = keyboard;
        const bool pressed = k.flashTicks == 1 && !(before.flashTicks == 0 && !tap && !newKeys), typed = k.typed != before.typed;
        if (pressed) play(flash, console.memory.word(0x020BC430));
        if (k.flashX != before.flashX || k.flashY != before.flashY) move(flash, k.flashX, k.flashY);
        if (typed)
            for (int i = 0; i < Names::Strip::sprites; ++i) strip[unsigned(i)]->x = Names::Strip::x(i, before.typed) * 65536;
        if (k.submitEnabled && !accept) {
            const auto s = Names::acceptKey(kind);
            accept = add(s.x, s.y, s.look);
        }
        if (!k.submitEnabled) hide(accept);
        if (k.text != before.text) showName();
        if (k.page != before.page || k.shift != before.shift || (typed && k.page == 1)) showPage(), showTab();
        if ((tap && pressed) || (newKeys & 0xF0) || k.page != before.page || k.column != before.column || k.row != before.row) showCursor();
        showCaret();
    }

private:
    Console& console;
    std::vector<Sprite>& sprites;
    sprites::Host& host;
    dig::NameEntry::Kind kind;
    Keyboard& keyboard;
    std::array<Bytes, Names::sheets.size()> sheets{};
    Sprite *flash = nullptr, *cursor = nullptr, *caret = nullptr, *tab = nullptr, *shiftKey = nullptr, *accept = nullptr;
    std::array<Sprite*, Names::Strip::sprites> strip{};

    Sprite* add(int x, int y, uint32_t look) { return sprites::addSprite(sprites, 0x07000400, x, int16_t(y), look, 0, host); }
    static void play(Sprite* s, uint32_t script) {
        if (s) s->script = script, s->wait = 1;
    }
    static void move(Sprite* s, int x, int y) { s->x = x * 65536, s->y = y * 65536; }
    static void hide(Sprite*& s) {
        if (s) s->flags |= 2;
        s = nullptr;
    }
};

} // namespace app
