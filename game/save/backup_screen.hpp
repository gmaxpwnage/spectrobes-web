// The screen that writes the save or reads it back (overlay 6, 020AA664 to 020AACF8).
#pragma once

#include "backup_display.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class BackupScreen : public Screen {
public:
    using Mode = BackupScene::Mode;

    BackupScreen(Console& c, Storage& s, Mode mode) : console(c), save(s), spriteHost(c.spriteHost()), sprites(64) {
        c.begin(6);
        for (bool lower : {false, true}) {
            const auto& from = lower ? BackupContext::sub : BackupContext::main;
            auto& to = lower ? below : above;
            to.control = from.control, to.layers = from.backgrounds, to.brightness = from.brightness;
        }
        c.placeLayers(above, below);
        for (const uint32_t screen : {0x05000400u, 0x05000000u}) c.memory.copy(backdrop, screen, 2);

        scene.begin(mode, uint16_t(save.half(4)), [&](BackupScene::Event e, int) { return begin(e); });
        console.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        if (!parts[0]) load();
        const bool started = scene.started;
        uint16_t event = save.half(4);
        const uint16_t before = event;
        bool over = false;
        scene.frame(in.pressed || in.newKeys & 1, false, event, [&](BackupScene::Event e, int value) { return handle(e, value, over); });
        if (event != before) save.setHalf(4, event);
        auto shown = scene;
        shown.started = started;
        const unsigned hidden = BackupDisplay::hidden(shown);
        for (unsigned i = 0; i < parts.size(); ++i)
            if (parts[i] && hidden >> i & 1) parts[i]->flags |= 1;
        if (loaded && !closing) turnColors();
        loaded = true;
        console.runSprites(sprites, spriteHost);
        above.brightness = uint16_t((above.brightness & 0xC000) | unsigned(scene.brightness[0]));
        below.brightness = uint16_t((below.brightness & 0xC000) | unsigned(scene.brightness[1]));
        console.blank();
        return !over;
    }
    const ScreenRegisters& registers(bool lower) const override { return lower ? below : above; }

private:
    static constexpr uint32_t backdrop = 0x020D989C, textLines = 0x020D99E0, barScripts = 0x020D9A18;
    static constexpr uint32_t textAt = 1024, textSize = 5888;  // in the tiles of the message

    Console& console;
    Storage& save;
    sprites::Host spriteHost;
    std::vector<sprites::Sprite> sprites;
    std::array<sprites::Sprite*, 10> parts{};
    ScreenRegisters above, below;
    BackupScene scene;
    BackupDisplay display;
    uint32_t canvas = 0;
    bool closing = false;
    bool loaded = false;  // the colors turn from the second frame on

    sprites::Sprite* add(int x, int y, uint32_t sprite) {
        auto* s = spectrobes::sprites::addSprite(sprites, 0x07000000, x, int16_t(y), sprite, 0, spriteHost);
        if (!s) throw std::runtime_error("The save screen has too many sprites.");
        return s;
    }
    // 020AB6C4 and 020AB2D8, in the first frame
    void load() {
        auto& c = console;
        c.loadPacked(0x651, 0), c.loadPacked(0x653, 2);
        const auto text = Console::need(c.common, 0x64E);
        canvas = c.memory.allocate(textAt + textSize);  // more than the size of the file, which the game allocates
        c.put(text, canvas);
        c.loadPacked(0x64F, 9), c.loadPacked(0x654, 19), c.loadPacked(0x656, 15), c.loadPacked(0x655, 16);
        clearText(), sendText(0, uint32_t(text.size));
        c.textPalette(0, 0, 15);
        c.text.spacing[0] = 2, c.text.ink = 4;

        c.loadPacked(0x652, 1), c.put(Console::need(c.localized, 0x69D), c.slot(12));
        constexpr uint32_t messages[]{0x020D98E8, 0x020D98F4}, titles[]{0x020D98C4, 0x020D98DC};
        parts[0] = add(128, 96, messages[save.word(0x1C60) >= 2]);
        parts[1] = add(128, 96, titles[scene.writing]);
        parts[2] = add(128, 96, 0x020D9900);
        for (unsigned i = 4; i < 9; ++i) parts[i] = add(80, 114, 0x020D9924);
        parts[3] = add(80, 114, 0x020D9918);
        parts[9] = add(0, 144, 0x020D990C);
    }
    int begin(BackupScene::Event e) {
        if (e == BackupScene::Event::beginSave) save.session.beginSave(nullptr, 0x80, 0);
        else save.session.beginLoad();
        return 0;
    }
    int handle(BackupScene::Event e, int value, bool& over) {
        using Event = BackupScene::Event;
        switch (e) {
            case Event::pollSave: return save.poll(save_file::Job::save);
            case Event::pollLoad: return save.poll(save_file::Job::readProgress);
            case Event::message:
                clearText();
                write(value);
                sendText(textAt, textSize);
                break;
            case Event::progress: cover(value); break;
            case Event::closeLayers:  // 020AAEF8
                closing = true;
                for (auto& s : sprites) s.flags |= 2;
                break;
            case Event::changeScene: over = true; break;
            case Event::sound: console.sound(1, unsigned(value)); break;
            default: break;
        }
        return 0;
    }
    void clearText() { std::memset(console.memory.at(canvas + textAt, textSize), 0, textSize); }
    void sendText(uint32_t at, uint32_t bytes) { console.queue.push_back({canvas + at, console.slot(5) + at, bytes}); }
    void write(int line) {
        screens::ScreenHost::Text t;
        t.columns = 32, t.rows = 6, t.x = 24, t.y = 2;
        console.write(canvas + textAt, console.message(console.memory.word(textLines + 4 * uint32_t(line))), t);
    }
    void cover(int origin) {
        SaveProgress bar;
        bar.update(save.session.written, save.session.total, origin);
        for (unsigned i = 0; i < bar.pieces.size(); ++i) {
            auto& s = *parts[4 + i];
            const auto& piece = bar.pieces[i];
            s.x = piece.x << 16;
            if (piece.restart) s.script = console.memory.word(barScripts + 4 * unsigned(piece.script)), s.wait = 1;
        }
    }
    void turnColors() {
        BackupDisplay::Palette main, sub;
        const auto each = [&](auto&& change) {
            for (unsigned i = 0; i < main.size(); ++i) change(main[i], 0x05000000 + 2 * i), change(sub[i], 0x05000400 + 2 * i);
        };
        each([&](uint16_t& v, uint32_t at) { v = console.memory.half(at); });
        display.animate(main, sub);
        each([&](uint16_t& v, uint32_t at) { console.memory.writeHalf(at, v); });
    }
};

} // namespace app
