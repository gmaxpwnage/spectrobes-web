// What every scene shares: the cartridge's files, the memory with its table of display slots, text and transfers.
#pragma once

#include <array>
#include <optional>
#include <string>

#include "../core/random.hpp"
#include "../graphics/display_registers.hpp"
#include "../graphics/font.hpp"
#include "screen_host.hpp"
#include "../graphics/sprite_list.hpp"
#include "cartridge.hpp"
#include "ear.hpp"
#include "speaker.hpp"
#include "memory.hpp"

namespace app {
using namespace spectrobes;

struct Input {
    bool pressed = false, released = false, touching = false;  // the pen, in this frame
    int x = 0, y = 0;
    uint16_t keys = 0, newKeys = 0;                            // as in the console's register, 1 for a key that is down
    bool blowing = false;                                      // into the microphone
    enum Key : uint16_t { a = 1, b = 2, select = 4, start = 8, right = 16, left = 32, up = 64, down = 128, r = 256, l = 512, x_ = 1024, y_ = 2048 };
};

class Console {
public:
    static constexpr uint32_t layers = 0x02089CF0;
    static constexpr uint32_t shadowSprites = 0x02089F58, shadowEnd = 0x0208A758;  // 0x400 bytes per screen
    Memory memory;
    Pack common, localized;
    font::Renderer text;
    Speaker speaker;
    Ear ear;

    explicit Console(std::vector<uint8_t> dump) : cartridge(std::move(dump)), program(cartridge.program()) {
        const Bytes image{program.data.data(), program.data.size()};
        // A table of places ends with the size of its pack.
        const auto pack = [&](uint32_t address, const char* path) {
            const auto payload = cartridge.file(path);
            const uint32_t from = address - program.address;
            uint32_t size = 0;
            while (image.contains(from + size, 4) && image.word(from + size) < payload.size) size += 4;
            return Pack{image.slice(from, size + 4), payload};
        };
        common = pack(0x02069584, "PackData/_out.pck"), localized = pack(0x0205F8B8, "PackData/_out_US.pck");
        if (!common.offsets.data || !localized.offsets.data) throw std::runtime_error("The program on this cartridge is incomplete.");
        auto fonts = font::Resources::load(common);
        if (!fonts) throw std::runtime_error("The fonts on this cartridge are damaged.");
        letters = std::move(*fonts);
        text = letters.renderer();
    }
    Console(const Console&) = delete;

    // A scene starts with empty memory, the program and its overlay. Only the random numbers go on from the scene before:
    // the game sets them once, when the console is turned on (02007B0C).
    bool seeded = false, repeats = false;  // repeats: every scene starts with the same random numbers, for tests
    using Banks = spectrobes::sound::Library::Groups;
    // The banks of sounds are in the rows of the scenes (from 02073DE0). Most scenes of an overlay have the same.
    static Banks banks(unsigned overlay) { return overlay <= 1 ? Banks{0, 1, 2} : overlay == 4 ? Banks{1, 3, -1} : overlay == 9 ? Banks{5, -1, -1} : Banks{0, 1, 4}; }
    void begin(unsigned overlay) { begin(overlay, banks(overlay)); }
    void begin(unsigned overlay, const Banks& groups) {
        const bool goesOn = seeded && !repeats;
        const uint16_t seed = goesOn ? memory.half(0x02075070) : 0x1972, mix = goesOn ? memory.half(0x02075074) : 0x0917;
        memory.reset(), queue.clear();
        sounds().asked.clear(), ear.reset();
        sounds().load(groups);
        if (overlay != loaded) code = cartridge.overlay(overlay), loaded = overlay;
        for (const auto* image : {&program, &code}) memory.write(image->address, image->data.data(), uint32_t(image->data.size()));
        memory.writeHalf(0x02075070, seed), memory.writeHalf(0x02075074, mix), seeded = true;
        if (repeats) text.ink = 2;  // 0208A758 also stays from scene to scene
    }

