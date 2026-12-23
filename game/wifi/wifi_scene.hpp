#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

#include "../core/script_stack.hpp"
#include "wifi_connection.hpp"

// The screens of the Wi-Fi scene (ASUE ARM9 overlay 11, Seq_WiFi). The scene is
// a set of scripts, tables of callbacks at 020F3FC0 to 020F5120, on a script
// stack at scene+0x4B4. A second stack at scene+0x5D0 drives the connection.
// Most callbacks differ only in their numbers. They are the tables below, under
// the addresses of the originals: pages, fades, notices and questions.
namespace spectrobes {

// What an answer or a touch does, in order
struct WifiAction {
    enum Kind : uint8_t { none, next, unwind, drop, jump, call, insert, sound, letters, text, clearText, removeCursor } kind = none;
    uint32_t value = 0;
};

struct WifiScene {
    // The upper and the lower screen's display registers, as the game buffers them.
    struct Display {
        std::array<uint32_t, 2> control{};     // 02089C10 and 02089C80
        std::array<uint16_t, 2> brightness{};  // 02089C7C and 02089CEC
        uint16_t blend = 0, blendLevels = 0;   // 02089C60 and 02089C62
        uint16_t lowestLayer = 0;              // 02089C18
    };
    // Sprites, by their word from scene+0x7BC8 on. The first ten belong to a page.
    static constexpr unsigned pageSprites = 10, spriteCount = 117;
    enum Slot : unsigned { signalBelow = 19, back = 22, web = 23, start = 25, cursor = 62, prompt = 63, signal = 64 };

    Display display;
    std::array<uint32_t, spriteCount> sprites{};
    uint16_t selection = 0;   // scene+0x7DA0; also a countdown between screens.
    uint32_t pulse = 0;       // scene+0x7DAC
    int16_t fade = 0;         // scene+0x7DC4
    int busy = 0;             // scene+0x5CC
    uint16_t row = 0;         // scene+0x6E3C, the chosen record
    int startMode = 0;        // 02089BC8, how the scene was opened
    unsigned language = 0;    // save+0x1C60. French, German and so on, above 1, have pictures of their own.
    unsigned strength = 0;    // scene+0x680, the bars of the signal.
    ScriptStack scripts, link;

    struct Input {
        uint16_t keys = 0;        // Pressed in this frame (02084542).
        bool touched = false;     // The pen came down in this frame (0201101C).
        int x = 0, y = 0;         // 02010F74
    };
    enum Key : uint16_t { keyA = 1, keyRight = 16, keyLeft = 32 };
    enum Sound : int { moveSound = 1, acceptSound = 2, backSound = 3 };
    enum Screen : uint8_t { above, below };

    // Pictures by language
    struct Look {
        uint32_t usual, other;
        constexpr uint32_t in(unsigned language) const { return language > 1 ? other : usual; }
    };
    static constexpr Look cursorLook{0x020F48F0, 0x020F4218}, promptLook{0x020F4188, 0x020F44E8}, backLook{0x020F43E0, 0x020F417C},
        startLook{0x020F48E4, 0x020F4134}, webLook{0x020F48FC, 0x020F4230};
    // The tables 020F4A00 and 020F4A10, four strengths each
    static constexpr std::array<std::array<uint32_t, 4>, 2> signalLooks{{{0x020F40B0, 0x020F4950, 0x020F4914, 0x020F4908},
                                                                       {0x020F4278, 0x020F4260, 0x020F4254, 0x020F4248}}};
    static constexpr int signalX = 239, signalY = 177;
    uint32_t signalLook() const { return signalLooks[language > 1][strength & 3]; }

