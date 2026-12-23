#pragma once

#include <algorithm>

#include "../story/movie.hpp"
#include "wifi_scene.hpp"

// The Wi-Fi scene (overlay 11) apart from its screens: the setup, the save's Spectrobes, what is drawn in each frame, and
// the player for the films that the server sends.
namespace spectrobes {

struct WifiSystem {
    WifiScene& scene;
    ScriptStack& scripts;                             // The stack that runs the callback
    std::array<std::array<uint16_t, 4>, 2> layers{};  // From 02089C18 and from 02089C88
    std::array<uint16_t, 2> scroll{};                 // 02089C2E and 02089C9E: the pattern behind both screens
    uint16_t dark = 0;                                // scene+0x7F24

    struct File { uint16_t number; uint8_t block; };
    // 020A3904, in the order of loading
    static constexpr std::array<File, 17> files{{{0x79C, 3}, {0x796, 13}, {0x79E, 1}, {0x797, 12}, {0x79D, 2}, {0x798, 8}, {0x7A9, 18},
        {0x7A5, 20}, {0x7A7, 19}, {0x7A4, 21}, {0x7A1, 0}, {0x799, 5}, {0x79B, 4}, {0x7B5, 14}, {0x7B1, 15}, {0x7AC, 16}, {0x7AA, 17}}};
    static constexpr uint32_t firstLink = 0x020F5218;
    static constexpr int savedSound = 8, storedSpectrobes = 100;
    enum class Storage { busy, done, failed, lost };

    // One callback, as WifiScene::run. `host` has load(file, block), newTexts(), which makes both text buffers again,
    // resetScreens(), clearDisplay(), stopFrames(), clearWork(), linkRoot(script), sprites(), models() and frameCount() for the drawing,
    // freeBackup(), freeStored(), freeFile(), freeTexts(), openBackup(count), closeBackup(), leave(), sound(number), and
    // save() and load(), which go on with the backup memory and return a Storage.
    template<class Host> bool run(uint32_t address, Host& host, int& result) {
        result = 0;
        switch (address) {
        case 0x020A2398: host.newTexts(); result = 2; break;
        case 0x020A2424:
            layers[1] = {0x200C, 0x2205, 0x2406, 0x2607};
            host.stopFrames(), host.resetScreens();
            result = 2;
            break;
        case 0x020A3904:
            for (const File& file : files) host.load(file.number, file.block);
            break;
        case 0x020A3CB8:
            scene.busy = 0;
            host.clearWork();
            scene.link = {};
            host.linkRoot(firstLink);
            break;
        case 0x020A3DA8:
            host.clearDisplay();
            scene.display.brightness = {0x4010, 0x4010};
            scene.display.control = {0x911F50, 0x911F30};
            scene.display.blend = 0x2000;
            layers = {{{0x200C, 0x2205, 0x2406, 0x2607}, {0x2004, 0x2205, 0x2406, 0x2607}}};
            host.resetScreens();
            break;
        // Every frame, on the drawing's stack: with models, without, and without a moving pattern
        case 0x020A4694: case 0x020A4738: case 0x020A4768:
            host.sprites();
            if (address == 0x020A4694) host.models();
            if (address != 0x020A4738 && host.frameCount() % 3 == 0) ++scroll[0], ++scroll[1];
            return true;
        // Both screens become dark, or light again.
        case 0x020A7F94: dark = 0; break;
        case 0x020A7F40: case 0x020A7FB8: {
            const bool darker = address == 0x020A7F40;
            dark = uint16_t(darker ? dark + 1 : dark - 1);
            scene.display.brightness.fill(uint16_t(dark | 0x4000));
            if (darker ? dark < 16 : dark != 0) return true;
            break;
        }
        // The save
        case 0x020A7C7C: host.freeBackup(); break;
        case 0x020A7D28: host.openBackup(storedSpectrobes); break;
        case 0x020A7E30: host.freeStored(), host.closeBackup(); break;
        case 0x020A7E98: host.freeFile(), host.freeStored(), host.leave(); break;
        case 0x020A7F24: host.freeTexts(); result = 2; break;
        case 0x020A7CC8: case 0x020A7D6C: {
            const bool save = address == 0x020A7CC8;
            const Storage state = save ? host.save() : host.load();
            if (state == Storage::failed || state == Storage::lost) result = 1;
            if (state != Storage::done) return true;
            if (save) host.sound(savedSound);
            break;
        }
        default: return false;
        }
        scripts.next();
        return true;
    }
};

// The script 020F4DA4, on the connection's stack. The film itself runs as in overlay 1.
struct WifiMovie {
    movie::Playback stream;
    uint16_t level = 0;       // scene+0x6862, how dark
    bool back = false;        // 020F809C: the next picture goes to bank D at 06800000 instead of to 06820000.
    bool shown = false;       // 020F3FCC: the last picture is on the screen, and the other bank is free.
    bool displayOn = false;   // scene+0x682C, bit 0 of POWCNT1
    std::array<uint16_t, 2> brightness{};  // 02089C7C and 02089CEC

