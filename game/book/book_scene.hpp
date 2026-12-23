// The whole scene of the picture book (Seq_Pict_selc, overlay 3 020A2E94): what it loads, the maps that scroll, the
// buttons and the order of a frame. The rules are in picture_book.hpp and the other pictures in book_pictures.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <vector>

#include "book_pictures.hpp"
#include "../graphics/display_registers.hpp"
#include "picture_book.hpp"

namespace spectrobes::book {

struct SceneHost {
    std::function<void(const ScreenRegisters&, const ScreenRegisters&)> placeLayers;  // 0201E56C
    BookHost pictures;
    sprites::Host sprites;  // `callback` and `windowCallback` are set by the scene
    std::function<uint16_t(uint32_t)> half;
    std::function<void(uint32_t, uint16_t)> writeHalf;
    // Files of the localized pack: into a slot of the table at 02089CF0 (0201E3C4), or to an address (0201E294).
    std::function<void(unsigned file, unsigned slot)> loadSlot;
    std::function<void(unsigned file, uint32_t to)> loadAt;
    // 02022638 and 02022270: palettes of 16 colors for the icons, to the upper screen's sprites.
    std::function<void(unsigned file, unsigned from, unsigned count, unsigned palette)> iconPalettes;
    std::function<uint32_t(unsigned bytes)> allocate;
    std::function<uint32_t()> speciesTable;  // 020237B8, the file 0x7D2 with 80 bytes for each row
};

class BookScene {
public:
    static constexpr uint32_t shadowSprites = 0x02089F58, shadowEnd = 0x0208A758;  // 0x400 bytes per screen
    enum class Phase : uint8_t { appearing, running, vanishing, over };

    ScreenRegisters upperScreen, lowerScreen;

    BookScene(const Collection& collection, const std::array<bool, specials>& owned, const PictureBook::Choice& last,
              SceneHost h)
        : book(collection, owned, last), host(std::move(h)) {
        // 020A4510
        upperScreen.control = 0x11F00, upperScreen.layers = {0x1000, 0x1201, 0x1402, 0x1603};
        lowerScreen.control = 0x11E00, lowerScreen.layers = {0x1000, 0x1101, 0x1202, 0x1403};
        upperScreen.brightness = lowerScreen.brightness = 0x401F;
        host.placeLayers(upperScreen, lowerScreen);
        load();
        for (auto& s : sprites) s.update = 0x0201D2F4;
        fillRows(collection, owned);
        openMaps();
        drawNames(), drawList(), sync();
        host.sprites.callback = [this](uint32_t callback, Sprite& s) { spriteCallback(callback, s); };
        host.sprites.windowCallback = [this](uint32_t callback, Window& w) { runWindow(callback, w, screen, host.pictures); };
        for (const auto& p : spritePlacements(book.specialsShown() != 0)) {
            screen.placing = p.placing;
            sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, 0, host.sprites);
        }
        for (const auto& p : windowPlacements()) {
            screen.placing = p.placing;
            sprites::addWindow(windows, p.layer, 0, uint16_t(p.y), p.record, 0, host.sprites);
        }
        choosePage();
    }

    Phase phase() const { return current; }
    const PictureBook& rules() const { return book; }

    // 020A27CC. `play` takes a PictureBook::Sound.
    void frame(const PictureBook::Input& now, std::function<void(PictureBook::Sound)> play) {
        input = now, sound = std::move(play);
        host.pictures.pen = uint16_t(now.pressed << 2 | now.released << 3);
        host.pictures.penX = int16_t(now.x), host.pictures.penY = int16_t(now.y);
        for (uint32_t at = shadowSprites; at != shadowEnd; at += 4) host.writeHalf(at, 0), host.writeHalf(at + 2, 0x180);
        advance();
        sync();
        sprites::runWindows(windows, host.sprites);
        sprites::settleWindows(windows);
        book.scrollNames();
        drawNames(), drawList();
        sync();
        sprites::runList(sprites, host.sprites);
        uint32_t top = shadowSprites, bottom = shadowSprites + 0x400;
        sprites::drawList(sprites, 0, 0, top, bottom, host.half, host.writeHalf);
        sprites::settle(sprites);
    }

private:
    static constexpr uint32_t names[2] = {0x06009000, 0x0600A000};  // the layers 1 and 2, 0x800 further for page 1
    static constexpr uint32_t entries = 0x06209000, entriesOfSpecials = 0x06209800, list = 0x0620A000;

