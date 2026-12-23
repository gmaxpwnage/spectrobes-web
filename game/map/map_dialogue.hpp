// What the text of an event asks of the field (overlay 1, from 020BF6F4): the box, the text in it, and the portraits.
#pragma once

#include <map>

#include "dialogue_box.hpp"
#include "field_sprites.hpp"
#include "scene.hpp"
#include "text_sparks.hpp"
#include "text_window.hpp"
#include "../console/console.hpp"

namespace app {
using namespace spectrobes;

class MapDialogue {
public:
    explicit MapDialogue(Console& c) : memory(c) {}
    virtual ~MapDialogue() = default;

    // 020C00CC and 020C0940: the colors of the text, the box, the portraits' tiles and the picture behind it all
    void graphics() {
        load(50, 0x050001E0);
        if (!canvas) canvas = memory.memory.allocate(canvasSize);
        window.tiles = memory.memory.at(canvas, canvasSize), window.ink = 2;
    }
    void portraits() {
        load(39, 0x060191A0), load(51, 0x05000140), load(18, 0x06406000);
        load(31, 0x06208000), load(54, 0x06200000), load(30, 0x06210000), load(48, 0x05000540);
        wipeFrames = Console::unpack(Console::need(memory.common, 55));
    }
    // 020C087C and 020C08A8: empty maps
    void windows() { clearRows(0, 32); }
    // 020C0E10
    void draw(const map::Wipe& wipe, bool opening) {
        std::array<uint16_t, 16 * 11> frames;
        for (unsigned i = 0; i < frames.size(); ++i) frames[i] = uint16_t(wipeFrames.at(2 * i) | wipeFrames.at(2 * i + 1) << 8);
        map::Wipe::Tiles tiles{};
        wipe.draw(frames.data(), opening, tiles);
        put(tiles.data(), 0x06201000, tiles.size());
    }
    const uint8_t* patterns() { return memory.memory.at(0x020D1BF4, 192); }

    // 020C6B4C
    void beginScript() {
        moving.assign(10, {}), fixed.assign(10, {});
        movingTracks.assign(10, {}), fixedTracks.assign(10, {});
        sparks = {}, sparkSprites = {}, flash = nullptr, boxShown = false;
        sparkColors = image(43);
    }

    // 020C67C8 and 020C65C8. The frame of the box starts to move when it is on show.
    void setWindow(const map::WindowLayout& w) {
        box.size = int(w.lines), box.side = int(w.style), box.kind = int(w.mode), box.centered = w.positioned;
        box.width = int(w.width), box.x = int(w.inset), box.y = int(w.row);
        frame.open(uint8_t(box.width - 4), uint8_t(2 * box.size + 2), map::BoxFrame::Style(w.mode), [this](unsigned i) { return inner(i); });
        scrollText(w.x, w.y);
    }
    // 020C62F0
    void layout(const map::WindowLayout&) {
        static constexpr unsigned colors[] = {49, 45, 46, 47}, tiles[] = {32, 27, 28, 29};
        boxColors = image(colors[box.kind]);
        memory.memory.copy(boxColors, 0x05000160, 32);
        load(tiles[box.kind], 0x06018020);
        std::array<uint16_t, 32 * 8> text;
        for (unsigned i = 0; i < text.size(); ++i) text[i] = uint16_t(0xF000 | i);
        put(text.data(), textMap + 64 * unsigned(box.y + 1), 32 * unsigned(box.rows() - 2));
        drawBox();
        boxShown = true;
    }
    // 020C6A08 and 020C6954
    void closeWindows() {
        clearRows(24, 10), clearRows(0, 10);
        std::memset(memory.memory.at(canvas, canvasSize), 0, 0x2440);
        memory.memory.copy(canvas, textTiles, uint32_t(box.rows() - 2) * 1024);
        boxShown = false;
    }
    // 020C4C20
    void clearName() {
        window.clear(0, 50, 256, 66);
        nameRows(false), namePlate(0, false);
    }
    // 020C4C6C
    void showName(unsigned slot, unsigned id) {
        const unsigned file = memory.memory.word(0x020CEE58 + 4 * (id == 3 && renamed() ? 9 : id));
        const auto name = memory.message(file);
        const auto font = map::DialogueFont::load(memory.common);
        const auto metrics = font.measure({reinterpret_cast<const uint8_t*>(name.data()), 2 * name.size()});
        const int columns = int(metrics->tiles());
        const bool right = moving[slotSprite[slot]].x >> 16 > 128;
        int x = columns * 4 - metrics->advance / 2 + (16 - columns) / 2 * 8 + (right ? 128 : 0);
        for (const auto code : name) {
            if (code == 0xFFFF) break;
            drawGlyph(code, x, 50);
            const auto spacing = font.spacing(code);
            x += (spacing ? spacing->width : 0) + 1;
        }
        nameRows(true), namePlate(columns, right);
    }
    void drawGlyph(unsigned code, int x, int y) {
        window.put(uint16_t(code), x, y, [&](unsigned font, uint8_t ink, uint16_t glyph, int left, int top) {
            memory.text.put({window.tiles, 32, 10, 256, 256}, font, ink, glyph, unsigned(left), unsigned(top));
        });
    }
    void flushText() { memory.memory.copy(canvas, textTiles, canvasSize); }  // 020201A4

