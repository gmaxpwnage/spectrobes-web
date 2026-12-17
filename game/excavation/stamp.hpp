#pragma once

#include "brush.hpp"

namespace spectrobes::excavation {

// Offsets are relative to the texture bank. Only the adapter knows where
// that bank is mapped. Texture handles encode a base in eight-byte units.
struct TextureWrite {
    uint32_t offset;
    uint16_t color;
};

// 0209D178 / 0209D1F0. Both append one entry, even for repeated addresses.
constexpr TextureWrite clearPixel(uint32_t handle, unsigned offset) {
    return {8 * (handle & 0xffffu) + offset, 0};
}

constexpr TextureWrite shadePixel(uint32_t handle, unsigned offset, uint16_t source,
                                  uint8_t depth, unsigned mode) {
    return {clearPixel(handle, offset).offset, shade(source, depth, mode)};
}

// The stamp caller reserves one slot. Initialization can use all 224*192.
constexpr unsigned stampLimit = width * height - 1;
enum class Action { skip, contact, clear, shade };
struct Change {
    Action action;
    uint8_t depth;
};

// 02099AAC. Contact takes priority over the queue limit. A newly cleared
// cell only reports contact on a subsequent pass.
constexpr Change evaluate(uint8_t depth, uint8_t floor, unsigned weight,
                          int bias, unsigned queued) {
    if (!weight) return {Action::skip, depth};
    if (depth == floor) return {floor ? Action::contact : Action::skip, depth};
    const int level = bias + int(weight);
    if (queued >= stampLimit || depth <= level) return {Action::skip, depth};
    // ARM compares the full result first, then narrows it to a signed halfword.
    const int narrowed = int16_t(level);
    if (narrowed <= floor) return {Action::clear, floor};
    return {Action::shade, uint8_t(narrowed)};
}

struct Tool {
    const uint8_t* weights;
    unsigned strength;
    unsigned contactValue;
};

struct Surface {
    const uint8_t* mask;
    uint8_t* soil;
    const uint16_t* texture;
    uint32_t handle;
    unsigned mode;
};

struct Uploads {
    TextureWrite* entries; // width * height slots
    unsigned count;
};

// 02099A08. Debris placement is an external effect. Dispatch it at the
// precise cell where the counter rolls over, before scanning the next cell.
template<class Emit>
unsigned stamp(Surface field, Tool tool, int centerX, int centerY, int16_t reference,
               Uploads& queue, uint16_t& counter, Emit emit) {
    unsigned result = 0;
    const int bias = reference - int(tool.strength);
    for (unsigned row = 0; row < brushSize; ++row) {
        const unsigned y = centerY - 7 + row;
        if (y >= height) continue;
        for (unsigned col = 0; col < brushSize; ++col) {
            const unsigned x = centerX - 7 + col;
            if (x >= width) continue;
            auto& depth = field.soil[y * width + x];
            const auto weight = tool.weights[row * brushSize + col];
            const auto change = evaluate(depth, maskAt(field.mask, x, y), weight, bias, queue.count);
            if (change.action == Action::skip) continue;
            if (change.action == Action::contact) {
                result = tool.contactValue;
                continue;
            }
            depth = change.depth;
            const auto offset = textureOffset(x, y);
            if (change.action == Action::clear) {
                queue.entries[queue.count++] = clearPixel(field.handle, offset);
                continue;
            }
            queue.entries[queue.count++] = shadePixel(field.handle, offset,
                field.texture[offset / 2], depth, field.mode);
            if (++counter > 128) {
                counter = 0;
                emit(x, y, depth, int(col) - 7, int(row) - 7);
            }
        }
    }
    return result;
}

} // namespace spectrobes::excavation
