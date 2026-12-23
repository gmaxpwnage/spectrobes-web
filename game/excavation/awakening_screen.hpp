#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "voice_meter.hpp"

namespace spectrobes::excavation {

// The two-dimensional parts of the awakening machine: which files fill the
// backgrounds and sprites, how the layers are set up, and where sprites start
// (ASUE, ARM9 overlay 5). All files are in PackData/_out_US.pck.

// Display memory by the numbers that the loader uses (0201E56C). "Main" is the
// screen that also shows the models.
enum class DisplaySlot : uint8_t {
    mainColors, mainSpriteColors, subColors, subSpriteColors,
    mainTiles,                        // Plus the background, 0 to 3.
    subTiles = 8,
    mainSpriteTiles = 12, subSpriteTiles,
    mainMap,                          // Plus the background, 0 to 3.
    subMap = 18
};
constexpr DisplaySlot operator+(DisplaySlot slot, unsigned background) {
    return DisplaySlot(unsigned(slot) + background);
}

// One screen's control registers. The scene never moves the tiles or maps with
// the fields of the display register, so only the background controls count.
struct DisplayLayers {
    uint32_t control = 0;
    std::array<uint16_t, 4> backgrounds{};

    uint32_t tiles(unsigned background) const { return (backgrounds[background] >> 2 & 15) * 0x4000u; }
    uint32_t map(unsigned background) const { return (backgrounds[background] >> 8 & 31) * 0x800u; }
};

struct AwakeningScreen {
    struct File {
        uint16_t id;
        DisplaySlot slot;
    };

    // What the scene puts on the screens. The reveal only replaces the main
    // screen and leaves the sub screen as it was while listening.
    std::vector<File> files;
    DisplayLayers main, sub;

    // 020A4390. Flag 329 unlocks the second way to call, with which the player
    // chooses the color, and a different set of screen colors.
    static constexpr uint16_t bothModesFlag = 329;

    // 020A2DC0 and 020A8434. The scene opens with the fossil selection and loads
    // what the later screens share with it. The file `shutters` goes through
    // Shutters::draw to the map of sub background 3.
    static constexpr uint16_t shutters = 0x661;
    static constexpr uint16_t scrollLeft = uint16_t(-32), scrollRight = 32; // Of main backgrounds 1 and 2.
    static constexpr uint16_t dark = 0x401F;                                // Brightness of both screens.
    void enter(bool bothModes) {
        using Slot = DisplaySlot;
        showSelection(bothModes);
        for (File file : {File{0x638, Slot::mainTiles + 1}, {0x654, Slot::mainMap + 1}, {0x655, Slot::mainMap + 2},
                          {0x644, Slot::subTiles + 0}})
            files.push_back(file);
        main = {0x11F18, {3, 0x5002, 0x5201, 0x1400}};
        sub = {0x11710, {0x180B, 0x1902, 0x1A01, 0x1B08}};
    }

    // 020A8118. Back to choosing a fossil.
    void showSelection(bool bothModes) {
        using Slot = DisplaySlot;
        files = {{uint16_t(bothModes ? 0x648 : 0x649), Slot::mainColors},
                 {uint16_t(bothModes ? 0x64D : 0x64E), Slot::subColors},
                 {0x656, Slot::mainMap + 3},
                 {0x64A, Slot::mainSpriteColors},
                 {0x635, Slot::mainSpriteTiles},
                 {0x645, Slot::subTiles + 1},
                 {0x65B, Slot::subMap + 0},
                 {0x65E, Slot::subMap + 1},
                 {0x65F, Slot::subMap + 2},
                 {0x653, Slot::subSpriteColors},
                 {0x637, Slot::subSpriteTiles}};
        main.control = 0x10F18;
        main.backgrounds[1] = 0x5002;
        main.backgrounds[2] = 0x5201;
        main.backgrounds[3] = 0x5400;
        sub.backgrounds[0] = 0x180B;
        sub.backgrounds[2] = 0x1A01;
    }

