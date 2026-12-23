#pragma once

#include "../game/story/movie.hpp"
#include <cassert>

namespace movie_test {
using namespace spectrobes::movie;
using spectrobes::Location;

struct Player {
    unsigned blocks = 15, consumedBlocks = 0, reads = 0, flushes = 0;
    bool packet = true, started = false, skipped = false, presented = false, drawn = false;
    uint32_t offsets = 0;

    bool available() const { return packet; }
    void decode() {}
    unsigned audioBlocks() const { return blocks; }
    unsigned consumed() const { return consumedBlocks; }
    void waitForSpace() { ++consumedBlocks; }
    void readAudio(unsigned channel, unsigned offset) {
        ++reads;
        offsets = offsets * 31 + offset + channel;
    }
    void flushAudio(unsigned, unsigned) { ++flushes; }
    void startAudio(unsigned) { started = true; }
    void skipVideo() { skipped = true; }
    void waitForFrame() {}
    void present() { presented = true; }
    void draw() { drawn = true; }
};

inline void testMovie() {
    Scene scene;
    scene.begin(1, 48000, 24 << 16);
    assert(scene.stream.blocksPerFrame == 16 && scene.stream.capacity == 80);
    Location location;
    location.scene = 17;
    for (int frame = 0; frame < 17; ++frame) {
        Player player;
        player.consumedBlocks = frame * 15;
        assert(scene.tick(location, 1, player) == Target::none);
        assert(player.reads == 15 && player.flushes == 15);
    }
    assert(scene.tasks.current().handler == Task::play);
    Player player;
    player.packet = false;
    assert(scene.tick(location, 8, player) == Target::title);
    assert(!player.drawn && scene.finished);
}

#ifdef REFERENCE_TEST
inline Scene movie;
inline Location location;

extern "C" const char* startMovie(int id, int channels, unsigned sampleRate, unsigned videoRate) {
    movie.begin(channels, sampleRate, videoRate);
    location = {};
    location.scene = id;
    return file(id);
}

extern "C" void stepMovie(int pressed, int blocks, unsigned consumed, int* out) {
    Player player;
    player.packet = blocks >= 0;
    player.blocks = blocks;
    player.consumedBlocks = consumed;
    const auto target = movie.tick(location, pressed, player);
    const auto& s = movie.stream;
    const int values[] = {int(target), movie.top, movie.bottom, int(movie.tasks.depth()),
        int(s.frames), int(s.written), int(s.writeSample), s.playing, s.skipped, s.ended,
        int(player.reads), int(player.flushes), int(player.offsets), player.started,
        player.skipped, player.presented, player.drawn, location.flags, location.scene,
        location.previous, location.position.x, location.position.y, location.position.z, location.heading};
    for (int value : values) *out++ = value;
}
#endif

} // namespace movie_test
