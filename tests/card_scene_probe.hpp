#pragma once

#include <algorithm>
#include <cassert>
#include <vector>

#include "../game/card_scene.hpp"

namespace card_scene_test {

using spectrobes::CardResult;
using spectrobes::CardScene;

// Every call leaves a number: sounds as they are, stopped ones negative, the rest from 1000.
struct CardSceneHost {
    enum { stop = 1000, music = 2000, white = 3000, clear, prize, save };
    std::vector<int> events;
    bool room = true, isFading = false;
    int music49 = 0, music53 = 0, music4 = 0;
    bool hasRoom() { return room; }
    bool fading() { return isFading; }
    bool playing(int id) { return id == 49 ? music49 : id == 53 ? music53 : music4; }
    void sound(int id) { events.push_back(id); }
    void stopSound(int id) { events.push_back(-id); }
    void stopMusic() { events.push_back(stop); }
    void playMusic(int id) { events.push_back(music + id); }
    void fadeToWhite() { events.push_back(white); }
    void fadeFromWhite() { events.push_back(clear); }
    void showPrize() { events.push_back(prize); }
    void startSaving() { events.push_back(save); }
};

inline void testCardScene() {
    using State = CardScene::State;
    CardSceneHost host;
    CardScene scene;
    const CardScene::Input nothing{}, accept{false, true, false, true, false}, side{false, false, false, true, true};
    auto run = [&](const CardScene::Input& input, int frames = 1) {
        while (frames--) scene.handleLeaving(), scene.update(input, host);
    };
    run(nothing);
    assert(scene.current() == State::reading && scene.text() == CardScene::tapCorners);
    scene.firstTap();
    scene.foundCard(CardResult::given);
    run(nothing, 20);
    assert(scene.current() == State::revealing);
    for (int i = 0; i < 100 && scene.current() != State::askAgain; ++i) run(accept);
    assert(scene.current() == State::askAgain && scene.yes() && scene.answersVisible());
    run(side), run(accept);
    assert(!scene.yes());
    run(nothing);
    assert(scene.current() == State::saveWaiting && host.events.back() == CardSceneHost::save);
    scene.handleSaving(CardScene::SaveResult::unavailable, host);
    run(accept, 3);
    assert(scene.current() == State::failed && scene.text() == CardScene::saveFailure + 1);

    // Without a prize there is nothing to save.
    scene = CardScene();
    run(nothing);
    scene.foundCard(CardResult::tooEarly);
    run(nothing, 20), run(accept);
    assert(scene.text() == CardScene::notYetKnown);
    run(accept);
    assert(scene.current() == State::reading);
    run({false, false, true, true, false}), run(nothing);
    assert(scene.current() == State::leaving);
}

} // namespace card_scene_test

#ifdef REFERENCE_TEST

struct CardSceneRun {
    card_scene_test::CardSceneHost host;
    spectrobes::CardScene scene;
};

extern "C" {

__declspec(dllexport) CardSceneRun* cardSceneCreate(int loaded) {
    return new CardSceneRun{{}, spectrobes::CardScene(spectrobes::CardScene::SaveResult(loaded))};
}
__declspec(dllexport) void cardSceneDestroy(CardSceneRun* self) { delete self; }
// 0 to 4 are the results of a card, 5 stands for one that does not exist.
__declspec(dllexport) void cardSceneCard(CardSceneRun* self, int result) {
    if (result == 5) self->scene.refusedCard();
    else self->scene.foundCard(spectrobes::CardResult(result));
}
// `in`: pen, A, B, any button, side, the saving's result, room, fading, the pieces 49, 53 and 4.
__declspec(dllexport) int cardSceneUpdate(CardSceneRun* self, const int* in, int* events, int* out) {
    auto& [host, scene] = *self;
    host.events.clear();
    host.room = in[7] != 0, host.isFading = in[8] != 0, host.music49 = in[9], host.music53 = in[10], host.music4 = in[11];
    scene.handleSaving(spectrobes::CardScene::SaveResult(in[6]), host);
    scene.handleLeaving();
    scene.update({in[0] != 0, in[1] != 0, in[2] != 0, in[3] != 0, in[4] != 0 || in[5] != 0}, host);
    std::copy(host.events.begin(), host.events.end(), events);
    const int values[]{int(scene.current()), scene.text(), scene.answersVisible(), scene.yes(), scene.timeLeft()};
    std::copy(std::begin(values), std::end(values), out);
    return int(host.events.size());
}

}

#endif