    // 020A4094. Calling into the microphone. The map of sub background 1 is a
    // wave that alternates while listening, see VoiceScene::listen. A piece of the
    // map 0x666 goes into that of sub background 2 for the names of the colors.
    static constexpr uint16_t waves[] = {0x662, 0x663};
    static constexpr DisplaySlot waveSlot = DisplaySlot::subMap + 1;
    void showListening(bool bothModes) {
        using Slot = DisplaySlot;
        files = {{uint16_t(bothModes ? 0x648 : 0x649), Slot::mainColors},
                 {uint16_t(bothModes ? 0x64F : 0x650), Slot::subColors},
                 {0x64A, Slot::mainSpriteColors},
                 {0x635, Slot::mainSpriteTiles},
                 {0x646, Slot::subTiles + 1},
                 {0x65C, Slot::subMap + 0},
                 {uint16_t(bothModes ? 0x665 : 0x664), Slot::subMap + 2},
                 {0x653, Slot::subSpriteColors},
                 {0x637, Slot::subSpriteTiles}};
        sub.control = 0x11D10;
    }

    // 020A3DD8. The awakened Spectrobe.
    void showReveal() {
        using Slot = DisplaySlot;
        files = {{0x64C, Slot::mainColors},
                 {0x639, Slot::mainTiles + 1},
                 {0x65A, Slot::mainMap + 3},
                 {0x64B, Slot::mainSpriteColors},
                 {0x636, Slot::mainSpriteTiles}};
        main.control = 0x10118;
        main.backgrounds = {3, 0x1000, 0x1201, 0x1400};
    }

    // Also 020A3DD8. "This fossil has ... Custom Part!" The text waits on main
    // background 3, which VoiceScene turns on until the player taps. The game
    // writes the name of the part in place of the code 0xFFD5.
    struct PartMessage {
        static constexpr uint16_t text = 0x4C4, nameCode = 0xFFD5;
        static constexpr int width = 256, height = 48, x = 2, y = 0, color = 6, colorRow = 10;
        static constexpr uint32_t tiles = 0x5800; // Offset from the tiles of background 1.
    };
    static bool showsPartMessage(uint16_t recordFlags) { return recordFlags == 1; }
};

// 020A3ADC. The sprites that the listening screen starts with. All but the one
// of the reveal are on the sub screen.
struct AwakeningSprite {
    enum class Part : uint8_t {
        lowMark, highMark, // Ends of the range to hit with the voice.
        onlyMark,          // Instead of both, if any loud call will do.
        status, title, talkButton, cancelButton,
        meterCover,        // Six that hide the meter, see VoiceMeter::segment.
        lamp, modeKnob, modeTrack,
        frame              // Of the reveal.
    };
    Part part;
    int16_t x, y;

    static std::vector<AwakeningSprite> listening(const VoiceChallenge& challenge, bool bothModes) {
        std::vector<AwakeningSprite> sprites;
        auto add = [&](Part part, int x, int y) { sprites.push_back({part, int16_t(x), int16_t(y)}); };
        const int low = 32 + 12 * challenge.low;
        if (challenge.high < 16) {
            add(Part::lowMark, low, 104);
            add(Part::highMark, 12 + 12 * challenge.high, 104);
        } else {
            add(Part::onlyMark, low, 104);
        }
        add(Part::title, 128, 0);
        add(Part::talkButton, 128, 170);
        add(Part::cancelButton, 238, 18);
        add(Part::status, 128, 80);
        for (int i = 0; i < 6; ++i) add(Part::meterCover, 384, 104);
        // Two rows of three lamps. The mode switch takes the place of the left one.
        if (bothModes) {
            add(Part::modeKnob, 12, 168);
            add(Part::modeTrack, 33, 176);
        } else {
            for (int x : {12, 32, 52}) add(Part::lamp, x, 168);
        }
        for (int x : {204, 224, 244}) add(Part::lamp, x, 168);
        return sprites;
    }
    static AwakeningSprite reveal() { return {Part::frame, 0, 0}; }
};

} // namespace spectrobes::excavation