    // Pages: layers to show, files and their layers. The last one has the palettes.
    struct File { uint16_t number; uint8_t layer; };
    struct Page {
        uint32_t address;
        Screen screen;
        uint8_t layers;                  // Bits 8 to 12 of the control word
        enum Setup : uint8_t { plain, clearBlend, dim, order, signalToo, signalAndClear } setup;
        std::array<File, 11> files;
    };
    static constexpr std::array<Page, 17> pages{{
        {0x020A24FC, above, 0x18, Page::clearBlend, {{{0x7AA, 17}}}},
        {0x020A257C, above, 0x1B, Page::clearBlend, {{{0x7B5, 14}, {0x7B3, 15}, {0x7AA, 17}}}},
        {0x020A2644, above, 0x1F, Page::plain, {{{0x79E, 1}, {0x797, 12}, {0x7A1, 0}, {0x799, 5}, {0x79B, 4}, {0x7B7, 14}, {0x7B0, 15}, {0x7AF, 16}, {0x7AA, 17}}}},
        {0x020A27C0, below, 0x1B, Page::signalToo, {{{0x79E, 3}, {0x797, 13}, {0x7A1, 2}, {0x799, 9}, {0x79B, 8}, {0x7B5, 18}, {0x7B1, 19}, {0x7B4, 20}, {0x7AA, 21}}}},
        {0x020A29C4, below, 0x10, Page::signalAndClear, {{{0x7A1, 0}, {0x79E, 1}, {0x797, 13}, {0x79E, 3}, {0x7A1, 2}, {0x799, 9}, {0x79B, 8}, {0x7B5, 18}, {0x7B1, 19}, {0x7B4, 20}, {0x7AA, 21}}}},
        {0x020A2C10, above, 0x1F, Page::dim, {{{0x7A1, 0}, {0x79E, 1}, {0x7B5, 14}, {0x7B1, 15}, {0x7B4, 16}, {0x7AA, 17}}}},
        {0x020A2D48, above, 0x1F, Page::dim, {{{0x7A1, 0}, {0x79E, 1}, {0x7B9, 15}, {0x7B4, 16}, {0x7AA, 17}}}},
        {0x020A2E60, above, 0x1F, Page::dim, {{{0x7A1, 0}, {0x79E, 1}, {0x7BA, 15}, {0x7B4, 16}, {0x7AA, 17}}}},
        {0x020A2F78, above, 0x1F, Page::clearBlend, {{{0x7B6, 14}, {0x7B2, 15}, {0x7AE, 16}, {0x7AA, 17}}}},
        {0x020A3060, above, 0x1F, Page::clearBlend, {{{0x7B5, 14}, {0x7B3, 15}, {0x7AE, 16}, {0x7AA, 17}}}},
        {0x020A3148, above, 0x1D, Page::clearBlend, {{{0x7B8, 14}, {0x7AE, 16}, {0x7AA, 17}}}},
        {0x020A3210, above, 0x1B, Page::order, {{{0x7B6, 14}, {0x7B2, 15}, {0x7AA, 17}}}},
        {0x020A32E8, above, 0x1F, Page::clearBlend, {{{0x7B5, 14}, {0x7B1, 15}, {0x7AC, 16}, {0x7AA, 17}}}},
        {0x020A33D0, above, 0x1C, Page::clearBlend, {{{0x7AC, 16}, {0x7AA, 17}}}},
        {0x020A3478, below, 0x1F, Page::plain, {{{0x7A9, 18}, {0x7A8, 19}, {0x7A5, 20}, {0x7A4, 21}}}},
        {0x020A355C, below, 0x1F, Page::plain, {{{0x7A9, 18}, {0x7A7, 19}, {0x7A6, 20}, {0x7A4, 21}}}},
        {0x020A3640, below, 0x1F, Page::plain, {{{0x7A9, 18}, {0x7A7, 19}, {0x7A5, 20}, {0x7A4, 21}}}},
    }};
    // 020A383C for questions, and 020A38A0 for what goes on meanwhile: the letters' palettes
    static constexpr std::array<std::array<File, 2>, 2> letters{{{{{0x7A1, 0}, {0x79E, 1}}}, {{{0x7A2, 0}, {0x79F, 1}}}}};

