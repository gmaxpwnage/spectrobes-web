// Reads what the recovered code needs from the player's cartridge dump: the ARM9 program, its overlays and files.
#pragma once

#include <cctype>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "../game/resources.hpp"

namespace app {
using spectrobes::Bytes;

// Nintendo's backwards LZ, with which the program and the overlays are packed.
inline std::vector<uint8_t> unpackBackwards(std::vector<uint8_t> data) {
    if (data.size() < 8) return data;
    const Bytes in{data.data(), data.size()};
    const uint32_t sizes = in.word(data.size() - 8), grows = in.word(data.size() - 4);
    if (!grows) return data;
    const size_t packed = sizes & 0xFFFFFF, footer = sizes >> 24, end = data.size();
    if (packed > end || footer < 8 || footer > packed) throw std::runtime_error("The program on this cartridge is damaged.");
    const size_t start = end - packed;
    data.resize(end + grows);
    size_t from = end - footer, to = data.size();
    while (from > start) {
        const unsigned flags = data[--from];
        for (unsigned bit = 128; bit && from > start; bit >>= 1) {
            if (!(flags & bit)) {
                data[--to] = data[--from];
                continue;
            }
            if (from < start + 2) throw std::runtime_error("The program on this cartridge is damaged.");
            const unsigned pair = data[from - 1] << 8 | data[from - 2];
            from -= 2;
            const size_t back = (pair & 0xFFF) + 3;
            for (unsigned count = (pair >> 12) + 3; count && to > start; --count) {
                --to;
                if (to + back >= data.size()) throw std::runtime_error("The program on this cartridge is damaged.");
                data[to] = data[to + back];
            }
        }
    }
    return data;
}

class Cartridge {
public:
    struct Image {
        uint32_t address;
        std::vector<uint8_t> data;
    };

    explicit Cartridge(std::vector<uint8_t> dump) : rom(std::move(dump)) {
        if (rom.size() < 0x200 || std::string(rom.begin() + 12, rom.begin() + 16) != "ASUE")
            throw std::runtime_error("This is not the USA version of Spectrobes (ASUE).");
    }
    Bytes all() const { return {rom.data(), rom.size()}; }
    Bytes slice(size_t at, size_t size) const {
        const auto part = all().slice(at, size);
        if (!part.data) throw std::runtime_error("The cartridge file is incomplete.");
        return part;
    }

    // The packed part ends where the program's own parameters say, behind the mark 0xDEC00621.
    Image program() const {
        const auto head = all();
        const uint32_t address = head.word(0x28);
        auto part = slice(head.word(0x20), head.word(0x2C));
        uint32_t cleared = 0;
        for (size_t at = 28; at + 8 <= part.size; at += 4) {
            if (part.word(at) != 0xDEC00621 || part.word(at + 4) != 0x2106C0DE) continue;
            const uint32_t end = part.word(at - 8);
            cleared = part.word(at - 16);
            if (end) part = part.slice(0, end - address);
            break;
        }
        if (!cleared || !part.data) throw std::runtime_error("The program on this cartridge is damaged.");
        auto data = unpackBackwards({part.data, part.data + part.size});
        // What follows is for other memory, and the program clears its place.
        data.resize(std::min<size_t>(data.size(), cleared - address));
        return {address, std::move(data)};
    }
    // The parts of the program that go to the faster memory (the list at the first of those parameters)
    // of the first or the second processor
    std::vector<Image> fast(bool second = false) const {
        const auto head = all();
        const uint32_t row0 = second ? 0x30 : 0x20, address = head.word(row0 + 8);
        const auto part = slice(head.word(row0), head.word(row0 + 12));
        // The settings of the start-up code: the list of parts with its end, and the parts. The first processor's end with two
        // words to find them by and may be packed; the header names the place of the other's.
        size_t at = 0;
        if (second) at = size_t(part.word(head.word(0x74) - address - 4)) - address;
        else while (at + 36 <= part.size && (part.word(at + 28) != 0xDEC00621 || part.word(at + 32) != 0x2106C0DE)) at += 4;
        std::vector<Image> images;
        if (at + 36 > part.size) return images;
        const uint32_t list = part.word(at) - address, end = part.word(at + 4) - address, packed = second ? 0 : part.word(at + 20);
        uint32_t from = part.word(at + 8) - address;
        std::vector<uint8_t> data{part.data, part.data + (packed ? packed - address : part.size)};
        if (packed) data = unpackBackwards(std::move(data));
        const Bytes whole{data.data(), data.size()};
        for (uint32_t row = list; row < end; row += 12) {
            const auto image = whole.slice(from, whole.word(row + 4));
            if (!image.data) break;
            images.push_back({whole.word(row), {image.data, image.data + image.size}}), from += uint32_t(image.size);
        }
        return images;
    }
    Image overlay(unsigned number) const {
        const auto table = slice(all().word(0x50), all().word(0x54)).slice(32 * number, 32);
        if (!table.data) throw std::runtime_error("The cartridge file is incomplete.");
        const auto part = file(table.word(24));
        std::vector<uint8_t> data(part.data, part.data + part.size);
        return {table.word(4), table.word(28) >> 24 & 1 ? unpackBackwards(std::move(data)) : std::move(data)};
    }
    Bytes file(unsigned id) const {
        const auto entry = slice(all().word(0x48) + 8 * id, 8);
        return slice(entry.word(0), entry.word(4) - entry.word(0));
    }
    Bytes file(const std::string& path) const {
        const auto names = slice(all().word(0x40), all().word(0x44));
        // The console takes a capital letter for the same as a small one.
        const auto alike = [](char a, uint8_t b) { return std::tolower(uint8_t(a)) == std::tolower(b); };
        unsigned folder = 0;
        for (size_t start = 0;;) {
            const size_t slash = path.find('/', start);
            const auto name = path.substr(start, slash == std::string::npos ? slash : slash - start);
            const auto row = names.slice(8 * folder, 8);
            unsigned id = row.half(4);
            bool found = false;
            for (size_t at = row.word(0); names.contains(at, 1) && names.data[at];) {
                const unsigned length = names.data[at] & 127;
                const bool isFolder = names.data[at] & 128;
                const auto text = names.slice(at + 1, length);
                if (!text.data) break;
                if (name.size() == length && std::equal(name.begin(), name.end(), text.data, alike)) {
                    if (isFolder) folder = names.half(at + 1 + length) & 0xFFF, found = true;
                    else return file(id);
                    break;
                }
                at += 1 + length + 2 * isFolder, id += !isFolder;
            }
            if (!found || slash == std::string::npos) throw std::runtime_error("The cartridge has no file " + path + ".");
            start = slash + 1;
        }
    }

private:
    std::vector<uint8_t> rom;
};

} // namespace app