    PictureBook book;
    SceneHost host;
    Screen screen;
    std::vector<Sprite> sprites = std::vector<Sprite>(340);
    std::vector<Window> windows = std::vector<Window>(160);
    PictureBook::Input input;
    std::function<void(PictureBook::Sound)> sound;
    Phase current = Phase::appearing;
    // 020A539C keeps the rows of the maps that repeat. Two for each kind of name: one for either layer.
    enum Strip { family, single, special, none = 6 };
    std::array<uint32_t, 8> strips{};
    uint32_t listStrip = 0;
    int shownNames = 1, shownList = 1;
    bool namesStale = true, listStale = true;
    enum class Mark : uint8_t { off, due, on } mark = Mark::off;  // +676: the row of the held entry

    static void step(uint16_t& brightness, int by) { brightness = uint16_t((brightness & 0xC000) | ((brightness & 31) + by)); }

    // The three tasks lie on a stack, and one of them runs in a frame.
    void advance() {
        const int light = upperScreen.brightness & 31;
        switch (current) {
        case Phase::appearing:  // 020A2998
            if (!light) current = Phase::running;
            else step(upperScreen.brightness, -1), step(lowerScreen.brightness, -1);
            break;
        case Phase::running: {  // 020A28CC
            const bool turns = book.step() == PictureBook::Step::turning;
            book.advance();
            if (turns) namesStale = listStale = true, choosePage();
            if (book.closed()) current = Phase::vanishing;
            break;
        }
        case Phase::vanishing:  // 020A28F8
            if (light == 31) current = Phase::over;
            else step(upperScreen.brightness, 1), step(lowerScreen.brightness, 1);
            break;
        case Phase::over: break;
        }
    }

    // 020A47A0: each page has its own maps.
    void choosePage() {
        const unsigned page = book.page();
        for (unsigned i = 0; i < 4; ++i) upperScreen.layers[i] = uint16_t((page + 16 + 2 * i) << 8 | i);
        lowerScreen.layers[2] = uint16_t((page + 18) << 8 | 1);
    }

    void sync() {
        screen.page = uint8_t(book.page()), screen.wanted = uint8_t(book.wanted());
        screen.pen = uint8_t((book.dragging() ? Screen::held : 0) | (book.overBox() ? Screen::overBox : 0) |
                             (book.opens() ? Screen::openable : 0));
        screen.names = int16_t(book.namesScroll()), screen.speed = int16_t(book.namesMoving());
        screen.list = int16_t(book.scroll()), screen.listStart = PictureBook::listTop;
        screen.selected = int16_t(book.selected());
    }

    void load() {  // 020A40E4
        struct File { unsigned file, slot; };
        for (const File& f : {File{0x5D1, 0}, File{0x5C6, 4}}) host.loadSlot(f.file, f.slot);
        for (unsigned i = 0; i < 4; ++i)
            for (unsigned page = 0; page < 2; ++page) host.loadAt(0x5DF - 2 * i + page, 0x06008000 + 0x1000 * i + 0x800 * page);
        for (const File& f : {File{0x5D3, 2}, File{0x5C9, 8}, File{0x5E5, 18}, File{0x5E4, 19}, File{0x5E3, 21}}) host.loadSlot(f.file, f.slot);
        host.loadAt(0x5E1, entries), host.loadAt(0x5E2, entriesOfSpecials);
        for (const File& f : {File{0x5D0, 1}, File{0x5C5, 12}, File{0x5D2, 3}, File{0x5C8, 13}}) host.loadSlot(f.file, f.slot);
        upperScreen.blend = 0x1442, upperScreen.blendAlpha = 0x080A;
        host.iconPalettes(0x7A4, 0, 4, 4), host.iconPalettes(0x7A0, 2, 2, 8);
    }

