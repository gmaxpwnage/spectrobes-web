#pragma once

#include "menu_input.hpp"

namespace spectrobes::title {

// 0209CD54 dispatches on Menu::dialog. The kind (Menu::choice) survives
// closing the box, including when a recovery notice immediately reopens it.
struct Dialog {
    enum Phase : uint8_t { idle, open, read, select, timestamp, write, close, alternate, done };
    enum Sprite { frame, panel, cursor, banner, notice, detail };

    int selection = 1;
    uint8_t page = 0;
    unsigned blinkTicks = 0;
    bool blinkOff = false;
    std::array<bool, 6> present{};
    int cursorX = 0, cursorY = 0;
    bool suppressCursor = false;
    uint16_t blend = 0, weights = 0, brightness = 0;

    template<class Service>
    void tick(Menu& menu, Input controls, Service& service) {
        suppressCursor = false;
        switch (menu.dialog) {
            case open: show(menu, service); break;
            case read: advance(menu, controls, service); break;
            case select: choose(menu, controls, service); break;
            case timestamp:
                draw(4, false, service);
                menu.dialog = write;
                service(Action::recordTime);
                break;
            case close:
                dismiss(service);
                if (menu.choice == 2) menu.dialog = open;
                else {
                    for (auto& model : menu.prompt.models)
                        model.hidden = model.transformMode = model.animationMode = 0;
                    restoreBlend();
                    menu.dialog = idle;
                    menu.prompt.spriteStage = SpriteStage::show;
                }
                break;
            case idle: case done: case write: case alternate: break;
        }
    }

    template<class Service>
    void dismiss(Service& service) {
        for (auto sprite : {frame, panel, cursor}) {
            if (present[sprite]) service(Action::removeDialogSprite, sprite, 256);
            present[sprite] = false;
        }
    }

    void restoreBlend() {
        blend = 0x2a41;
        weights = 0x011e;
    }

    template<class Service>
    void draw(int message, bool buttons, Service& service) {
        service(Action::beginText);
        service(Action::drawText, message);
        if (buttons) {
            service(Action::drawText, 12, 77);
            service(Action::drawText, 13, 87);
        }
        service(Action::endText);
    }

private:
    static constexpr int messages[3][3] = {{1, 2, 0}, {}, {9, 10, 11}};
    static constexpr int questions[] = {3, 5, 6};
    static constexpr int lengths[] = {2, 0, 3};

    template<class Service>
    void show(Menu& menu, Service& service) {
        if (!present[frame]) {
            for (auto sprite : {frame, panel, cursor}) {
                service(Action::createDialogSprite, sprite);
                present[sprite] = true;
            }
            cursorX = 150;
            cursorY = 53;
            blinkTicks = 0;
            blinkOff = false;
        }
        selection = 1;
        page = 0;
        for (auto& model : menu.prompt.models)
            model.hidden = model.transformMode = model.animationMode = 1;
        blend = 202;
        brightness = 8;
        const int message = messages[menu.choice][0];
        draw(message ? message : questions[menu.choice], !message, service);
        menu.dialog = message ? read : select;
    }

    // 0209D8CC. The sprite renderer consumes the hide bit each frame.
    void blink() {
        if (!present[cursor]) return;
        cursorX = 200;
        cursorY = 55;
        if (++blinkTicks > (blinkOff ? 16u : 24u)) {
            blinkOff = !blinkOff;
            blinkTicks = 0;
        }
        suppressCursor = blinkOff;
    }

    // 0209D630. B takes priority over advancing the message.
    template<class Service>
    void advance(Menu& menu, Input input, Service& service) {
        blink();
        if (input.pressed & 2) {
            selection = 1;
            menu.dialog = close;
            service(Action::sound, 1, 3);
        } else if ((input.pressed & 1) || input.touched) {
            if (++page < lengths[menu.choice]) {
                draw(messages[menu.choice][page], false, service);
            } else {
                draw(questions[menu.choice], true, service);
                cursorX = 150;
                cursorY = 53;
                menu.dialog = select;
            }
        }
    }

    // 0209D414. Touch is processed before direction and confirmation.
    template<class Service>
    void choose(Menu& menu, Input input, Service& service) {
        bool confirm = false;
        auto move = [&](int index) {
            selection = index;
            cursorX = 70 + 80 * index;
            service(Action::sound, 1, 1);
        };
        if (input.touched && input.pen.y >= 40 && input.pen.y < 60) {
            for (int i = 0; i < 2; ++i) {
                const int left = 77 + i * 80;
                if (input.pen.x < left || input.pen.x >= left + 30) continue;
                if (selection != i) move(i);
                else {
                    confirm = true;
                    service(Action::sound, 1, 2);
                }
            }
        }
        if (input.pressed & 0x30) move(!selection);
        if (!confirm && !(input.pressed & 9)) return;
        if (selection) {
            menu.dialog = close;
            service(Action::sound, 1, 3);
        } else {
            menu.dialog = menu.choice == 1 ? alternate : timestamp;
            cursorX = 512;
            service(Action::sound, 1, 2);
        }
        selection = 1;
    }
};

} // namespace spectrobes::title
