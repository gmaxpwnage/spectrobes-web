// The logos in the app, and what they tell about the save: an empty card gets a new file here.
#pragma once

#include "logo_scene.hpp"
#include "../console/message_box.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class LogoScreen : public Screen {
public:
    LogoScreen(Console& c, Storage& s)
        : console(c), save(s), spriteHost(c.spriteHost()), sprites(32), scene((c.begin(6), s.session.beginLoad(), host())),
          box(c, sprites, spriteHost, 0x07000400, 13) { console.text.spacing[0] = 2, finish(); }
    bool frame(const Input& in) override {
        console.clearSprites();
        if (!box.failed()) scene.frame();
        else if (in.pressed || in.newKeys & 1) box.turnPage();
        console.runSprites(sprites, spriteHost);
        finish();
        return !scene.over();
    }
    const ScreenRegisters& registers(bool lower) const override { return lower ? scene.lowerScreen : scene.upperScreen; }

private:
    Console& console;
    Storage& save;
    sprites::Host spriteHost;
    std::vector<sprites::Sprite> sprites;
    title::LogoScene scene;
    MessageBox box;

    void finish() { scene.sync(), console.blank(); }
    // 02099784, 02099A50 and 02099AF0
    void warn(title::Action action) {
        using title::Action, title::Dialog;
        switch (action) {
            case Action::prepareWarning:
                save.newGame(console), save.beginFile(console);
                box.create(Dialog::frame), box.create(Dialog::panel), box.create(Dialog::banner, 0x020D8B14);
                box.createBar(), box.create(Dialog::detail);
                box.begin(), box.write(4, 0), box.end();
                break;
            case Action::drawWarning: box.progress(save.session.written, save.session.total); break;
            case Action::closeWarning:
                for (auto part : {Dialog::frame, Dialog::panel, Dialog::banner, Dialog::detail}) box.remove(part, false);
                box.removeBar(), box.begin(), box.end();
                break;
            case Action::showNotice: box.fail(scene.steps().status, scene.steps().warning); break;
            default: break;
        }
    }
    title::LogoHost host() {
        auto& c = console;
        title::LogoHost h;
        h.placeLayers = [&c](const auto& top, const auto& bottom) { c.placeLayers(top, bottom); };
        h.word = [&c](uint32_t at) { return c.memory.word(at); };
        h.copy = [&c](uint32_t from, uint32_t to, unsigned bytes) { c.memory.copy(from, to, bytes); };
        h.clear = [&c](uint32_t to, unsigned bytes) { c.memory.fillWords(0, to, bytes); };
        h.loadPacked = [&c](unsigned file, unsigned slot) { c.loadPacked(file, slot); };
        h.loadLocalized = [&c](unsigned file, unsigned slot) { c.put(Console::need(c.localized, file), c.slot(slot)); };
        h.textPalette = [&c](unsigned kind, unsigned slot, unsigned palette) { c.textPalette(kind, slot, palette); };
        h.slot = [&c](unsigned slot) { return c.slot(slot); };
        h.check = [this] { return save.poll(save_file::Job::checkMagic); };
        h.write = [this] {
            const int answer = save.poll(save_file::Job::create);
            if (answer == 1) console.sound(1, 8);
            return answer;
        };
        h.warn = [this](title::Action action, int) { warn(action); };
        return h;
    }
};

} // namespace app