    // 020A3C58
    void fillRows(const Collection& collection, const std::array<bool, specials>& owned) {
        const uint32_t table = host.speciesTable();
        const auto color = [&](uint16_t species) { return uint8_t((host.half(table + 80 * speciesTableRow(species) + 78) & 7) + 3); };
        for (unsigned i = 0; i < families; ++i) {
            auto& row = screen.rows[i];
            const bool whole = i < wholeFamilies;
            if (whole) row.species = {uint16_t(i + 1), uint16_t(i + 101), uint16_t(i + 201)};
            else row.species = {1, 101, uint16_t(i + 201)};
            for (unsigned form = 0; form < 3; ++form) {
                const bool has = whole || form == 2;
                row.known[form] = has && collection.knows(row.species[form]) ? 1 : whole ? -1 : -2;
                row.palettes[form] = color(row.species[form]);
            }
        }
        for (unsigned i = families; i < screen.rows.size(); ++i) screen.rows[i].species.fill(0xFFFF), screen.rows[i].known.fill(-1);
        unsigned next = families;
        for (unsigned i = 0; i < specials; ++i) {
            if (!owned[i]) continue;
            auto& row = screen.rows[next++];
            const uint32_t at = 0x020AED48 + i;
            row.known[0] = int8_t(i), row.species[0] = uint16_t(i + 9);
            row.palettes[0] = uint8_t((host.half(at & ~1u) >> (at & 1) * 8 & 255) + 8);
            row.text = table + 80 * speciesTableRow(301 + i) + 2;
        }
    }

    // 020A539C
    void openMaps() {
        constexpr uint32_t from[] = {0x06009140, 0x0600A140, 0x06009640, 0x0600A640, 0x06009940, 0x0600A940, 0x06009E40, 0x0600AE40};
        for (unsigned i = 0; i < strips.size(); ++i) host.pictures.move(from[i], strips[i] = host.allocate(320), 320);
        host.pictures.move(list, listStrip = host.allocate(384), 384);
        host.pictures.fill(0, entriesOfSpecials, 2048);
        host.pictures.move(0x020B1DA0, entriesOfSpecials, 704);
        // A family of which somebody is known has its own colors in the list.
        for (unsigned i = 0; i < families; ++i) {
            const auto& known = screen.rows[i].known;
            if (known[0] == -1 && known[1] == -1 && known[2] == -1) continue;
            for (unsigned y = 0; y < 6; ++y)
                for (unsigned x = 0; x < 6; ++x) {
                    const uint32_t at = entries + 2 * (i % 5 * 6 + i / 5 * 192 + x + 32 * y);
                    host.writeHalf(at, uint16_t(0x7000 | (host.half(at) & 0xFFF)));
                }
        }
        // 020A4B18. The three single families are missing until they are known. The clearing works in words,
        // so that it takes one tile more on either side.
        for (unsigned i = 0; i < 3; ++i)
            if (screen.rows[wholeFamilies + i].known[2] == -2)
                for (unsigned y = 0; y < 4; ++y) host.pictures.fill(0, entries + 2 * (13 + 6 * i + 32 * (25 + y)), 10);
    }

    // 020A527C: the maps of the upper screen.
    void drawNames() {
        const int at = book.namesScroll();
        const unsigned page = book.page();
        if (at != shownNames || namesStale) {  // 020A4EB4
            for (int i = 0; i < 25; ++i) {
                const int row = at / 8 + i, group = (row - 2) / 5;
                Strip strip = family;
                if (page) strip = row > int(book.specialsShown() * 5 + 1) ? none : Strip(4);
                else if (row > 126) strip = none;
                else if (group >= wholeFamilies) strip = screen.rows[group].known[2] == -2 ? none : Strip(2);
                for (unsigned layer = 0; layer < 2; ++layer)
                    host.pictures.move(strips[strip + layer] + 64 * (row % 5), names[layer] + 0x800 * page + 64 * (row % 32), 64);
            }
            upperScreen.offsets[3] = upperScreen.offsets[5] = uint16_t(at);
            shownNames = at, namesStale = false;
        }
        // 020A4C00: the row of the held entry lies on one layer only, moved by a tile.
        if (book.dragging() && !book.namesMoving()) {
            if (mark != Mark::due) return;
            const int row = (book.namesGoal() + 64) / 8;
            const uint32_t from = row / 5 >= wholeFamilies ? strips[3] : strips[4 * page + 1];
            for (int i = 0; i < 5; ++i) {
                const uint32_t line = 0x800 * page + 64 * ((row + i) % 32);
                host.pictures.fill(0, names[0] + line, 64), host.pictures.fill(0, names[1] + line, 64);
                host.pictures.screen.copy(names[1] + line, from + 64 * ((row + i) % 5) + 2, 62);
            }
            mark = Mark::on;
        } else if (mark == Mark::on) namesStale = true, mark = Mark::off;
    }

