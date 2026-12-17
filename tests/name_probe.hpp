#pragma once

#include "../game/excavation/name_entry.hpp"
#include <cassert>
#include <cstring>
#include <type_traits>

namespace name_test {
using namespace spectrobes::excavation;

#ifdef REFERENCE_TEST
extern "C" int filterTest(const void* name, const uint16_t* entries, unsigned size, uint16_t* output) {
    NameKeyboard::Text text;
    std::memcpy(text.data(), name, sizeof(text));
    for (auto glyph : text) {
        if (glyph == NameKeyboard::end) break;
        if (auto value = spectrobes::NameFilter::normalize(glyph)) *output++ = value;
    }
    *output = NameKeyboard::end;
    return spectrobes::NameFilter{entries, size}.rejects(text);
}

struct EntryProbe {
    int kind, phase, ready, ticks, tap, buttons, reject, recordFlag, category, variant;
    int transition, frame, blend, right, left, result, nextStep, registration, registeredVariant;
    uint16_t saved[12];
};

extern "C" void entryTest(EntryProbe* p) {
    NameEntry entry;
    entry.kind = NameEntry::Kind(p->kind);
    entry.phase = NameEntry::Phase(p->phase);
    entry.ticks = p->ticks;
    entry.fossilId = 518;
    entry.recordFlag = p->recordFlag;
    entry.category = p->category;
    entry.variant = p->variant;
    entry.transition = p->transition;
    entry.frame = p->frame;
    entry.blend = p->blend;
    entry.scrollRight = p->right;
    entry.scrollLeft = p->left;
    entry.saved.fill(0x5555);
    entry.keyboard.limit = 8;
    entry.keyboard.length = 2;
    entry.keyboard.text.fill(0xffff);
    entry.keyboard.text[0] = 33;
    entry.keyboard.text[1] = 34;
    entry.keyboard.submitEnabled = true;
    KeyboardTables tables{};
    tables.grid[0][0][0] = 200;
    const uint16_t list[] = {65, 66, 0xffff, 0xfffe};
    entry.tick(p->ready, {uint16_t(p->buttons), bool(p->tap), 120, 120}, tables,
               {list, p->reject ? 4u : 0u}, [&](auto event) {
        if constexpr (std::is_same_v<decltype(event), NameEntry::Event>) {
            if (event == NameEntry::Event::returnToSelection) p->nextStep = 1;
        }
    });
    p->phase = p->nextStep == 1 ? 5 : int(entry.phase);
    p->ticks = entry.ticks;
    p->transition = entry.transition;
    p->frame = entry.frame;
    p->blend = entry.blend;
    p->right = entry.scrollRight;
    p->left = entry.scrollLeft;
    p->result = entry.wirelessResult;
    p->registration = entry.registrationId;
    p->registeredVariant = entry.registrationVariant;
    std::copy(entry.saved.begin(), entry.saved.end(), p->saved);
}
struct KeyboardProbe {
    int length, limit, page, shift, column, row, x, y, tap, buttons, kind;
    int flashX, flashY, flashTicks, enabled, result, sounds[8];
    uint16_t text[12];
};

extern "C" int keyboardTest(KeyboardProbe* p, const void* data, unsigned size) {
    KeyboardTables tables;
    if (size != sizeof(tables)) return -1;
    std::memcpy(&tables, data, sizeof(tables));
    NameKeyboard k;
    k.length = p->length;
    k.limit = p->limit;
    k.page = p->page;
    k.shift = p->shift;
    k.column = p->column;
    k.row = p->row;
    k.flashX = p->flashX;
    k.flashY = p->flashY;
    k.flashTicks = p->flashTicks;
    k.submitEnabled = p->enabled;
    std::copy_n(p->text, 12, k.text.begin());
    int count = 0;
    const NameKeyboard::Input in{uint16_t(p->buttons), bool(p->tap), uint16_t(p->x), uint16_t(p->y)};
    p->result = int(k.tick(tables, in, p->kind != 0, [&](NameKeyboard::Sound sound) {
        p->sounds[count++] = int(sound);
    }));
    p->length = k.length;
    p->page = k.page;
    p->shift = k.shift;
    p->column = k.column;
    p->row = k.row;
    p->flashX = k.flashX;
    p->flashY = k.flashY;
    p->flashTicks = k.flashTicks;
    p->enabled = k.submitEnabled;
    std::copy(k.text.begin(), k.text.end(), p->text);
    return count;
}
#else
inline void testName() {
    NameKeyboard k;
    k.limit = 3;
    k.append(0);
    assert(!k.submitEnabled);
    k.append(23);
    k.append(45);
    k.append(67);
    assert(k.submitEnabled && k.length == 3 && k.text[2] == 67 && k.text[3] == k.end);
}
#endif
} // namespace name_test
