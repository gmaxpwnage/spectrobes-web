#pragma once

#include "../game/excavation/awakening_screen.hpp"
#include <cassert>

namespace awakening_screen_test {

using namespace spectrobes::excavation;

inline void testAwakeningScreens() {
    AwakeningScreen screen;
    screen.showSelection(false);
    assert(screen.main.map(3) == 0xA000 && screen.sub.map(0) == 0xC000 && screen.sub.tiles(0) == 0x8000);
    screen.showReveal();
    assert(screen.sub.map(2) == 0xD000 && screen.main.control == 0x10118);

    VoiceChallenge challenge;
    challenge.configure(0); // Bands 1 to 7.
    auto sprites = AwakeningSprite::listening(challenge, false);
    assert(sprites.size() == 18 && sprites[0].x == 44 && sprites[1].x == 96);
    challenge.configure(2 << 6); // Band 3 and everything above.
    sprites = AwakeningSprite::listening(challenge, true);
    assert(sprites.size() == 16 && sprites[0].part == AwakeningSprite::Part::onlyMark);
}

#ifdef REFERENCE_TEST
// Writes the number of files, each file and slot, and the registers.
extern "C" int awakeningScreen(int which, int bothModes, const uint32_t* controls, const uint16_t* backgrounds, int* out) {
    AwakeningScreen screen;
    screen.main.control = controls[0];
    screen.sub.control = controls[1];
    for (int i = 0; i < 4; ++i) screen.main.backgrounds[i] = backgrounds[i], screen.sub.backgrounds[i] = backgrounds[4 + i];
    if (which == 0) screen.showSelection(bothModes);
    if (which == 1) screen.showListening(bothModes);
    if (which == 2) screen.showReveal();
    if (which == 3) screen.enter(bothModes);
    int* at = out;
    *at++ = int(screen.main.control), *at++ = int(screen.sub.control);
    for (const auto* layers : {&screen.main, &screen.sub})
        for (auto value : layers->backgrounds) *at++ = value;
    for (const auto* layers : {&screen.main, &screen.sub})
        for (unsigned i = 0; i < 4; ++i) *at++ = int(layers->tiles(i)), *at++ = int(layers->map(i));
    for (auto file : screen.files) *at++ = file.id, *at++ = int(file.slot);
    return int(at - out);
}
extern "C" void awakeningEntry(int* out) {
    using Screen = AwakeningScreen;
    const int values[] = {Screen::shutters, Screen::scrollLeft, Screen::scrollRight, Screen::dark};
    for (int value : values) *out++ = value;
}
extern "C" int awakeningSprites(int descriptor, int bothModes, int* out) {
    VoiceChallenge challenge;
    challenge.configure(uint16_t(descriptor));
    int* at = out;
    for (auto sprite : AwakeningSprite::listening(challenge, bothModes))
        *at++ = int(sprite.part), *at++ = sprite.x, *at++ = sprite.y;
    return int(at - out);
}
extern "C" int partMessage(int flags, int* out) {
    using Message = AwakeningScreen::PartMessage;
    const int values[] = {Message::text, Message::color, Message::x, Message::y, Message::width,
                          Message::height, Message::colorRow, int(Message::tiles)};
    for (int value : values) *out++ = value;
    return AwakeningScreen::showsPartMessage(uint16_t(flags));
}
#endif

} // namespace awakening_screen_test