    static constexpr uint32_t banks[]{0x06820000, 0x06800000};
    // 020A50E4: the mode in the vertical blanks before the first and after the last picture
    int still() const { return back ? 2 : 6; }
    // 020A5248: the display mode for the main engine while a picture is on it. It shows the bank just filled.
    int flip() {
        const int mode = still();
        back = !back;
        return mode;
    }
    // 020A51D8, in every vertical blank. Returns the mode, or 0 if there is no new picture.
    int blank() {
        if (shown) return 0;
        shown = true;
        return flip();
    }

    // 020A4E10. What a film skipped last stays noted for the next one, which then does not skip its first late picture.
    void begin(unsigned tracks, uint32_t sampleRate, uint32_t videoRate, bool on) {
        const bool skipped = stream.skipped;
        stream.begin(tracks, sampleRate, videoRate);
        stream.skipped = skipped;
        back = false;
        displayOn = on;
    }
    // 020A5340 with two channels and 020A5488 with one. The second channel plays in both cases, silent with one.
    struct Audio {
        uint32_t timer = 0, words = 0, alarm = 0;  // `alarm`: ticks for one block of samples
        std::array<uint8_t, 2> pan{};
    };
    Audio audio(uint32_t sampleRate) const {
        const uint32_t timer = 0xFFB0FF / sampleRate;
        return {timer, stream.capacity * 64, timer * 4, stream.channels == 1 ? std::array<uint8_t, 2>{64, 127} : std::array<uint8_t, 2>{0, 127}};
    }
    // 020A5168, before the film
    void enter() { brightness = {0x4010, 0x8010}; }

    // How long one picture lasts, in ticks of 33.514 MHz / 64
    static uint64_t period(uint32_t videoRate) {
        const uint64_t microseconds = (uint64_t(1000000) << 16) / videoRate;
        return microseconds * 33514 / 64 / 1000;
    }

    // 020A48B4. With a closed lid the film stands still. `host` is that of movie::Playback, with present(address).
    // Returns whether it is over.
    template<class Host> bool step(bool on, Host& host) {
        if (displayOn != on) displayOn = on, ++stream.frames;
        if (!on) return false;
        struct Player {
            WifiMovie& movie;
            Host& host;
            bool available() { return host.available(); }
            void decode() { host.decode(); }
            int audioBlocks() { return host.audioBlocks(); }
            uint64_t consumed() { return host.consumed(); }
            void waitForSpace() { host.waitForSpace(); }
            void readAudio(unsigned channel, unsigned sample) { host.readAudio(channel, sample); }
            void flushAudio(unsigned channel, unsigned sample) { host.flushAudio(channel, sample); }
            void startAudio(unsigned channels) { host.startAudio(channels); }
            void skipVideo() { host.skipVideo(); }
            void waitForFrame() { host.waitForFrame(); }
            void present() {
                host.present(banks[movie.back]);
                movie.shown = false;
            }
        } player{*this, host};
        return stream.advance(player);
    }

    // 020A507C and 020A52FC, then 020A502C and 020A52A0 until they return true.
    void darken(bool lower) {
        level = 16;
        if (lower) brightness[1] = uint16_t(level | 0x8000);
    }
    bool lighten(bool both) {
        --level;
        if (both) brightness[0] = uint16_t(level | 0x4000);
        brightness[1] = uint16_t(level | 0x8000);
        return !level;
    }
};

} // namespace spectrobes