    // 020C750C and 020C75E4
    void showArrow(bool on) { sparks.show(on), placeSparks(); }
    void placeArrow(int x, int y, bool together) { sparks.send(x, y, together), placeSparks(); }

    // The portraits. The list has room for ten, and an event shows two.
    void loadPalette(unsigned file, unsigned row) { load(file, 0x05000200 + 32 * row); }
    template <class Palette> void copyPalette(unsigned row, const Palette& colors) { put(colors.data(), 0x05000200 + 32 * row, colors.size()); }
    void loadPortraitImage(unsigned slot, unsigned file) { pictures[slot] = image(file); }
    void releasePortraitImage(unsigned) {}
    void createPortraitSprite(unsigned slot, unsigned id, unsigned expression, int x, int y) {
        for (unsigned i = 0; i < moving.size(); ++i)
            if (!moving[i].active) {
                slotSprite[slot] = uint8_t(i);
                return animatePortrait(slot, id, expression, false, x, y);
            }
        throw std::runtime_error("An event shows too many portraits.");
    }
    // 020C55A8
    void animatePortrait(unsigned slot, unsigned id, unsigned expression, bool talking, int x, int y) {
        auto& sprite = moving[slotSprite[slot]];
        const uint32_t script = memory.memory.word(memory.memory.word(0x020D5788 + 4 * id) + 4 * (2 * expression + talking));
        sprite = {}, sprite.active = script, sprite.source = pictures[slot], sprite.x = x << 16, sprite.y = y << 16;
        sprite.flags = 1, sprite.palette = uint8_t(8 + 4 * slot);
        movingTracks[slotSprite[slot]] = {memory.memory.word(script + 8), 1};
    }
    void releasePortraitSprite(unsigned slot) { moving[slotSprite[slot]].flags |= 2; }
    void scalePortrait(unsigned slot, bool mirrored, int across, int down) { moving[slotSprite[slot]].transform(mirrored, across, down); }
    void placePortrait(unsigned slot, int x, int y) { moving[slotSprite[slot]].x = x << 16, moving[slotSprite[slot]].y = y << 16; }
    // 020C4A88: the bright shape that a portrait comes out of
    void showSilhouette(unsigned palette, bool fresh) {
        if (fresh) flash = addFixed(0x020D55B0, -100, -100, palette);
        else restart(*flash, 0x020D55B0, -100, -100, palette);
    }
    void hideSilhouette() {
        if (flash) flash->flags |= 2;
        flash = nullptr;
    }