    // Fades to and from white (0x4000) or black (0x8000), one level a frame. 0 leaves the screen alone.
    struct Fade { uint32_t address; bool out; uint16_t upper, lower; };
    static constexpr std::array<Fade, 8> fades{{
        {0x020A1D14, true, 0x4000, 0x4000}, {0x020A1D98, false, 0, 0x8000}, {0x020A1E10, false, 0x4000, 0x4000}, {0x020A1B94, true, 0x4000, 0x8000},
        {0x020A1C18, true, 0x8000, 0x4000}, {0x020A1C9C, true, 0, 0x8000}, {0x0209BB5C, true, 0x4000, 0},
        {0x02099D58, false, 0x4000, 0}}};
    // The callbacks before them set the level.
    struct FadeStart { uint32_t address; int16_t level; };
    static constexpr std::array<FadeStart, 8> fadeStarts{{{0x020A1DEC, 16}, {0x020A1E70, 16}, {0x020A1BF4, 0}, {0x020A1C78, 0}, {0x020A1CF0, 0},
        {0x020A1D74, 0}, {0x0209BBB0, 0}, {0x02099DAC, 16}}};

    using Action = WifiAction;
    // A text with the mark that waits for the player at its end (`mark`), or without. `subject` puts the chosen
    // record's name (scene+0x6E68) into it.
    struct Notice {
        uint32_t address;
        Screen screen;
        uint16_t text;
        bool mark, textFirst, clearBelow;
        int result;
    };
    static constexpr std::array<Notice, 14> notices{{
        {0x020962E8, above, 0x525, true, false, false, 0}, {0x020963AC, above, 0x535, true, false, false, 0}, {0x02096504, above, 0x534, true, false, false, 0},
        {0x02098304, above, 0x52E, true, false, false, 0}, {0x02099108, below, 0x55E, true, false, false, 2}, {0x02099704, above, 0x559, true, true, false, 0},
        {0x0209BC60, above, 0x555, true, false, true, 0}, {0x0209EF2C, above, 0x4A9, true, false, false, 0}, {0x0209F734, above, 0x4A1, true, true, false, 0},
        {0x0209FE00, above, 0x4A2, false, false, false, 0}, {0x020A06C0, above, 0x515, false, false, false, 0}, {0x020A04D0, above, 0x545, false, false, false, 0},
        {0x0209F08C, above, 0x4A8, false, false, false, 0}, {0x0209BE1C, above, 0x50B, false, false, false, 0}}};
    static constexpr int markX = 35, markY = 32;  // From the last letter: 3 + 32 and 12 * lines - 12 + 44

    // A or a touch goes on.
    struct Dismissal {
        uint32_t address;
        bool soundFirst, mark;
        std::array<Action, 2> then;
    };
    static constexpr std::array<Dismissal, 11> dismissals{{
        {0x02096248, true, true, {{{Action::unwind, 4}, {Action::jump, 0x020F4990}}}}, {0x02096470, true, true, {{{Action::jump, 0x020F4990}}}},
        {0x02098270, true, true, {{{Action::jump, 0x020F4C04}}}}, {0x0209907C, true, true, {{{Action::next}}}},
        {0x02099678, false, true, {{{Action::next}}}}, {0x0209BBD4, true, true, {{{Action::next}}}},
        {0x0209EEA4, false, true, {{{Action::next}}}}, {0x0209F6A8, false, true, {{{Action::next}}}},
        {0x020A216C, false, true, {{{Action::next}}}}, {0x020A0678, true, false, {{{Action::next}}}}, {0x020A0488, true, false, {{{Action::next}}}}}};

    // Yes and No (020A41DC and 020A410C). Yes is chosen at first.
    struct Question {
        uint32_t address;
        Screen screen;
        uint16_t text;
        uint8_t line;             // Where the answers are
        uint8_t y;                // The cursor's, or 0 for none
        bool subject, resetPulse;
    };
    static constexpr std::array<Question, 9> questions{{
        {0x0209C280, above, 0x55B, 31, 68, true, true}, {0x0209CAA4, above, 0x548, 31, 68, true, true}, {0x0209EC04, above, 0x4A7, 60, 97, true, true},
        {0x0209726C, above, 0x530, 31, 68, true, true}, {0x0209F4C8, above, 0x4A7, 60, 97, false, true}, {0x02098F90, below, 0x55F, 31, 68, true, true},
        {0x0209958C, below, 0x54B, 31, 68, true, true}, {0x020A0190, above, 0x49F, 100, 138, false, false}, {0x0209FD60, above, 0x4A3, 100, 0, false, false}}};
    static constexpr int yesText = 0x4FB, noText = 0x4FC, yesColumn = 40, noColumn = 120, yesX = 56;
    int noX() const { return language ? 134 : 142; }