    // 020A5218 and 020A4DD0
    void drawList() {
        const int at = book.scroll();
        if (at == shownList && !listStale) return;
        for (int i = 0; i < 25; ++i)
            host.pictures.screen.copy(list + 64 * ((at / 8 + i) % 32), listStrip + 64 * ((at / 8 + i) % 6), 64);
        lowerScreen.offsets[5] = uint16_t(at - PictureBook::listTop), lowerScreen.offsets[7] = uint16_t(at);
        shownList = at, listStale = false;
    }

    // The records that the player works with run the rules in the middle of the list.
    void spriteCallback(uint32_t callback, Sprite& s) {
        const auto play = [this](PictureBook::Sound which) { if (sound) sound(which); };
        const auto word = [&](uint32_t at) { return host.sprites.read(at); };
        switch (callback) {
        case 0x020A6860: {  // the icon of the held entry
            const unsigned event = book.drag(input, play);
            sync();
            if (event & PictureBook::dropped) s.cell = 0;
            if (event & PictureBook::moved) s.x = input.x * 65536, s.y = input.y * 65536;
            if (event & PictureBook::picked) {
                host.pictures.tint(s.buffer, book.opens() ? 14 : 13);
                // 020A46C0. The outer columns are 16 pixels further in.
                const int column = screen.selected % 5;
                screen.x = int16_t(column * 48 + 24 + (column == 0 ? 16 : 0) - (column == 4 ? 16 : 0));
                screen.y = int16_t(screen.selected / 5 * 48 + 32);
                s.x = screen.x * 65536, s.y = screen.heldY() * 65536;
                s.cell = s.buffer;
                mark = Mark::due;
            }
            return;
        }
        case 0x020A71B0: s.field38 = screen.placing, s.words = {uint16_t((s.x >> 16) + 40), uint16_t(s.y >> 16), 0, 0}, s.cell = 0x020AFA10; return;
        case 0x020A7100: {  // the way out
            const bool used = book.backUsed();
            book.pressBack(input, play);
            if (used || !book.backUsed()) return;
            s.wait = 1, s.script = 0x020AF9AC, s.words[3] = 1;
            return;
        }
        case 0x020A6E6C: s.words = {uint16_t(s.x >> 16), uint16_t(s.y >> 16), 1, 182}, s.cell = 0x020AF85C; return;
        case 0x020A6D38: {  // the bar
            const bool before = book.barHeld();
            book.slide(input);
            if (before != book.barHeld()) s.cell = book.barHeld() ? 0x020AF86C : 0x020AF85C;
            s.y = (std::clamp(book.scroll(), 0, 182) + int16_t(s.words[1])) * 65536;
            sync();
            return;
        }
        case 0x020A6CC0: {
            const bool down = screen.placing != 0;
            s.field38 = down ? 64 : 32;
            s.words = {uint16_t(s.x >> 16), uint16_t(s.y >> 16), uint16_t(down ? 1 : 0xFFFF), down};
            s.cell = word(0x020B23B4 + 8 * down);
            return;
        }
        case 0x020A6BA8: {  // an arrow
            const unsigned which = s.words[3];
            if (book.step() != PictureBook::Step::choosing || book.page() == PictureBook::specials) return;
            book.pressArrow(input, play, which);
            s.cell = word(0x020B23B4 + 8 * which + (book.arrowHeld(which) ? 4 : 0));
            sync();
            return;
        }
        case 0x020A6678: {
            const unsigned which = screen.placing, lowered = which == unsigned(book.page());
            s.field38 = uint32_t(s.x >> 16), s.field3C = uint32_t((s.y >> 16) + 38);
            s.words = {uint16_t(which), 0, 0, 0};
            s.bytes48[0] = uint8_t(book.wanted()), s.bytes48[1] = uint8_t(lowered);
            s.wait = 1, s.script = word(0x020B2364 + 8 * which + 4 * lowered);
            return;
        }
        case 0x020A64D8: {  // a tab
            const unsigned which = s.words[0];
            const bool moving = book.tabMoving(which), lowered = book.tabLowered(which), waits = book.namesMoving() != 0;
            book.moveTab(which, input, play);
            sync();
            if (waits || !moving) return;
            if (book.tabMoving(which)) s.y += lowered ? -65536 : 65536;
            else s.wait = 1, s.script = word(0x020B2364 + 8 * which + 4 * !lowered);
            return;
        }
        default: runSprite(callback, s, screen, host.pictures);
        }
    }
};

} // namespace spectrobes::book
