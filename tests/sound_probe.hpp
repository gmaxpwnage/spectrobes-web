#pragma once

#include "../game/sound/sound_archive.hpp"
#include "../game/sound/sound_mixer.hpp"
#include <cassert>
#include <memory>

namespace sound_test {
using namespace spectrobes::sound;

#ifdef REFERENCE_TEST
inline std::unique_ptr<Archive> archive;
inline std::unique_ptr<Driver> driver;
inline std::unique_ptr<Mixer> mixer;
inline const uint8_t* archiveData;

extern "C" void openSound(const uint8_t* data, unsigned size, const int8_t* sine, const int16_t* decibels, const uint8_t* attack, uint8_t* volume, uint16_t* pitch) {
    Tables t;
    std::copy_n(sine, 33, t.sine.begin()), std::copy_n(decibels, 128, t.decibels.begin()), std::copy_n(attack, 19, t.attack.begin());
    std::copy(t.volume.begin(), t.volume.end(), volume), std::copy(t.pitch.begin(), t.pitch.end(), pitch);
    archiveData = data;
    archive = std::make_unique<Archive>(spectrobes::Bytes{data, size}), driver = std::make_unique<Driver>(t), mixer = std::make_unique<Mixer>();
}
// set: -1 for a song, else the number of a set of effects. It gives the bank and where the commands are in the archive.
extern "C" int startSound(int player, int set, int number, unsigned* where) {
    const auto s = set < 0 ? archive->song(unsigned(number)) : archive->effect(unsigned(set), unsigned(number));
    if (!s) return -1;
    driver->start(player, s.data, s.base, s.offset, archive->bank(s.bank)), driver->setPriority(player, int(s.channelPriority));
    where[0] = unsigned(s.data.data - archiveData), where[1] = unsigned(s.data.size), where[2] = s.base, where[3] = s.offset, where[4] = s.channelPriority;
    return int(s.bank);
}
extern "C" void stopSound(int player) { driver->stop(player); }
extern "C" void fadeSound(int player, int fader) { driver->setFader(player, fader); }
extern "C" void pauseSound(int player, int on) { driver->pause(player, on != 0); }
// One tick. The registers of each channel: control, timer, loop, length, and where the wave is in the archive. Bits tell which
// channels the hardware had finished before it.
extern "C" int tickSound(uint32_t* out, float* sound) {
    unsigned over = 0;
    for (int i = 0; i < 16; ++i) over |= unsigned(mixer->ended(i)) << i;
    driver->tick([&](int i) { return over >> i & 1; });
    for (const auto& v : driver->voices) {
        const unsigned kind = v.kind == Voice::wave ? unsigned(v.sound.format) << 29 | (v.sound.loops ? 1u : 2u) << 27 : 3u << 29 | unsigned(v.duty) << 24;
        *out++ = v.on ? 0x80000000u | kind | unsigned(v.pan) << 16 | unsigned(v.shift) << 8 | v.volume : 0;
        *out++ = uint16_t(0x10000 - v.timer), *out++ = v.sound.loopStart, *out++ = v.sound.loopLength;
        *out++ = v.sound.data ? unsigned(v.sound.data - archiveData) : 0;
    }
    std::fill_n(sound, 500, 0.0f);
    mixer->play(driver->voices, sound, 250, 250 * Driver::ticksPerSecond);
    return int(over);
}
extern "C" int soundPlays(int player) { return driver->playing(player); }
#endif

} // namespace sound_test