    struct Answer {
        uint32_t address;
        Screen screen;
        uint8_t y, top;                         // The cursor's line, and the buttons', 65 by 33
        bool linked;                            // The connection goes on meanwhile.
        bool settles;                           // The cursor moves to No once the answer is confirmed.
        int result;
        std::array<Action, 8> yes, no;
    };
    using A = Action;
    static constexpr std::array<Answer, 8> answers{{
        {0x0209BEC8, above, 68, 65, true, true, 2,
         {{{A::next}, {A::unwind, 4}, {A::jump, 0x020F4EA4}, {A::call, 0x020F4CF8}, {A::sound, 2}, {A::letters, 1}, {A::removeCursor}}},
         {{{A::next}, {A::text, 0x566}, {A::call, 0x020F3FE4}, {A::sound, 3}, {A::letters, 1}, {A::removeCursor}}}},
        {0x0209E874, above, 97, 94, true, true, 2,
         {{{A::next}, {A::unwind, 4}, {A::jump, 0x020F4990}, {A::call, 0x020F4DF4}, {A::removeCursor}, {A::sound, 2}}},
         {{{A::next}, {A::text, 0x564}, {A::removeCursor}, {A::sound, 2}}}},
        {0x0209C720, above, 68, 65, false, true, 2,
         {{{A::unwind, 4}, {A::jump, 0x020F4B1C}, {A::sound, 2}, {A::letters, 1}, {A::removeCursor}}},
         {{{A::letters, 0}, {A::jump, 0x020F4BBC}, {A::sound, 3}, {A::removeCursor}}}},
        {0x02096EF8, above, 68, 65, false, true, 2,
         {{{A::letters, 0}, {A::jump, 0x020F4CD8}, {A::sound, 2}, {A::removeCursor}}},
         {{{A::letters, 0}, {A::jump, 0x020F4990}, {A::sound, 3}, {A::removeCursor}}}},
        {0x02098BDC, below, 68, 65, false, true, 2,
         {{{A::sound, 2}, {A::call, 0x020F4EA4}, {A::call, 0x020F4D38}, {A::call, 0x020F4290}, {A::call, 0x020F4B5C}, {A::call, 0x020F4074}, {A::removeCursor}}},
         {{{A::sound, 3}, {A::jump, 0x020F411C}, {A::removeCursor}}}},
        {0x020991D0, below, 68, 65, false, true, 2,
         {{{A::insert, 0x020F4A68}, {A::insert, 0x020F4064}, {A::insert, 0x020F4788}, {A::insert, 0x020F4A54}, {A::insert, 0x020F45C0}, {A::sound, 2}, {A::removeCursor}, {A::next}}},
         {{{A::insert, 0x020F4A7C}, {A::sound, 3}, {A::removeCursor}, {A::next}}}},
        {0x0209FE28, above, 138, 130, false, false, 2,
         {{{A::insert, 0x020F4C20}, {A::sound, 2}, {A::removeCursor}, {A::next}}},
         {{{A::insert, 0x020F4990}, {A::insert, 0x020F4D80}, {A::sound, 2}, {A::removeCursor}, {A::next}}}},
        {0x0209F10C, above, 97, 94, false, true, 0,
         {{{A::unwind, 4}, {A::jump, 0x020F4990}, {A::call, 0x020F4074}, {A::call, 0x020F4C3C}, {A::call, 0x02075234}, {A::clearText}, {A::removeCursor}, {A::sound, 2}}},
         {{{A::letters, 0}, {A::drop}, {A::jump, 0x020F4E74}, {A::call, 0x02075234}, {A::clearText}, {A::removeCursor}, {A::sound, 2}}}},
    }};

