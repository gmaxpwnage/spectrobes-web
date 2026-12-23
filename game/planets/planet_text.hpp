#pragma once

#include "planet_screen.hpp"
#include "../graphics/sprite_list.hpp"
#include "../graphics/font.hpp"

namespace spectrobes::planet {

// Seq_SelPlanet, overlay 1. Text handles belong to the resource host.
struct PlanetText {
    struct Row {
        uint32_t name = 0; // inline text at +22 of the planet record
        uint16_t offset = 0, length = 0;
        std::array<int8_t, 3> places{{-1, -1, -1}};
    };
    struct Layout {
        unsigned font, columns, rows, x, y, width, height;
    };
    struct Host {
        sprites::Host sprites;
        std::function<uint32_t(unsigned)> allocate, message;
        std::function<void(uint32_t)> release;
        std::function<void(uint32_t, unsigned)> clear;
        std::function<unsigned(uint32_t)> measure;
        std::function<void(uint32_t, uint32_t, Layout)> draw;
        std::function<void(uint32_t, bool, unsigned)> panel; // copy to panel +1024
        std::function<void(uint32_t, unsigned, unsigned)> copy; // destination offset, bytes
        std::function<uint32_t(uint16_t)> place;
        std::function<uint16_t(uint32_t)> half;
        std::function<uint32_t(uint16_t, uint16_t)> description;
        std::function<void(unsigned, unsigned)> resource;

        // The host resolves resource handles and owns both buffers and text.
        void bindFont(font::Renderer& renderer, std::function<uint8_t*(uint32_t)> tiles,
                      std::function<const uint16_t*(uint32_t)> codes) {
            measure = [&renderer, codes](uint32_t text) { return renderer.measure(codes(text), 0); };
            draw = [&renderer, tiles, codes](uint32_t buffer, uint32_t text, Layout layout) {
                renderer.draw({tiles(buffer), layout.columns, layout.rows, layout.width, layout.height},
                              codes(text), layout.font, uint16_t(layout.x), uint16_t(layout.y));
            };
        }
    };
    Screen& screen;
    const Host& host;
    std::array<Row, 7> rows{};
    std::array<sprites::Sprite, Screen::spriteCount> records{};
    uint32_t nameBuffer = 0, panelFlags = 0, mapFlags = 0;

    // 020B40DC, 020B3D84 and 020B3CFC, indexed by row rather than body ID.
    static uint32_t marker(unsigned row, bool selected) {
        constexpr uint32_t pairs[][2] = {
            {0x020D4CD4, 0x020D4B84}, {0x020D4BA8, 0x020D4BC0}, {0x020D4AC4, 0x020D4BCC},
            {0x020D4ADC, 0x020D4C08}, {0x020D4AE8, 0x020D4C38}, {0x020D4B00, 0x020D4C68},
            {0x020D4B48, 0x020D4BD8}};
        return row < 7 ? pairs[row][selected] : 0;
    }
    static uint32_t title(unsigned row) {
        constexpr uint32_t table[] = {0x020D4A88, 0x020D4AB8, 0x020D4C2C, 0x020D4C44,
                                      0x020D4C50, 0x020D4A58, 0x020D4A64};
        return row < 7 ? table[row] : 0;
    }
    static uint32_t badge(unsigned row) {
        constexpr uint32_t table[] = {0x020D4C8C, 0x020D4C5C, 0x020D4B0C, 0x020D4C98,
                                      0x020D4B3C, 0x020D4C80, 0x020D4CB0};
        return row < 7 ? table[row] : 0;
    }

    void replace(unsigned slot, uint32_t descriptor, int x, int y, bool lower) {
        auto& s = records[slot];
        sprites::configureSprite(s, lower ? 0x07000400 : 0x07000000, x, int16_t(y), descriptor, host.sprites);
        screen.sprites[slot] = {s.x, s.y, s.flags};
    }
    void move(unsigned slot, int32_t x, int32_t y) {
        records[slot].x = screen.sprites[slot].x = x;
        records[slot].y = screen.sprites[slot].y = y;
    }
    void setMarker(unsigned row, bool selected) {
        const auto& s = screen.sprites[3 + row];
        replace(3 + row, marker(row, selected), s.left(), s.top(), false);
    }
    // 020B3E0C and 020B3EA8
    void placesText() {
        for (unsigned i = 0; i < 7; ++i) setMarker(i, false);
    }
    void hideName() { setMarker(screen.row, false); }

