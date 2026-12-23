#pragma once

#include "../core/geometry.hpp"
#include "../core/resources.hpp"
#include <algorithm>
#include <utility>

namespace spectrobes::map {

struct InteractionActor {
    Vector3 position{};
    uint16_t id = 0, target = 0xffff;
    bool removed = false;
    bool requested = false, pending = false;
    uint16_t facing = 0, clip = 1;
    uint16_t argument = 0; // +0x76, always 0: the game never picks another event
    bool hidden = false;
    Vector3 safe{}, destination{};
    uint16_t heading = 0, remaining = 0, finalFacing = 0;
    int speed = 0, timer = 0;
    bool scripted = false;
    std::optional<int> modelHeight;

    // 020AA648. Keypad directions skip the center.
    static uint16_t animation(unsigned direction, bool moving) {
        if (!direction || direction == 5 || direction > 9) return 2;
        return direction - (direction > 5) + (moving ? 8 : 0);
    }

    // 020AA058. Failed probes discard the last step and force a new
    // direction choice. The clip remains unchanged until the next update.
    template <class Floor>
    void resolve(Floor floor, bool special = false) {
        if (auto depth = floor(position)) {
            position.y += (!special && modelHeight ? *modelHeight >> 2 : 1024) - *depth;
            safe = position;
        } else {
            position = safe;
            facing -= special ? 4 : 8;
            timer = 0;
        }
    }

    // 020AAF50. Special models have twelve poses, no roaming box
    // and a ground check on every moving frame.
    template <class Host, class Floor>
    void wanderSpecial(Host& host, Floor floor) {
        if (!timer) {
            facing = host.random(12);
            timer = facing <= 6 ? 120 + host.random(300) : host.random(60);
        } else
            --timer;
        constexpr uint16_t headings[] = {0, 49140, 16380, 32760};
        if (facing < 8 || facing > 11) {
            speed = 0;
            return;
        }
        speed = 337;
        heading = headings[facing - 8];
        position.x += fixedProduct(speed, host.sine(heading >> 4));
        position.z += fixedProduct(speed, host.cosine(heading >> 4));
        resolve(floor, true);
    }

    // 020A9C8C. The final idle animation starts one tick after arrival.
    template <class Floor>
    void walk(Floor floor) {
        if (!remaining) {
            clip = animation(finalFacing, false);
            scripted = false;
            return;
        }
        auto approach = [&](int& value, int target) {
            value += int((int64_t(target) - value) / remaining);
        };
        approach(position.x, destination.x);
        approach(position.y, destination.y);
        approach(position.z, destination.z);
        --remaining;
        clip = animation(facing, true);
        resolve(floor);
    }

    // 020A9D5C. The timer range depends on the selected pose number.
    // The original checks ground on alternating frames by spawn index.
    template <class Host, class Floor>
    void wander(unsigned index, Vector3 origin, unsigned behavior, Host& host, Floor floor) {
        constexpr uint16_t choices[] = {9, 11, 12, 14, 1, 3, 4, 6};
        if (!timer) {
            facing = choices[host.random(8)];
            timer = facing <= 12 ? 20 + host.random(300) : host.random(60);
        } else
            --timer;
        speed = 337;
        switch (facing) {
        case 9:
            heading = 0;
            break;
        case 11:
            heading = 49140;
            break;
        case 12:
            heading = 16380;
            break;
        case 14:
            heading = 32760;
            break;
        default:
            speed = 0;
            break;
        }
        clip = facing + 1;
        position.x += fixedProduct(speed, host.sine(heading >> 4));
        position.z += fixedProduct(speed, host.cosine(heading >> 4));
        const int radius = 20480 * int(behavior);
        auto bound = [&](int& value, int center) {
            const auto next = std::clamp(value, center - radius, center + radius);
            if (next != value) {
                value = next;
                facing -= 8;
                timer = 0;
            }
        };
        bound(position.x, origin.x);
        bound(position.z, origin.z);
        if (((index ^ host.frame()) & 1) == 0 && speed > 0) resolve(floor);
    }
};

struct RoomActors {
    struct Definition {
        Vector3 position{};
        uint32_t heading = 0, behavior = 0, resource = 0;
        uint16_t id = 0, target = 0xffff;
        std::vector<uint32_t> arguments;
    };
    std::vector<uint32_t> resources;
    std::vector<Definition> definitions;

    // 0209BB58. Records expand to 96 bytes in field memory, but the
    // archive only includes the arguments used by each definition.
    static std::optional<RoomActors> load(Bytes directory) {
        RoomActors room;
        const auto header = fieldEntry(directory, 1);
        if (header.size != 56) return {};
        const auto sections = header.half(42);
        if (!(sections & 1)) return room;
        const auto block = fieldEntry(directory, 2 + !!(sections & 16) + !!(sections & 2));
        const auto models = block.word(0), count = block.word(4);
        if (models > 20 || count > 32 || !block.contains(0, 8 + 4 * models)) return {};
        for (unsigned i = 0; i < models; ++i) room.resources.push_back(block.word(8 + 4 * i));
        size_t offset = 8 + 4 * models;
        for (unsigned i = 0; i < count; ++i) {
            const auto record = block.slice(offset, 32);
            if (!record.data) return {};
            Definition d;
            d.position = {int32_t(record.word(0)), int32_t(record.word(4)), int32_t(record.word(8))};
            d.heading = record.word(12);
            d.behavior = record.word(16);
            d.resource = record.word(20);
            d.id = record.half(24);
            d.target = record.half(26);
            const auto args = record.word(28);
            offset += 32;
            if (args > 16 || !block.contains(offset, 4 * args)) return {};
            for (unsigned j = 0; j < args; ++j) d.arguments.push_back(block.word(offset + 4 * j));
            offset += 4 * args;
            room.definitions.push_back(std::move(d));
        }
        return room;
    }

    // 02098FA0. Only the normal actor takes a resource slot. The
    // other two constructors receive a resource ID directly.
    enum class Kind { normal, special, large };
    struct Spawn {
        Kind kind;
        uint16_t model;
        InteractionActor actor;
    };
    std::optional<Spawn> spawn(unsigned index) const {
        if (index >= definitions.size()) return {};
        const auto& d = definitions[index];
        if (d.resource != UINT32_MAX && d.resource >= resources.size()) return {};
        // A slot of -1 reads the adjacent resource count at FIELD+1004.
        const auto id = d.resource == UINT32_MAX ? resources.size() : resources[d.resource];
        const auto kind = id < 29 || id == 34  ? Kind::normal
                          : uint16_t(id) >= 35 ? Kind::large
                                               : Kind::special;
        InteractionActor actor;
        actor.position = d.position;
        actor.id = d.id;
        actor.target = d.target;
        actor.facing = uint16_t(d.heading);
        if (kind == Kind::normal) actor.clip = actor.animation(actor.facing, false);
        return Spawn{kind, uint16_t(kind == Kind::normal ? d.resource : id), actor};
    }
};

} // namespace spectrobes::map