    // One callback of the tables. `host` has file(number, layer), addSprite(screen, x, y, look) with the sprite's
    // address, removeSprite(sprite), drawSprite(sprite, screen, x, y, look), text(screen, text, subject),
    // answers(screen, line), clearText(screen), textEnd(text), the last letter's column and the number of lines,
    // sound(number), runLink(), true while the connection's scripts run, and clearRow(), the first cell of layer 2.
    // False if the tables do not have the callback.
    template<class Host>
    bool run(uint32_t address, const Input& input, Host& host, int& result) {
        if (const auto* page = find(pages, address)) result = show(*page, host);
        else if (const auto* step = find(fades, address)) result = step_(*step);
        else if (const auto* start = find(fadeStarts, address)) fade = start->level, scripts.next(), result = 0;
        else if (const auto* notice = find(notices, address)) result = show(*notice, host);
        else if (const auto* dismissal = find(dismissals, address)) result = dismiss(*dismissal, input, host);
        else if (const auto* question = find(questions, address)) result = ask(*question, host);
        else if (const auto* answer = find(answers, address)) result = choose(*answer, input, host);
        else return other(address, input, host, result);
        return true;
    }

    // 02095C2C: the bars of the signal. `now` is 020B0278. While the upper sprite is away, the scene does not look at
    // the connection at all; then this is false.
    template<class Host> bool watchSignal(unsigned now, Host& host) {
        if (!sprites[signal]) return false;
        for (unsigned slot : {unsigned(signal), unsigned(signalBelow)}) {
            if (!sprites[slot] || now == strength) continue;
            strength = now;
            host.drawSprite(sprites[slot], slot == signal ? above : below, signalX, signalY, signalLook());
        }
        return true;
    }

    template<class Host> void remove(unsigned slot, Host& host) {
        if (sprites[slot]) host.removeSprite(sprites[slot]);
        sprites[slot] = 0;
    }

private:
    template<class Table> static const typename Table::value_type* find(const Table& table, uint32_t address) {
        const auto at = std::find_if(table.begin(), table.end(), [&](const auto& entry) { return entry.address == address; });
        return at == table.end() ? nullptr : &*at;
    }
    template<class Host> void loadLetters(unsigned set, Host& host) {
        for (const File& file : letters[set]) host.file(file.number, file.layer);
    }
    template<class Host> void place(unsigned slot, int x, int y, const Look& look, Host& host) {
        if (!sprites[slot]) sprites[slot] = host.addSprite(above, x, y, look.in(language));
    }
    template<class Host> void showSignal(unsigned slot, Screen screen, Host& host) {
        sprites[slot] = host.addSprite(screen, signalX, signalY, signalLook());
    }

    template<class Host> int show(const Page& page, Host& host) {
        auto& control = display.control[page.screen];
        control = (control & ~0x1F00u) | uint32_t(page.layers) << 8;
        if (page.setup == Page::clearBlend || page.setup == Page::order) display.blend = 0;
        if (page.setup == Page::order) display.lowestLayer = uint16_t((display.lowestLayer & ~0x3Cu) | 0xC);
        if (page.setup == Page::dim) display.blend = 0x845, display.blendLevels = 0x808;
        for (const File& file : page.files) if (file.number) host.file(file.number, file.layer);
        if (page.setup == Page::signalAndClear) host.clearRow();
        if (page.setup >= Page::signalToo && !sprites[signalBelow] && !sprites[signal]) showSignal(signal, below, host);
        for (unsigned i = 0; i < pageSprites; ++i) remove(i, host);  // 020A40AC
        scripts.next();
        return 2;
    }

    int step_(const Fade& step) {
        fade = int16_t(fade + (step.out ? 1 : -1));
        const uint16_t level = uint16_t(fade);
        if (step.upper) display.brightness[0] = level | step.upper;
        if (step.lower) display.brightness[1] = level | step.lower;
        if (step.out ? fade >= 16 : fade == 0) scripts.next();
        return 0;
    }

    template<class Host> int show(const Notice& notice, Host& host) {
        const auto end = notice.mark ? host.textEnd(notice.text) : std::array<int, 2>{};
        if (!notice.mark || notice.textFirst) host.text(notice.screen, notice.text, false);
        if (notice.mark) {
            if (!sprites[prompt])
                sprites[prompt] = host.addSprite(notice.screen, end[0] + markX, 12 * end[1] + markY, promptLook.in(language));
            if (!notice.textFirst) host.text(notice.screen, notice.text, false);
        }
        if (notice.clearBelow) host.clearText(below);
        scripts.next();
        return notice.result;
    }

