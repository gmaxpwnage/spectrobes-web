#pragma once

#include "planet_text.hpp"

namespace spectrobes::planet {

// 020232B4, 02023270, 0202322C. Text handles below are byte offsets in
// an owned array of halfwords. No emulated address space is required.
struct Labels {
    std::array<PlanetText::Row, 7> rows{};
    std::array<uint32_t, 4> prompts{};
    std::vector<uint16_t> words;
    uint32_t areas = 0, descriptions = 0;
    std::array<uint8_t, 4992> panel{};
    std::array<uint8_t, 384> name{};

    static std::optional<Labels> load(Pack localized) {
        Labels out;
        auto planets = localized.entry(0x7c7), places = localized.entry(0x7c8), text = localized.entry(0x7c9);
        if (planets.size != 7*52 || places.size != 12*28 || text.size % 2) return {};
        auto append = [&](Bytes bytes) {
            auto address = uint32_t(out.words.size()*2);
            for (size_t i = 0; i < bytes.size; i += 2) out.words.push_back(bytes.half(i));
            return address;
        };
        auto valid = [](Bytes bytes) {
            if (bytes.size % 2) return false;
            for (size_t i = 0; i < bytes.size; i += 2)
                if (bytes.half(i) == 0xffff) return true;
            return false;
        };
        auto description = [&](unsigned offset, unsigned length) {
            return !(offset & 1) && valid(text.slice(offset, length));
        };
        append(planets);
        out.areas = append(places);
        out.descriptions = append(text);
        for (unsigned i = 0; i < 7; ++i) {
            auto& row = out.rows[i];
            row.name = 52*i + 22;
            row.offset = planets.half(52*i+44);
            row.length = planets.half(52*i+46);
            if (!valid(planets.slice(row.name, 22)) || !description(row.offset, row.length)) return {};
            for (unsigned j = 0; j < 3; ++j) {
                auto id = planets.data[52*i+48+j];
                if (id >= 12 && id != 255) return {};
                row.places[j] = id == 255 ? -1 : int8_t(id);
            }
        }
        for (unsigned i = 0; i < 12; ++i) {
            if (!valid(places.slice(28*i, 22)) ||
                !description(places.half(28*i+22), places.half(28*i+24))) return {};
        }
        for (unsigned i = 0; i < 4; ++i) {
            auto bytes = localized.entry(1246+i);
            if (!valid(bytes)) return {};
            out.prompts[i] = append(bytes);
        }
        return out;
    }

    // PlanetText has one temporary tile allocation at a time and a persistent
    // name buffer. The display host consumes these synchronously on panel/copy.
    uint8_t* buffer(uint32_t id) { return id == 1 ? name.data() : panel.data(); }

    void bind(PlanetText& text, PlanetText::Host& host, font::Renderer& renderer) {
        text.rows = rows;
        text.nameBuffer = 1;
        host.allocate = [](unsigned) { return 2u; };
        host.release = [](uint32_t) {};
        host.clear = [this](uint32_t id, unsigned n) { std::fill_n(buffer(id), n, uint8_t(0)); };
        host.message = [this](unsigned id) { return prompts.at(id-1246); };
        host.place = [this](uint16_t id) { return areas + 28u*id; };
        host.half = [this](uint32_t address) { return words.at(address/2); };
        host.description = [this](uint16_t offset, uint16_t) { return descriptions + offset; };
        host.bindFont(renderer, [this](uint32_t id) { return buffer(id); },
                      [this](uint32_t address) { return &words.at(address/2); });
    }
};

} // namespace spectrobes::planet