    // The end of 020C12C4 and of 020BFD2C: what moves by itself, then both lists of sprites
    void drawEvent(bool ran, const map::Portraits* portraits) {
        if (ran) {
            if (boxShown) frame.update([this](unsigned i) { return inner(i); }), drawBox();
            sparks.update(angles()), placeSparks();
            for (unsigned i = 0; sparks.active && i < sparks.sparks.size(); ++i)
                memory.memory.copy(sparkColors + 32 * sparks.sparks[i].palette, 0x05000280 + 32 * uint32_t(map::TextSparks::slot(int(i))), 32);
        }
        if (flash && portraits) flash->x = portraits->flashX << 16, flash->y = portraits->flashY << 16;
        field_sprites::settle(moving), field_sprites::settle(fixed);
        for (unsigned i = 0; i < moving.size(); ++i) play(moving[i], movingTracks[i]);
        for (unsigned i = 0; i < fixed.size(); ++i) play(fixed[i], fixedTracks[i]);
        screens.cursor = {field_sprites::buffers, field_sprites::buffers + 0x400}, screens.nextTile = {256, 160};
        screens.tiles = {0x06400000, 0x06600000}, screens.tileUnit = {128, 128};
        const auto half = [this](uint32_t at) { return memory.memory.half(at); };
        const auto write = [this](uint32_t at, uint16_t v) { memory.memory.writeHalf(at, v); };
        field_sprites::draw(moving, 0, {}, screens, half, write);
        field_sprites::draw(fixed, 0, {}, screens, half, write);
        field_sprites::uploadTiles(moving, screens, half, [this](uint32_t from, uint32_t to, uint32_t bytes) { memory.queue.push_back({from, to, bytes}); });
    }

    void onReturn() {}
    void finish() {}
    void setup() {}
    void clearFirst() {}
    void clearSecond() {}
    void endScript(unsigned) {}
    void complete(unsigned) {}
    // Sound
    void fade(int handle, int frames) { memory.sounds().stop(handle, frames); }
    void effect(unsigned number) { memory.sound(1, number); }
    // The clicks of the text have a handle of their own. The original asks the wrong set for silence, which nobody hears:
    // the next sound of the handle takes its place.
    void voice(unsigned number) { memory.sound(2, number); }
    void quiet(unsigned number) { memory.sounds().stopEffect(1, int(number)); }
    void stopEffect(unsigned number, unsigned frames) { memory.sounds().stopEffect(0, int(number), int(frames)); }
    int playing(int handle) { return memory.sounds().songOf(handle); }
    void stop(int handle) { memory.sounds().stop(handle); }
    void play(int handle, unsigned song) { memory.sounds().music(handle, int(song)); }
    void volume(int handle, int v) { memory.sounds().volume(handle, v); }
    bool autoplay() { return false; }  // +0x5C, which nothing in the game sets
    template<class Commands, class Result>
    bool executeCommand(map::Message&, Commands& vm, Result result) {
        const Bytes script{vm.data.data(), vm.data.size()};
        const auto at = size_t(vm.word) * 4;
        const auto number = [](unsigned v) { return std::to_string(v); };
        throw std::runtime_error("Event " + number(vm.event) + " stopped at command " + number(script.half(at)) + "/" + number(script.half(at + 2)) + "/" +
                                 number(script.word(at + 4)) + " (word " + number(vm.word) + ", phase " + number(vm.phase) +
                                 (result == Result::external ? ", not connected)." : ", refused)."));
    }
    bool execute(map::Message& m) { ++m.step; return true; }

protected:
    static constexpr uint32_t textMap = 0x06001800, boxMap = 0x06002800, textTiles = 0x06010000, canvasSize = 0x3000;
    struct Track {
        uint32_t script = 0;
        uint16_t wait = 0;
    };
    Console& memory;
    std::vector<uint8_t> wipeFrames;
    std::map<unsigned, uint32_t> images;
    uint32_t canvas = 0, boxColors = 0, sparkColors = 0;
    TextWindow window;
    map::DialogueBox box;
    map::BoxFrame frame;
    map::DialogueBox::Map boxTiles{};
    std::array<uint16_t, 4 * 32> plate{};
    bool boxShown = false;
    map::TextSparks sparks;
    std::array<field_sprites::Fixed*, 5> sparkSprites{};
    field_sprites::Fixed* flash = nullptr;
    std::vector<field_sprites::Streamed> moving;
    std::vector<field_sprites::Fixed> fixed;
    std::vector<Track> movingTracks, fixedTracks;
    std::array<uint8_t, 2> slotSprite{};
    std::array<uint32_t, 2> pictures{};
    field_sprites::Screens screens;

    virtual bool renamed() const = 0;  // flag 159
    virtual void scrollText(int x, int y) = 0;
    virtual AngleTables& angles() = 0;

