// The game's state and the save chip of the card. The page keeps the chip's contents between visits.
#pragma once

#include <array>
#include <cstring>
#include <functional>
#include <vector>

#include "../save/new_game.hpp"
#include "../save/save_file.hpp"
#include "console.hpp"

namespace app {

class Storage {
public:
    struct Chip {
        std::vector<uint8_t> data = std::vector<uint8_t>(0x10000, 0xFF);
        std::function<uint64_t()> clock = [] { return uint64_t(0); };  // seconds since 2000
        unsigned changes = 0;
        uint32_t size() const { return uint32_t(data.size()); }
        bool identify() const { return true; }
        bool read(uint32_t at, uint8_t* to, uint32_t count) const { return std::memcpy(to, &data[at], count), true; }
        bool write(uint32_t at, const uint8_t* from, uint32_t count) { return std::memcpy(&data[at], from, count), ++changes, true; }
    };
    static constexpr uint32_t stateSize = 0x1C6C;

    Chip chip;
    save_file::Session session;
    std::array<uint8_t, stateSize> state{};  // what 02089AF4 points to
    uint32_t seconds = 0;                    // played, from the last look at the title's part of the save
    std::function<uint16_t()> timer = [] { return uint16_t(0); };  // the hardware timer that random numbers come from

    uint16_t half(uint32_t at) const { return uint16_t(state[at] | state[at + 1] << 8); }
    uint32_t word(uint32_t at) const { return half(at) | uint32_t(half(at + 2)) << 16; }
    void setHalf(uint32_t at, uint32_t v) { state[at] = uint8_t(v), state[at + 1] = uint8_t(v >> 8); }
    void setWord(uint32_t at, uint32_t v) { setHalf(at, v), setHalf(at + 2, v >> 16); }
    void setFlag(unsigned number) { state[8 + number / 8] |= uint8_t(1u << number % 8); }  // 020172F8
    bool flag(unsigned number) const { return word(8 + number / 32 * 4) >> number % 32 & 1; }  // 02017344

    // The Spectrobes in the storage, with the parts, species and colors that the player has seen
    Collection collection() {
        Collection c;
        session.boxes.resize(sizeof c.stored);
        std::memcpy(c.stored.data(), session.boxes.data(), sizeof c.stored);
        std::copy_n(&state[0x1478], c.partCounts.size(), c.partCounts.begin());
        seen(c, [this](uint32_t at, uint32_t& bits) { bits = word(at); });
        return c;
    }
    void keep(Collection& c) {
        std::memcpy(session.boxes.data(), c.stored.data(), sizeof c.stored);
        std::copy(c.partCounts.begin(), c.partCounts.end(), &state[0x1478]);
        seen(c, [this](uint32_t at, uint32_t& bits) { setWord(at, bits); });
    }

    // One step of a job: 0 while it goes on, 1 once it is done, else what is wrong
    int poll(save_file::Job job) { return int(session.poll(job, chip, state.data(), &seconds)); }

    // 020133AC
    void turnOn(Console& c) {
        state.fill(0);
        image([&](auto& all) { NewGame::powerOn(all, name(c, 0x0206E938)); });
        state[0x1C60] = 1;  // 02011930: the language of the console, English in place of Japanese
        session = {};
    }
    // 020A3E5C, with overlay 6 loaded
    void newGame(Console& c) {
        const auto items = Console::need(c.localized, 0x7CB);
        uint16_t health = 0;
        for (uint32_t at = 0; at + 80 <= items.size; at += 80)
            if (items.half(at) == NewGame::armor) health = items.half(at + 64);
        image([&](auto& all) { NewGame::start(all, {name(c, 0x020CC760), name(c, 0x020CC780)}, health); });
    }
    // 020A443C: a new file with nothing but the first two Spectrobes
    void beginFile(Console& c) {
        Collection collection;
        NewGame::store(collection, {name(c, 0x020CC720), name(c, 0x020CC740)}, timer);
        boxes.resize(sizeof collection.stored);
        std::memcpy(boxes.data(), collection.stored.data(), boxes.size());
        setWord(0x1118, ~0u), setWord(0x111C, ~0u);
        session.beginSave(boxes.data(), 0x80, 4);
    }
    // 0204A018 and 0204A694: when the time that counts as played began
    void noteTime() {
        const uint64_t now = chip.clock();
        setWord(0x1118, uint32_t(now)), setWord(0x111C, uint32_t(now >> 32));
    }

    static NewGame::Name name(Console& c, uint32_t at) {
        NewGame::Name text;
        for (uint32_t i = 0; i < text.size(); ++i) text[i] = c.memory.half(at + 2 * i);
        return text;
    }

private:
    std::vector<uint8_t> boxes;

    template <class Use>
    static void seen(Collection& c, Use&& use) {
        const auto list = [&](uint32_t at, auto& all) { for (auto& bits : all) use(at, bits), at += 4; };
        list(0x157C, c.known), list(0x1588, c.alsoKnown), list(0x1604, c.knownColors), list(0x1620, c.knownParts);
    }
    template <class Change>
    void image(Change&& change) {
        NewGame::Image all;
        std::memcpy(all.data(), state.data(), all.size());
        change(all);
        std::memcpy(state.data(), all.data(), all.size());
    }
};

} // namespace app