    // 0201E56C for text backgrounds: colors, tiles and maps, 28 bytes for each.
    void placeLayers(const ScreenRegisters& top, const ScreenRegisters& bottom) {
        const auto set = [&](unsigned slot, uint32_t base, uint32_t bytes) {
            memory.writeWord(layers + 28 * slot, base), memory.writeWord(layers + 28 * slot + 4, bytes);
        };
        for (unsigned i = 0; i < 4; ++i) set(i, 0x05000000 + 0x200 * i, 2);
        for (unsigned screen = 0; screen < 2; ++screen) {
            const auto& r = screen ? bottom : top;
            const uint32_t base = screen ? 0x06200000 : 0x06000000 + (r.control >> 24 & 7) * 0x10000;
            const uint32_t maps = screen ? 0x06200000 : 0x06000000 + (r.control >> 27 & 7) * 0x10000;
            for (unsigned i = 0; i < 4; ++i) {
                set(4 + 4 * screen + i, base + (r.layers[i] >> 2 & 15) * 0x4000, r.layers[i] & 0x80 ? 64 : 32);
                set(14 + 4 * screen + i, maps + (r.layers[i] >> 8 & 31) * 0x800, 2);
            }
        }
        set(12, 0x06400000, 32), set(13, 0x06600000, 32);
    }
    int rank(unsigned experience) {  // 02013A68, the excavation level
        for (unsigned i = 0; i < 6; ++i)
            if (experience < memory.half(0x02075244 + 2 * i)) return int(i) + 1;
        return 0;
    }
    uint32_t slot(unsigned number) { return memory.word(layers + 28 * number); }

    Bytes file(const std::string& path) const { return cartridge.file(path); }
    // The sounds of the game (0202752C and its neighbors)
    spectrobes::sound::Library& sounds() {
        if (!speaker.game) {
            using spectrobes::sound::Tables;
            Tables t;
            fast(Tables::sineAt, t.sine.data(), sizeof t.sine), fast(Tables::decibelsAt, t.decibels.data(), sizeof t.decibels);
            fast(Tables::attackAt, t.attack.data(), sizeof t.attack);
            speaker.game = std::make_unique<spectrobes::sound::Library>(cartridge.file("Sound/sound_data.sdat"), t);
        }
        return *speaker.game;
    }
    // Most scenes name a handle and a number. The first handle has the music.
    void sound(unsigned handle, unsigned number) { handle ? void(sounds().effect(int(handle), 0, int(number))) : sounds().music(0, int(number)); }
    // From the faster memory of both processors
    void fast(uint32_t at, void* to, size_t size) {
        auto* out = static_cast<uint8_t*>(to);
        if (quick.empty()) {
            quick = cartridge.fast();
            for (auto& image : cartridge.fast(true)) if (image.address >= 0x03000000) quick.push_back(std::move(image));
        }
        for (const auto& image : quick)
            if (at >= image.address && at + size <= image.address + image.data.size()) return void(std::copy_n(&image.data[at - image.address], size, out));
        throw std::runtime_error("The program on this cartridge is incomplete.");
    }
    static Bytes need(const Pack& pack, unsigned file, uint32_t at = 0, uint32_t size = 0) {
        const auto entry = pack.entry(file);
        const auto part = size ? entry.slice(at, size) : entry;
        if (!part.data) throw std::runtime_error("The cartridge has no file " + std::to_string(file) + ".");
        return part;
    }
    void put(Bytes from, uint32_t to) { memory.write(to, from.data, uint32_t(from.size)); }
    // 020069E4. The first byte names the packing.
    static std::vector<uint8_t> unpack(Bytes file) {
        std::optional<std::vector<uint8_t>> out;
        const unsigned kind = file.data ? file.data[0] >> 4 : 15;
        if (kind == 0) out.emplace(file.data + 4, file.data + std::min<size_t>(file.size, file.word(0) >> 8));
        if (kind == 1) out = unpackLz10(file);
        if (kind == 3) out = unpackRl(file);
        if (!out) throw std::runtime_error("A file of the cartridge cannot be unpacked.");
        return std::move(*out);
    }
    // 0201DFE0: a packed file of the common pack.
    void loadPacked(unsigned file, unsigned to) {
        const auto data = unpack(need(common, file));
        memory.write(slot(to), data.data(), uint32_t(data.size()));
    }