    uint8_t inner(unsigned i) const { return *memory.memory.at(0x020CE674 + i); }
    void load(unsigned file, uint32_t to) {
        const auto data = Console::unpack(Console::need(memory.common, file));
        memory.memory.write(to, data.data(), uint32_t(data.size()));
    }
    // Unpacked files stay in memory for the next event.
    uint32_t image(unsigned file) {
        auto& at = images[file];
        if (!at) {
            const auto data = Console::unpack(Console::need(memory.common, file));
            at = memory.memory.allocate(uint32_t(data.size()));
            memory.memory.write(at, data.data(), uint32_t(data.size()));
        }
        return at;
    }
    void put(const uint16_t* from, uint32_t to, size_t count) {
        for (size_t i = 0; i < count; ++i) memory.memory.writeHalf(to + uint32_t(2 * i), from[i]);
    }
    // 020C8080 and 020C8104. The rows of the text do not go around, so that ten from row 24 end in the next map.
    void clearRows(int first, int count) {
        for (int i = 0; i < 32 * count; ++i) memory.memory.writeHalf(textMap + 64 * uint32_t(first) + 2 * uint32_t(i), 0x001D);
        std::fill_n(boxTiles.begin(), 32 * count, uint16_t(0xB000));
        sendBox(first, count);
    }
    void sendBox(int first, int count) {
        map::sendRows(first, count, [&](int to, int from, int rows) { put(&boxTiles[unsigned(32 * from)], boxMap + 64 * uint32_t(to), 32 * size_t(rows)); });
    }
    // 020C6A74
    void drawBox() {
        for (unsigned i = 0; i < 3; ++i) memory.memory.copy(boxColors + 32 * frame.palettes[i], 0x05000180 + 32 * i, 32);
        const uint32_t colors = memory.memory.word(0x020D5730);
        box.draw(frame, boxTiles, [&](uint8_t cell) { return *memory.memory.at(colors + cell); });
        sendBox(box.y, box.rows() + 2);
    }
    // 020C6410 and 020C6490
    void nameRows(bool on) {
        std::array<uint16_t, 64> rows;
        for (unsigned i = 0; i < rows.size(); ++i) rows[i] = uint16_t(0xF000 | (on ? 0xC0 + i : 0));
        put(rows.data(), textMap + 0x540, rows.size());
    }
    void namePlate(int columns, bool right) {
        map::drawNamePlate(plate, columns, right);
        put(plate.data(), boxMap + 0x500, plate.size());
    }
    template <class Sprite>
    void play(Sprite& s, Track& track) {
        if (!s.active || s.flags & 1 || --track.wait) return;
        // 0201BB48, 0201BB80 and 0201BB94, and the same for the fixed ones from 0201B098
        for (;;) {
            const uint32_t command = memory.memory.word(track.script);
            if (command & 0x80000000) {
                track.wait = uint16_t(command), s.cell = memory.memory.word(track.script + 4), track.script += 8;
                return;
            }
            track.script += 4;
            if (command == 0x0201BB80 || command == 0x0201B0D0) track.script = memory.memory.word(track.script);
            else if (command == 0x0201BB94 || command == 0x0201B0F8) return void(s.flags |= 2);
            else if (command == 0x0201BBA4 || command == 0x0201B0E4) return void(track.script -= 4);
            else throw std::runtime_error("A sprite of an event has an unknown command: " + std::to_string(command));
        }
    }
    void restart(field_sprites::Fixed& s, uint32_t script, int x, int y, unsigned palette) {
        s = {}, s.active = script, s.x = x << 16, s.y = y << 16, s.tile = 192, s.palette = uint8_t(palette), s.flags = 1;
        fixedTracks[size_t(&s - fixed.data())] = {memory.memory.word(script + 8), 1};
    }
    field_sprites::Fixed* addFixed(uint32_t script, int x, int y, unsigned palette) {
        for (auto& s : fixed)
            if (!s.active) return restart(s, script, x, y, palette), &s;
        return nullptr;
    }
    void placeSparks() {
        for (unsigned i = 0; i < sparkSprites.size(); ++i) {
            const auto& spark = sparks.sparks[i];
            auto*& sprite = sparkSprites[i];
            if (spark.shown && !sprite) sprite = addFixed(0x020D55BC, spark.screenX, spark.screenY, unsigned(4 + map::TextSparks::slot(int(i))));
            else if (!spark.shown && sprite) sprite->flags |= 2, sprite = nullptr;
            if (sprite) sprite->x = spark.screenX << 16, sprite->y = spark.screenY << 16;
        }
    }
};

} // namespace app
