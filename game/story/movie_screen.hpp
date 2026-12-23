// The films (Seq_Movie, overlay 1, 020B0B34 and 020B0434): the opening of a new game, the one inside the story and the demo of the
// title. The upper screen shows the pictures, 24 in a second. The rules are in game/story/movie.hpp, the decoder in game/story/movie_decoder.hpp.
#pragma once

#include "movie.hpp"
#include "movie_decoder.hpp"
#include "../map/field_save.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class MovieScreen : public Screen {
    using Tables = spectrobes::movie::Tables;
    static Tables tables(Console& c) {
        Tables t;
        c.memory.copyOut(Tables::scalesAt, t.scales.data(), unsigned(sizeof t.scales));
        c.fast(Tables::codesAt, t.codes.data(), t.codes.size()), c.fast(Tables::correctedAt, t.corrected.data(), t.corrected.size());
        return t;
    }
    static std::vector<uint8_t> read(Console& c, uint16_t scene) {
        const auto file = c.file(spectrobes::movie::file(scene));
        return {file.data, file.data + file.size};
    }
public:
    using Target = spectrobes::movie::Target;

    MovieScreen(Console& c, Storage& s)
        : console(c), save(s), location(field_save::read(s).location), film((c.begin(1, {-1, -1, -1}), read(c, location.scene)), tables(c)) {
        const auto& head = film.header();
        scene.begin(head.tracks, head.sampleRate, head.rate);
        console.speaker.film.open(head.tracks, head.sampleRate);
        colors.assign(size_t(head.width) * head.height * 4, 0);
        lights();
    }
    ~MovieScreen() override { console.speaker.film.close(); }

    bool frame(const Input& in) override {
        keys |= in.newKeys;
        clock += film.header().rate;
        if (clock >= frameLength) clock -= frameLength, due = true;
        // The first pictures are only decoded, and after the last one nothing waits for the clock of the film.
        const auto& stream = scene.stream;
        if (!due && !stream.ended && !film.finished() && stream.frames + 1 >= stream.prebuffer) return true;
        left = scene.tick(location, keys, *this);
        keys = 0, lights();
        if (left == Target::none) return true;
        auto now = field_save::read(save);
        now.location = location;
        field_save::write(save, now);
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? lower : upper; }
    const Film* cinema() const override { return &shown; }
    Target target() const { return left; }

    // --- What the rules ask for
    bool available() const { return !film.finished(); }
    void decode() {
        blocks.clear();
        film.next([&](unsigned, const auto& samples) { blocks.insert(blocks.end(), std::begin(samples), std::end(samples)); });
    }
    unsigned audioBlocks() const { return unsigned(blocks.size()) / (block * film.header().tracks); }
    uint64_t consumed() const { return console.speaker.film.heard() / block; }
    void waitForSpace() { throw std::runtime_error("The sound of the film is too long."); }
    void readAudio(unsigned channel, uint32_t) {
        if (channel + 1 != film.header().tracks) return;
        for (unsigned i = 0; i < block; ++i)
            for (unsigned c = 0; c <= channel; ++c) console.speaker.film.put(blocks[taken + c * block + i]);
        taken += block * (channel + 1);
        if (taken == blocks.size()) taken = 0;
    }
    void flushAudio(unsigned, uint32_t) {}
    void startAudio(unsigned) { console.speaker.film.start(); }
    void skipVideo() {}
    void waitForFrame() { due = false; }
    void present() { film.colors24(colors.data()), shown.colors = colors.data(), ++shown.number; }
    void draw() {}

private:
    static constexpr unsigned block = spectrobes::movie::SoundDecoder::samples;
    static constexpr uint32_t frameLength = 3920763;  // 59.8261 in the units of the film's rate
    Console& console;
    Storage& save;
    spectrobes::Location location;
    spectrobes::movie::Decoder film;
    spectrobes::movie::Scene scene;
    ScreenRegisters upper, lower;
    std::vector<uint8_t> colors;
    std::vector<int16_t> blocks;
    size_t taken = 0;
    Film shown;
    uint32_t clock = 0;
    uint16_t keys = 0;
    bool due = false;
    Target left = Target::none;

    void lights() {
        const auto level = [](int v) { return uint16_t(v > 0 ? 0x4000 | v : v < 0 ? 0x8000 | -v : 0); };
        upper.brightness = level(scene.top), lower.brightness = level(scene.bottom);
    }
};

} // namespace app
