#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

#include "../game/language_screen.hpp"

namespace language_test {

using spectrobes::Language;
using spectrobes::LanguageScreen;

struct LanguageHost {
    std::vector<int> sounds;
    bool saved = true;
    void sound(int id) { sounds.push_back(id); }
    bool save() { return saved; }
};

inline void testLanguageScreen() {
    using State = LanguageScreen::State;
    assert(LanguageScreen::appears(false, false) && !LanguageScreen::appears(true, false) && LanguageScreen::appears(true, true));
    LanguageHost host;
    LanguageScreen screen(Language::english, true);
    auto run = [&](const LanguageScreen::Input& input = {}) { host.sounds.clear(), screen.update(input, host); };
    auto until = [&](State state) {
        for (int i = 0; i < 100 && screen.current() != state; ++i) run();
        assert(screen.current() == state);
    };
    auto tap = [&](int x, int y) { run({x, y, true, true, false, false}); };

    // German is at the upper right. It takes the middle, English its corner.
    until(State::choosing);
    run();
    tap(150, 20);
    assert(screen.language() == Language::german && host.sounds == std::vector<int>{2});
    until(State::answering);
    assert(screen.button(2).x == 68 << 16 && screen.button(0).x > 256 << 16 && screen.yes());
    run({0, 0, false, false, false, true});
    run({0, 0, false, false, true, false});
    assert(host.sounds == std::vector<int>{3});
    until(State::choosing);
    assert(screen.button(0).x == 142 << 16 && screen.button(0).y == 16 << 16 && screen.questionScroll() == 208);

    run();
    tap(80, 80);
    until(State::answering);
    tap(60, 170);
    host.saved = false;
    run(), run();
    assert(screen.current() == State::saving);
    host.saved = true;
    until(State::closed);
    assert(screen.whiteness() == 31);
}

} // namespace language_test

struct LanguageScene {
    language_test::LanguageHost host;
    spectrobes::LanguageScreen screen;
};

extern "C" {

__declspec(dllexport) int languageScreenAppears(int saved, int forced) { return spectrobes::LanguageScreen::appears(saved, forced); }
__declspec(dllexport) LanguageScene* languageScreenCreate(int language, int saved) { return new LanguageScene{{}, {spectrobes::Language(language), saved != 0}}; }
__declspec(dllexport) void languageScreenDestroy(LanguageScene* self) { delete self; }

// `in`: x, y, pen down, pressed, A, left or right, whether the save is done.
__declspec(dllexport) int languageScreenUpdate(LanguageScene* self, const int* in, int* sounds, int* state) {
    self->host.sounds.clear();
    self->host.saved = in[6] != 0;
    self->screen.update({in[0], in[1], in[2] != 0, in[3] != 0, in[4] != 0, in[5] != 0}, self->host);
    std::copy(self->host.sounds.begin(), self->host.sounds.end(), sounds);
    const auto& screen = self->screen;
    const int values[]{int(screen.current()), int(screen.language()), screen.whiteness(), screen.titleVisible(), screen.titleY(),
                       screen.questionVisible(), screen.yes(), screen.questionScroll(), screen.backgroundScroll()};
    state = std::copy(std::begin(values), std::end(values), state);
    for (int i = 0; i < screen.languages; ++i) *state++ = screen.button(i).x, *state++ = screen.button(i).y;
    return int(self->host.sounds.size());
}

}
