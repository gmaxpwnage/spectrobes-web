// The flat animated pictures between the models of the field (02018170), in the memory of the console.
#pragma once

#include <memory>
#include <string>

#include "../game/map/billboards.hpp"
#include "model_world.hpp"

namespace app {

class BillboardWorld {
public:
    // The four files of a set, inside an unpacked pack (02017F40, 02017F58, 02017F70 and 02017F9C)
    struct Set {
        uint32_t tiles = 0, colors = 0;
        uint32_t tileBytes = 0, colorBytes = 0;
        std::vector<uint32_t> pictures;
        std::vector<billboards::Sequence> sequences;
        uint16_t largest = 0;  // bytes of a picture that is copied while it shows
        std::optional<uint32_t> texels, palette;  // in the texture memory; the pictures of a set share them
    };
    struct Item : billboards::Billboard {
        const Set* set = nullptr;
    };

    struct Half {
        Memory* memory;
        uint16_t operator()(uint32_t at) const { return memory->half(at); }
    };
    Half half() const { return {&console.memory}; }

    // The original shows each new step for a frame at the place of the one before, so its pictures twitch. With this
    // they do not. The comparisons with the original leave it off.
    inline static bool steady = false;

    BillboardWorld(Console& c, ModelWorld& w) : console(c), world(w) {}

    // `pack` is the place of an unpacked pack, `palette` the entry with the colors.
    Set open(uint32_t pack, unsigned palette = 4) {
        Set set;
        const auto entry = [&](unsigned i) { return std::pair{pack + 32 + console.memory.word(pack + 32 + 8 * i), console.memory.word(pack + 36 + 8 * i)}; };
        const auto [tiles, size] = entry(1);
        const auto [colors, colorSize] = entry(palette);
        set.tiles = tiles + 4, set.tileBytes = size - 4;
        set.colors = colors, set.colorBytes = colorSize;
        set.pictures = billboards::pictureAddresses(entry(2).first, half());
        set.sequences = billboards::readSequences(entry(3).first, half());
        set.largest = console.memory.half(entry(2).first + 6);
        return set;
    }
    // 0201890C
    Item* add(Set& set, bool streamed) {
        auto item = std::make_unique<Item>();
        item->set = &set, item->streamed = streamed, item->sequence = 1;
        if (!set.texels) {
            const auto span = world.texels(streamed ? set.largest : set.tileBytes);
            set.texels = span;
            console.queue.push_back({set.tiles, Memory::textureBase + span, streamed ? set.largest : set.tileBytes});
        }
        item->pixels = *set.texels;
        if (streamed) upload(*item);
        if (!set.palette) {
            set.palette = world.colors(set.colorBytes);
            console.queue.push_back({set.colors, Memory::textureColors + *set.palette, set.colorBytes});
        }
        item->colors = *set.palette;
        list.insert(list.begin(), std::move(item));
        return list.front().get();
    }
    // 02017FF0 and 02017FC0
    void play(Item& item, unsigned sequence, bool restart) {
        if (restart) item.play(sequence);
        else item.sequence = uint16_t(sequence);
        if (item.streamed) upload(item);
    }

    // 02018170
    void draw() {
        world.placeOrigin();
        for (auto& item : list) {
            if (!item->visible) continue;
            const auto& sequence = item->set->sequences.at(item->sequence);
            const unsigned before = item->step;
            if (item->advance(sequence, half()) && item->streamed) upload(*item);
            world.send(0x29, {billboards::polygonAttributes(*item)}), world.send(0x11, {});
            const auto& p = item->position;
            world.send(0x1C, {uint32_t(p[0]), uint32_t(p[1]), uint32_t(p[2])});
            for (int axis = 0; axis < 3; ++axis) {
                const auto r = title::Rotation::axis(world.angles, axis, item->angles[unsigned(axis)]);
                uint32_t values[9];
                for (unsigned i = 0; i < 9; ++i) values[i] = uint32_t(r.rows[i / 3][i % 3]);
                world.send(0x1A, values, 9);
            }
            const auto& s = item->scale;
            world.send(0x1B, {uint32_t(s[0]), uint32_t(s[1]), uint32_t(s[2])});
            const auto pictures = [&](unsigned number) { return item->set->pictures.at(number); };
            for (const auto& r : billboards::draw(*item, sequence, half(), pictures, steady ? item->step : before)) {
                world.send(0x2B, {r.palette}), world.send(0x2A, {r.texture}), world.send(0x40, {1});
                world.send(0x30, {item->diffuse | 0x8000u | uint32_t(item->ambient) << 16});
                for (const auto& corner : r.corners) {
                    world.send(0x22, {uint16_t(corner.s) | uint32_t(uint16_t(corner.t)) << 16});
                    world.send(0x23, {uint16_t(corner.x) | uint32_t(uint16_t(corner.y)) << 16, uint16_t(r.z)});
                }
                world.send(0x41, {});
            }
            world.send(0x12, {1});
        }
    }
    // What the model shows, for the routines that wait for a certain picture
    static std::pair<uint16_t, uint16_t> mark(const Item& item) { return {item.step, item.time}; }

private:
    Console& console;
    ModelWorld& world;
    std::vector<std::unique_ptr<Item>> list;

    // 0201802C
    void upload(const Item& item) {
        const auto& s = item.set->sequences.at(item.sequence);
        const uint32_t step = s.steps + 8 * item.step;
        const uint32_t picture = item.set->pictures.at(console.memory.half(step + 2));
        billboards::uploadPicture(item, picture, half(), [&](uint32_t tile, uint32_t to, uint32_t bytes) {
            console.queue.push_back({item.set->tiles + 32 * tile, Memory::textureBase + to, bytes});
        });
    }
};

} // namespace app