    // 020B3F30. The name follows the newly snapped integer marker position.
    void showName() {
        host.clear(nameBuffer, 384);
        host.draw(nameBuffer, rows[screen.row].name, {2, 12, 1, 0, 0, 96, 8});
        host.copy(nameBuffer, 0x1100, 384);
        setMarker(screen.row, true);
        const auto& s = screen.sprites[3 + screen.row];
        move(10, s.x, s.y);
        if (screen.previousRow != screen.row) setMarker(screen.previousRow, false);
    }

    // 020B36F0. A missing place leaves its own destination untouched.
    void enterText() {
        constexpr unsigned offsets[] = {0x1A00, 0x4C80, 0x4D00};
        const auto buffer = host.allocate(128);
        for (unsigned i = 0; i < 3; ++i) {
            const auto id = rows[screen.row].places[i];
            if (id == -1) continue;
            const auto text = host.place(uint16_t(id));
            host.clear(buffer, 128);
            host.draw(buffer, text, {2, 12, 1, 0, 0, 32, 8});
            host.copy(buffer, offsets[i], 128);
            host.release(text);
        }
        host.release(buffer);
    }

    uint32_t blank(unsigned bytes) {
        const auto buffer = host.allocate(bytes);
        host.clear(buffer, bytes);
        return buffer;
    }
    // 020B3408. Each label is centered separately, truncating to a halfword.
    void showQuestion() {
        const uint32_t text[] = {host.message(1247), host.message(1248), host.message(1249)};
        const auto buffer = blank(4992);
        constexpr unsigned center[] = {104, 52, 156};
        for (unsigned i = 0; i < 3; ++i) {
            const auto x = uint16_t(center[i] - (host.measure(text[i]) >> 1));
            host.draw(buffer, text[i], {0, 26, 6, x, i ? 30u : 0u, 208, 48});
        }
        host.panel(buffer, false, 4992);
        host.release(buffer);
        for (unsigned i = 3; i; --i) host.release(text[i - 1]);
        panelFlags |= 2;
    }
    // 020B35F8
    void openQuestion() {
        const auto buffer = blank(4160);
        const auto place = host.place(uint16_t(rows[screen.row].places[screen.chosen]));
        const auto offset = host.half(place + 22);
        const auto text = host.description(offset, host.half(place + 24));
        host.draw(buffer, text, {0, 26, 5, 16, 0, 208, 40});
        host.panel(buffer, true, 4160);
        host.release(text);
        host.release(place);
        host.release(buffer);
    }
    // 020B387C and 020B38E0
    void closePlaces() {
        const auto buffer = blank(4992);
        host.panel(buffer, false, 4992);
        panelFlags &= ~6u;
        host.release(buffer);
    }
    void closeText() {
        const auto text = host.message(1246);
        const auto buffer = blank(4992);
        host.draw(buffer, text, {0, 26, 6, 16, 0, 208, 48});
        host.panel(buffer, false, 4992);
        host.release(buffer);
        host.release(text);
        panelFlags |= 6;
    }
    // 020B39BC
    void showPlanets() {
        host.resource(0x572, 10);
        host.resource(0x578, 20);
        replace(14, 0x020D4C20, 24, 10, true);
        replace(18, 0x020D4B60, 0, 8, true);
        move(16, 32 << 16, 28 << 16);
        move(17, 16 << 16, 28 << 16);
        mapFlags = (mapFlags & ~3u) | 4;
    }
    // 020B3B54
    void resetText() {
        const auto buffer = blank(4160);
        const auto& row = rows[screen.row];
        const auto text = host.description(row.offset, row.length);
        host.draw(buffer, text, {0, 26, 5, 16, 0, 208, 40});
        host.panel(buffer, true, 4160);
        host.release(text);
        host.release(buffer);
        replace(14, title(screen.row), 24, 10, true);
        replace(18, 0x020D4B24, 0, 8, true);
        replace(19, badge(screen.row), 447, 24, true);
        for (unsigned i : {16u, 17u}) move(i, Sprite::hidden, Sprite::hidden);
        mapFlags = (mapFlags | 3) & ~4u;
    }

    // Bind after construction. The screen, host and text state live together.
    void bind(Screen::Host& h) {
        h.showQuestion = [this] { showQuestion(); };
        h.openQuestion = [this] { openQuestion(); };
        h.enterText = [this] { enterText(); };
        h.closePlaces = [this] { closePlaces(); };
        h.closeText = [this] { closeText(); };
        h.showPlanets = [this] { showPlanets(); };
        h.resetText = [this] { resetText(); };
        h.placesText = [this] { placesText(); };
        h.hideName = [this] { hideName(); };
        h.showName = [this] { showName(); };
    }
};
} // namespace spectrobes::planet
