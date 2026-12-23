#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace spectrobes::excavation {

// The keyboard's characters are game glyph indices. 0 is a space and
// 0xffff terminates a name. Keep the cartridge's layout data external.
struct KeyboardTables {
    struct Key {
        int16_t x, y, width, height, column, row;
        bool contains(int px, int py) const {
            return px >= x && py >= y && px <= x + width && py <= y + height;
        }
    };
    struct Mapping { uint16_t from, to; };
    int16_t grid[5][5][12];
    Key pages[5], kana[52], letters[26], punctuation[20], symbols[53], extra[56];
    Key kanaControls[7], letterControls[4], controls[2];
    uint16_t kanaGlyphs[2][52], letterGlyphs[2][26], punctuationGlyphs[2][20];
    uint16_t symbolGlyphs[53], extraGlyphs[2][56];
    Mapping marks[56], alternateMarks[20], smallForms[27];
};

struct NameKeyboard {
    static constexpr uint16_t end = 0xffff;
    using Text = std::array<uint16_t, 12>;
    using Key = KeyboardTables::Key;
    struct Input {
        uint16_t pressed = 0;
        bool tap = false;
        uint16_t x = 0, y = 0;
        uint16_t held = 0;
    };
    enum Button { a = 1, b = 2, right = 16, left = 32, up = 64, down = 128, cycle = 2048 };
    enum class Sound { move = 1, accept, erase };
    enum class Result { editing, submit, cancel };

    Text text{end};
    uint16_t length = 0, limit = 0, page = 0, shift = 0;
    int16_t column = 0, row = 0;
    int16_t flashX = 0, flashY = 0, flashTicks = 0;
    bool submitEnabled = false;
    uint16_t typed = 0; // 020AE20C counts the glyphs for the strip of lights.

    // 020AE2E4 overwrites the last glyph when the buffer is full.
    void append(uint16_t glyph) {
        if (!limit || limit >= text.size() || length > limit) return;
        if (length == limit) --length;
        ++typed;
        text[length++] = glyph;
        text[length] = end;
        refreshSubmit();
    }

    void refreshSubmit() {
        submitEnabled = std::any_of(text.begin(), text.begin() + length,
                                    [](uint16_t glyph) { return glyph != 0; });
    }

    int code(const KeyboardTables& tables) const {
        return tables.grid[page][row][column];
    }

    // 020AE5B4. Vertical movement searches left across holes in the new row.
    void seek(const KeyboardTables& tables, int dx, bool allowSubmit) {
        for (int i = 0; i < 12; ++i) {
            column = (column + dx + 12) % 12;
            const int key = code(tables);
            if (key != -1 && (key != 200 || allowSubmit)) break;
        }
    }

    void move(const KeyboardTables& tables, int keys) {
        if (keys & right) seek(tables, 1, submitEnabled);
        if (keys & left) seek(tables, -1, submitEnabled);
        for (int button : {up, down}) {
            if (!(keys & button)) continue;
            if (code(tables) == 200) {
                column = 11;
                row = button == up ? 2 : 3;
            }
            row = (row + (button == up ? 4 : 1)) % 5;
            if (code(tables) == -1 || (code(tables) == 200 && !submitEnabled))
                seek(tables, -1, submitEnabled);
        }
    }

    template<std::size_t N>
    int hit(const Key (&keys)[N], Input input, int index, bool tab = false) {
        if (input.tap) {
            index = -1;
            for (std::size_t i = 0; i < N; ++i) {
                const auto& key = keys[i];
                if (!key.contains(input.x, input.y)) continue;
                if (!tab) {
                    if (key.column == 11 && key.row == 2 && !submitEnabled) return -1;
                    column = key.column;
                    row = key.row;
                }
                index = int(i);
                break;
            }
        }
        return index >= 0 && index < int(N) ? index : -1;
    }

    void flash(Key key) {
        flashX = key.x + key.width / 2;
        flashY = key.y + key.height / 2;
        flashTicks = 0;
    }

    template<std::size_t N, class Play>
    void convert(const KeyboardTables::Mapping (&pairs)[N], Play& play) {
        if (!length) return;
        for (const auto& mapping : pairs) {
            if (text[length - 1] != mapping.from) continue;
            text[length - 1] = mapping.to;
            play(Sound::accept);
            return;
        }
    }

    template<class Play>
    bool control(const KeyboardTables& tables, int key, Play& play) {
        switch (key) {
        case 0:
            if (submitEnabled) return true;
            flashX = flashY = 384;
            break;
        case 1:
            if (!length) break;
            play(Sound::erase);
            text[--length] = end;
            refreshSubmit();
            if (!submitEnabled && code(tables) == 200) seek(tables, -1, false);
            break;
        case 2:
        case 3: {
            const int next = page == 0 ? key - 2 : (key == 2 ? 2 : 1) & ~shift;
            if (shift != next) {
                shift = uint16_t(next);
                play(Sound::move);
            }
            break;
        }
        case 4: convert(tables.marks, play); break;
        case 5: convert(tables.alternateMarks, play); break;
        case 6: convert(tables.smallForms, play); break;
        }
        return false;
    }

    // 020ACDE0. Touch takes priority over A and B. A code below 100 is
    // a glyph, 100–199 is punctuation, and 200 onward selects a command.
    template<class Play>
    Result tick(const KeyboardTables& t, Input in, bool canCancel, Play&& play) {
        const int key = in.pressed & a ? code(t) : -1;
        auto type = [&](const auto& keys, const auto& glyphs, int index) {
            const int i = hit(keys, in, index);
            if (i < 0) return false;
            flash(keys[i]);
            append(glyphs[i]);
            play(Sound::accept);
            return true;
        };
        switch (page) {
        case 0: type(t.kana, t.kanaGlyphs[shift & 1], key); break;
        case 1: {
            if (type(t.letters, t.letterGlyphs[shift != 0], key) ||
                type(t.punctuation, t.punctuationGlyphs[shift & 1], key - 100)) shift &= 2;
            break;
        }
        case 2: type(t.symbols, t.symbolGlyphs, key); break;
        default: type(t.extra, t.extraGlyphs[page - 3], key); break;
        }
        const int command = in.pressed & b ? 1 : key - 200;
        auto commandHit = [&](const auto& keys) {
            const int i = hit(keys, in, command);
            if (i < 0) return false;
            flash(keys[i]);
            return control(t, i, play);
        };
        const bool submit = page == 0 ? commandHit(t.kanaControls)
                          : page == 1 ? commandHit(t.letterControls) : commandHit(t.controls);
        int tab = hit(t.pages, in, -1, true);
        if (in.pressed & cycle) tab = page == 4 ? 1 : page + 1;
        if (tab > 0 && tab != page) {
            flash(t.pages[tab]);
            page = uint16_t(tab);
            shift = 0;
            if (code(t) == -1) seek(t, -1, length != 0);
            play(Sound::move);
        }
        if (in.pressed & 0xf0) {
            move(t, in.pressed);
            play(Sound::move);
        }
        if (++flashTicks > 16) flashX = flashY = 384;
        if (submit) return Result::submit;
        if (canCancel && in.tap && in.x >= 222 && in.x <= 254 && in.y >= 2 && in.y <= 34) {
            play(Sound::erase);
            return Result::cancel;
        }
        return Result::editing;
    }
};

} // namespace spectrobes::excavation
