// The microphone of the console. The game always records 8000 samples in a second (02048A28 with 0x105D) into a small ring that it
// looks through once in each frame. The page fills it with what a real microphone hears. Without one, or when the
// player holds the key for it, a breath grows and fades by itself.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

#include "../sound/microphone.hpp"

namespace app {

class Ear {
public:
    spectrobes::VoiceSamples heard{};  // the last 16 ms of the microphone, at the lowest gain
    bool open = false;                 // whether there is a microphone
    bool wanted = false;               // whether the game listened in this frame

    void reset() { loudness = 0; }
    // 16 bits with a sign, for the voice. `gain` is the game's own setting (020492E8), and each step doubles the sound.
    const spectrobes::VoiceSamples& voice(bool key, unsigned gain) {
        wanted = true;
        if (open && !key && !loudness) {
            for (unsigned i = 0; i < samples.size(); ++i) samples[i] = amplified(heard[i], gain);
            return samples;
        }
        loudness = std::clamp(loudness + (key ? 96 : -160), 0, 5119);
        samples.fill(int16_t(loudness ? 1024 + loudness : 0));
        return samples;
    }
    // 8 bits around 128, for the breath in the excavation: only the last 64
    std::array<uint8_t, 64> breath(bool key, unsigned gain) {
        wanted = true;
        std::array<uint8_t, 64> bytes;
        bytes.fill(key ? 255 : 128);
        if (open && !key)
            for (unsigned i = 0; i < 64; ++i) bytes[i] = uint8_t((amplified(heard[64 + i], gain) >> 8) + 128);
        return bytes;
    }

private:
    int loudness = 0;
    spectrobes::VoiceSamples samples{};
    static int16_t amplified(int16_t v, unsigned gain) { return int16_t(std::clamp(int(v) * (1 << std::min(gain, 3u)), -32768, 32767)); }
};

} // namespace app
