#pragma once

#include <algorithm>
#include <cstdint>
#include <deque>
#include <vector>

namespace spectrobes {

// Resident object manager. A handle contains a slot and a generation so
// a destroyed object's handle cannot refer to the next occupant.
template<class Kind>
class ObjectList {
public:
    using Handle = uint32_t;
    static constexpr Handle invalid = 0xffffffff;
    struct Object {
        Kind kind{};
        int priority = 0;
        Handle parent = invalid;
        uint16_t children = 0;
        bool paused = false;
    };

    explicit ObjectList(uint16_t capacity) : slots(capacity) {
        for (unsigned i = 0; i < capacity; ++i) free.push_front(i);
    }

    Object* find(Handle id) {
        const unsigned index = uint16_t(id);
        if (index >= slots.size()) return nullptr;
        auto& slot = slots[index];
        if (!slot.live || slot.removed || slot.generation != (id >> 16)) return nullptr;
        return &slot.object;
    }

    // 0200A60C. The caller supplies the already initialized object.
    Handle insert(Kind kind, int priority = 0, Handle parent = invalid) {
        if (free.empty()) return invalid;
        const auto index = free.front();
        free.pop_front();
        auto& slot = slots[index];
        slot.object = {kind, priority, parent};
        slot.live = true;
        slot.removed = false;
        if (auto* owner = find(parent)) ++owner->children;
        pending.push_back(index);
        return index | (uint32_t(slot.generation) << 16);
    }

    // 0200A8AC, 0200A7AC, 0200A740. Retire last frame's removals,
    // merge pending objects newest first, then update and draw separately.
    template<class Update, class Draw, class Destroy>
    void tick(Update update, Draw draw, Destroy destroy) {
        active.erase(std::remove_if(active.begin(), active.end(), [&](unsigned i) {
            auto& slot = slots[i];
            if (!slot.removed) return false;
            if (auto* owner = find(slot.object.parent)) --owner->children;
            slot.live = false;
            destroy(slot.object);
            ++slot.generation;
            free.push_back(i);
            return true;
        }), active.end());
        while (!pending.empty()) {
            const auto i = pending.back();
            pending.pop_back();
            auto position = std::find_if(active.begin(), active.end(), [&](unsigned j) {
                return slots[j].object.priority < slots[i].object.priority;
            });
            active.insert(position, i);
        }
        for (unsigned i : active) {
            auto& slot = slots[i];
            if (!slot.object.paused) slot.removed = !update(slot.object);
        }
        for (unsigned i : active) {
            auto& slot = slots[i];
            if (!slot.object.paused && !slot.removed) draw(slot.object);
        }
    }

private:
    struct Slot {
        Object object;
        uint16_t generation = 0;
        bool live = false, removed = false;
    };
    std::vector<Slot> slots;
    std::deque<unsigned> free;
    std::vector<unsigned> pending, active;
};

} // namespace spectrobes