    template<class Host> void act(const Action& action, Screen screen, Host& host) {
        switch (action.kind) {
        case Action::none: break;
        case Action::next: scripts.next(); break;
        case Action::unwind: scripts.unwind(uint16_t(action.value)); break;
        case Action::drop: scripts.drop(); break;
        case Action::jump: scripts.jump(action.value); break;
        case Action::call: scripts.call(action.value); break;
        case Action::insert: scripts.insert(action.value); break;
        case Action::sound: host.sound(int(action.value)); break;
        case Action::letters: loadLetters(action.value, host); break;
        case Action::text: host.text(screen, int(action.value), false); break;
        case Action::clearText: host.clearText(screen); break;
        case Action::removeCursor: remove(cursor, host); break;
        }
    }

    template<class Host> int dismiss(const Dismissal& dismissal, const Input& input, Host& host) {
        if (!(input.keys & keyA) && !input.touched) return 0;
        if (dismissal.soundFirst) host.sound(acceptSound);
        if (dismissal.mark) remove(prompt, host);
        if (!dismissal.soundFirst) host.sound(acceptSound);
        for (const Action& action : dismissal.then) act(action, above, host);
        return 0;
    }

    template<class Host> int ask(const Question& question, Host& host) {
        host.text(question.screen, question.text, question.subject);
        host.answers(question.screen, question.line);
        if (question.y && !sprites[cursor])
            sprites[cursor] = host.addSprite(question.screen, yesX, question.y, cursorLook.in(language));
        selection = 1;
        if (question.resetPulse) pulse = 0;
        scripts.next();
        return 0;
    }

    template<class Host> int choose(const Answer& answer, const Input& input, Host& host) {
        if (answer.linked) host.runLink();
        bool confirmed = input.keys & keyA, moved = false;
        if (input.keys & (keyLeft | keyRight)) {
            selection = (selection + 1) & 1;
            host.sound(moveSound);
            moved = true;
        } else if (input.touched) {
            const auto hit = [&](int x) { return input.x >= x && input.x <= x + 64 && input.y >= answer.top && input.y <= answer.top + 32; };
            const auto pick = [&](int x, uint16_t choice) {
                if (!hit(x)) return;
                if (selection == choice) {
                    confirmed = true;
                } else {
                    selection = choice;
                    host.sound(moveSound);
                }
            };
            pick(yesX, 1);
            pick(noX(), 0);
            moved = true;
        }
        if (moved)
            host.drawSprite(sprites[cursor], answer.screen, selection && !(confirmed && answer.settles) ? yesX : noX(), answer.y, cursorLook.in(language));
        if (!confirmed) return 0;
        for (const Action& action : selection == 1 ? answer.yes : answer.no) act(action, answer.screen, host);
        return answer.result;
    }

    template<class Host> int clear(unsigned from, unsigned kept, Host& host) {
        for (unsigned i = from; i < spriteCount; ++i) if (i != kept) remove(i, host);
        scripts.next();
        return 2;
    }

