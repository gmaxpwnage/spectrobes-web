// What every scene shares: the cartridge's files, the memory with its table of display slots, text and transfers.
#pragma once

#include <array>
#include <optional>
#include <string>

#include "../game/random.hpp"
#include "../game/display_registers.hpp"
#include "../game/font.hpp"
#include "../game/screen_host.hpp"
#include "../game/sprite_list.hpp"
#include "cartridge.hpp"
#include "memory.hpp"

namespace app {
using namespace spectrobes;

struct Input {
    bool pressed = false, released = false, touching = false;  // the pen, in this frame
    int x = 0, y = 0;
    uint16_t keys = 0, newKeys = 0;                            // as in the console's register, 1 for a key that is down
    enum Key : uint16_t { a = 1, b = 2, select = 4, start = 8, right = 16, left = 32, up = 64, down = 128, r = 256, l = 512, x_ = 1024, y_ = 2048 };
};

class Console {
public:
    static constexpr uint32_t layers = 0x02089CF0;
    static constexpr uint32_t shadowSprites = 0x02089F58, shadowEnd = 0x0208A758;  // 0x400 bytes per screen
    Memory memory;
    Pack common, localized;
    font::Renderer text;

    explicit Console(std::vector<uint8_t> dump) : cartridge(std::move(dump)), program(cartridge.program()) {
        const Bytes image{program.data.data(), program.data.size()};
        const auto table = [&](uint32_t address) { return image.slice(address - program.address, 4 * fileCount + 4); };
        common = {table(0x02069584), cartridge.file("PackData/_out.pck")};
        localized = {table(0x0205F8B8), cartridge.file("PackData/_out_US.pck")};
        if (!common.offsets.data || !localized.offsets.data) throw std::runtime_error("The program on this cartridge is incomplete.");
        auto fonts = font::Resources::load(common);
        if (!fonts) throw std::runtime_error("The fonts on this cartridge are damaged.");
        letters = std::move(*fonts);
        text = letters.renderer();
    }
    Console(const Console&) = delete;

    // A scene starts with empty memory, the program and its overlay.
    void begin(unsigned overlay) {
        memory.reset(), queue.clear();
        if (overlay != loaded) code = cartridge.overlay(overlay), loaded = overlay;
        for (const auto* image : {&program, &code}) memory.write(image->address, image->data.data(), uint32_t(image->data.size()));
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
    uint32_t slot(unsigned number) { return memory.word(layers + 28 * number); }

    Bytes file(const std::string& path) const { return cartridge.file(path); }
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
        h.sound = [](uint32_t, uint32_t) {};
        h.fading = [](bool) {};
        h.brightness = [](bool, uint16_t) {};
        const auto unknown = [](uint32_t command) -> bool {
            throw std::runtime_error("The scene ran a command that is not recovered: " + std::to_string(command));
        };
        h.callback = [](uint32_t callback, sprites::Sprite&) {
            if (callback != 0x0201D2F4 && callback != 0x0201D2F8) throw std::runtime_error("The scene has a sprite with an unknown callback: " + std::to_string(callback));
        };
        h.command = [unknown](uint32_t command, sprites::Sprite&) { return unknown(command); };
        h.windowCommand = [unknown](uint32_t command, sprites::Window&) { return unknown(command); };
        return h;
    }
    // 0201CE48, 0201CC70 and 0201CF04 after the shadow was cleared (0201D2F4 is the callback that does nothing)
    void runSprites(std::vector<sprites::Sprite>& list, const sprites::Host& host, int16_t scrollX = 0, int16_t scrollY = 0) {
        uint32_t upper = shadowSprites, lower = shadowSprites + 0x400;
        sprites::runList(list, host);
        sprites::drawList(list, scrollX, scrollY, upper, lower, [this](uint32_t at) { return memory.half(at); },
                          [this](uint32_t at, uint16_t v) { memory.writeHalf(at, v); });
        sprites::settle(list);
    }

    // What waits for the blank between two pictures.
    struct Transfer { uint32_t from, to, bytes; };
    std::vector<Transfer> queue;
    // 02007A88. Its two numbers stay where the game has them.
    unsigned random(unsigned limit) {
        spectrobes::Random r{memory.half(0x02075070), memory.half(0x02075074)};
        const auto value = r.below(uint16_t(limit));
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
    static constexpr unsigned fileCount = 0x7D3;
    Cartridge cartridge;
    Cartridge::Image program, code;
    unsigned loaded = ~0u;
    font::Resources letters;
};

} // namespace app