    void write(uint32_t buffer, const std::vector<uint16_t>& line, const screens::ScreenHost::Text& t) {
        const font::Canvas canvas{memory.at(buffer, 32 * t.columns * t.rows), t.columns, t.rows, 256, 256};
        text.draw(canvas, line.data(), t.mode, uint16_t(t.x), uint16_t(t.y));
    }
    // Text in a file, up to its end mark; `at` for a row of a table
    static std::vector<uint16_t> textOf(Bytes file, uint32_t at = 0) {
        return line([&](unsigned i) { return file.half(at + 2 * i); });
    }
    std::vector<uint16_t> message(unsigned file) const { return textOf(need(localized, file)); }  // 02020E08
    // 02006424: into the memory of the display at the next blank
    void send(const uint8_t* data, uint32_t to, uint32_t bytes) {
        const uint32_t from = memory.allocate(bytes);
        memory.write(from, data, bytes), queue.push_back({from, to, bytes});
    }

    template <class Half>
    static std::vector<uint16_t> line(Half&& half) {
        std::vector<uint16_t> out;
        do out.push_back(half(unsigned(out.size()))); while (out.back() != 0xFFFF && out.size() < 4096);
        out.back() = 0xFFFF;
        return out;
    }

    // 020215F4: the colors of the text, one palette of the slot. The lines come close together again.
    void textPalette(unsigned kind, unsigned to, unsigned palette) {
        text.spacing = {};
        const auto data = unpack(need(common, memory.word(0x0206EE48 + 4 * kind)));
        memory.write(slot(to) + 32 * palette, data.data(), 32);
    }

    sprites::Host spriteHost() {
        sprites::Host h;
        h.read = [this](uint32_t at) { return memory.word(at); };
        h.sound = [this](uint32_t handle, uint32_t number) { sound(handle, number); };
        h.fading = [](bool) {};
        h.brightness = [](bool, uint16_t) {};
        const auto unknown = [](uint32_t command) -> bool {
            throw std::runtime_error("The scene ran a command that is not recovered: " + std::to_string(command));
        };
        h.callback = [](uint32_t callback, sprites::Sprite&) {
            if (callback != 0x0201D2F4 && callback != 0x0201D2F8) throw std::runtime_error("The scene has a sprite with an unknown callback: " + std::to_string(callback));
        };
        h.command = [unknown](uint32_t command, sprites::Sprite& s) {
            if (command == 0x0201CB64) return s.script -= 4, false;  // the windows' word for "stop here", used by some sprites
            return unknown(command);
        };
        h.windowCommand = [unknown](uint32_t command, sprites::Window&) { return unknown(command); };
        return h;
    }
    // 0201CE48, 0201CC70 and 0201CF04 after the shadow was cleared (0201D2F4 is the callback that does nothing)
    void runSprites(std::vector<sprites::Sprite>& list, const sprites::Host& host, int16_t scrollX = 0, int16_t scrollY = 0, uint32_t upper = shadowSprites) {
        sprites::runList(list, host);
        drawSprites(list, scrollX, scrollY, upper);
        sprites::settle(list);
    }
    void drawSprites(const std::vector<sprites::Sprite>& list, int16_t scrollX = 0, int16_t scrollY = 0, uint32_t upper = shadowSprites) {
        uint32_t lower = shadowSprites + 0x400;
        sprites::drawList(list, scrollX, scrollY, upper, lower, [this](uint32_t at) { return memory.half(at); },
                          [this](uint32_t at, uint16_t v) { memory.writeHalf(at, v); });
    }

    // What waits for the blank between two pictures.
    struct Transfer { uint32_t from, to, bytes; };
    std::vector<Transfer> queue;
    // 02007A88. Its two numbers stay where the game has them.
    unsigned random(unsigned limit) {
        spectrobes::Random r{memory.half(0x02075070), memory.half(0x02075074)};
        const auto value = r.below(limit);
        return memory.writeHalf(0x02075070, r.seed), memory.writeHalf(0x02075074, r.mix), value;
    }
    void clearSprites() {
        for (uint32_t at = shadowSprites; at != shadowEnd; at += 4) memory.writeHalf(at, 0), memory.writeHalf(at + 2, 0x180);
    }
    void blank() {
        for (const auto& t : queue) {
            memory.copy(t.from, t.to, t.bytes);
            if (t.to >= Memory::textureBase && t.to < 0x07000000) ++memory.textureChanges;
        }
        queue.clear();
        memory.copy(shadowSprites, 0x07000000, 0x800);
    }

private:
    Cartridge cartridge;
    std::vector<Cartridge::Image> quick;
    Cartridge::Image program, code;
    unsigned loaded = ~0u;
    font::Resources letters;
};

} // namespace app