    template<class Host> bool other(uint32_t address, const Input& input, Host& host, int& result) {
        static constexpr uint32_t disconnect = 0x020F4224, closeLink = 0x020F401C, startLink = 0x020F4B8C;
        switch (address) {
        case 0x020A3804: case 0x020A3820:
            loadLetters(address == 0x020A3820, host);
            break;
        case 0x020A1E94: result = clear(20, signal, host); return true;            // From scene+0x7C18
        case 0x020A1F24: result = clear(pageSprites, spriteCount, host); return true;
        case 0x020A1F98: remove(signal, host); break;
        case 0x020A24A4: remove(back, host); break;
        case 0x020A1FF0: if (!sprites[signal]) showSignal(signal, above, host); break;
        case 0x020A1B70:
            selection = 30;
            scripts.next();
            result = 0;
            return true;
        case 0x020A1B30:
            if (!--selection) scripts.next();
            result = 0;
            return true;
        case 0x020A1AE4:  // The texts of the menu have other places in English.
            scripts.jump(language ? 0x020F4C78 : 0x020F4C58);
            break;
        case 0x0209FC28: case 0x0209F934:
            host.text(above, address == 0x0209FC28 ? 0x4A4 : 0x4A5, false);
            selection = address == 0x0209FC28;
            scripts.next();
            result = 0;
            return true;
        // Questions without a cursor
        case 0x0209FB5C: case 0x0209FC70: {
            const bool first = address == 0x0209FB5C;
            if (input.keys & (keyLeft | keyRight)) {
                selection = (selection + 1) & 1;
                host.sound(moveSound);
            }
            result = 0;
            if (!(input.keys & keyA) && (first || !input.touched)) return true;
            if (selection == 1) scripts.insert(first ? 0x020F4DCC : 0x020F4878);
            else if (first) scripts.insert(0x020F42FC);
            else scripts.insert(0x020F4990), scripts.insert(0x020F4D80);
            host.sound(acceptSound);
            break;
        }
        case 0x0209FDB4:
            result = 0;
            if (!(input.keys & keyA)) return true;
            host.sound(acceptSound);
            scripts.insert(0x020F47D0);
            scripts.next();
            return true;
        // The connection's scripts
        case 0x0209EFF0: case 0x0209BE44: case 0x0209BDC0:
            if (!host.runLink()) scripts.next();
            result = 0;
            return true;
        case 0x0209F5DC: link.jump(closeLink); break;
        case 0x0209F97C: link.jump(startLink); break;
        case 0x0209BE78: case 0x0209BDF4: link.jump(disconnect); break;
        case 0x0209EE58: case 0x0209EE38: busy = address == 0x0209EE58; break;
        case 0x020A2310: case 0x020A22D0: case 0x020A22F0:
            if (address == 0x020A2310) display.control[above] = (display.control[above] & ~0x1F00u) | 0x1C00;
            host.clearText(above);
            break;
        case 0x020A2348: host.clearText(below); break;
        case 0x020A2368: display.control[below] = (display.control[below] & ~0x1F00u) | 0x1F00; break;
        case 0x0209E250:
            row = 0;
            place(back, 208, 0, backLook, host);
            break;
        case 0x020A3B58:  // The menu's buttons, which the other languages have in their pictures
            if (startMode || language) break;
            place(back, 208, 0, backLook, host);
            place(start, 48, 68, startLook, host);
            place(web, 210, 100, webLook, host);
            break;
        case 0x0209BEA0: host.text(above, 0x4A8, false); break;
        default: return false;
        }
        if (address != 0x020A1AE4) scripts.next();
        result = 2;
        return true;
    }
};

// 02095C2C and 02095E3C: what the frame of the scene does after its scripts.
struct WifiWatch {
    static constexpr uint32_t reportScript = 0x020F49D0;
    // The message about a lost connection leaves everything above the fourth level and goes back to the menu.
    static constexpr std::array<uint32_t, 6> lostScripts{0x020F49D0, 0x020F4074, 0x020F4C3C, 0x020F4554, 0x020F46F8, 0x020F4AE0};
    static constexpr uint32_t menuScript = 0x020F4990;
    int failed = 0, detail = 0;     // scene+0x688 and +0x68C, the error's number as shown
    uint32_t kind = 0, message = 0; // scene+0x694 and +0x6E34

    // 02095E3C. `code` and `kind` are the library's (020AFF60). `host` has clearError() (020AFF38) and shownCode(number).
    template<class Host>
    void report(int32_t code, uint32_t errorKind, ScriptStack& scripts, Host& host) {
        detail = -code;
        kind = errorKind;
        switch (errorKind) {
        case 0: return;
        case 1: scripts.call(reportScript); break;
        case 2: case 5: case 6:
            message = uint32_t(wifiMessage(detail, int(kind)));
            host.shownCode(uint16_t(detail));
            scripts.unwind(4);
            scripts.jump(menuScript);
            for (uint32_t script : lostScripts) scripts.call(script);
            failed = 1;
            break;
        case 7: break;
        default: scripts.overflow = true; return;  // 02041C90
        }
        host.clearError();
    }
    // Only these states of the library have something to report (020B038C and 020B00F4), and only
    // after watchSignal, while no error is shown and no transfer runs (scene+0xDB8).
    static constexpr bool reports(int state, bool error) { return state == 7 || state == 8 || ((state == 2 || state == 4) && error); }
};

} // namespace spectrobes
