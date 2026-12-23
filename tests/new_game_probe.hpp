// What the save holds when a new game begins (overlay 6).
#pragma once

#include <cassert>
#include <cstring>

#include "../game/save/new_game.hpp"

namespace new_game_test {
using namespace spectrobes;

inline void testNewGame() {
    NewGame::Image save;
    save.fill(0xAA);
    NewGame::start(save, {}, 200);
    assert(save[4] == 152 && save[8 + 19] == 1 && save[0x15FC] == 44 && save[0x15FD] == 1);
    assert(save[0x1164] == 104 && save[0x11A4] == 112 && save[0x5D] == 0xAA);
    Collection collection;
    unsigned time = 7;
    NewGame::store(collection, {}, [&] { return time += 100; });
    assert(collection.stored[1].species == 112 && collection.stored[1].flags == 1 && collection.stored[2].blank());
    assert(collection.knows(104) && collection.stored[0].number != collection.stored[1].number);
}
} // namespace new_game_test

#ifdef REFERENCE_TEST
extern "C" void newGamePowerOn(uint8_t* save, const uint16_t* name) {
    using namespace spectrobes;
    NewGame::Name text;
    std::memcpy(text.data(), name, 14);
    NewGame::Image image;
    std::memcpy(image.data(), save, image.size());
    NewGame::powerOn(image, text);
    std::memcpy(save, image.data(), image.size());
}
extern "C" void newGameRun(uint8_t* save, const uint16_t* names, int health, const uint16_t* timers, void* storage) {
    using namespace spectrobes;
    NewGame::Names both;
    std::memcpy(both.data(), names, 14), std::memcpy(both.data() + 1, names + 16, 14);
    NewGame::Image image;
    std::memcpy(image.data(), save, image.size());
    NewGame::start(image, both, uint16_t(health));
    std::memcpy(save, image.data(), image.size());
    Collection collection;
    NewGame::store(collection, both, [&] { return *timers++; });
    std::memcpy(storage, collection.stored.data(), sizeof collection.stored);
}
#endif
