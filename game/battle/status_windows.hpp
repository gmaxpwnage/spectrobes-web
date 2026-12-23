#pragma once

#include "page_sprites.hpp"
#include "../save/species.hpp"
#include "../graphics/sprite_list.hpp"

namespace spectrobes::team_list {

// The small background windows of Seq_TeamSelMB. These use their own
// buffers at +44 and disable the regular window copy by zeroing +34.
struct StatusHost {
    PageGraphics graphics;
    std::function<void(uint32_t, unsigned bytes, uint8_t value)> fill;
    enum class Source { part, species, record };
    // 02020E98 with font 2, one row at (0,0) and 256 by 256 bounds.
    std::function<void(uint32_t buffer, Source source, unsigned index, unsigned columns)> label;
    std::function<uint8_t(unsigned speciesRow, unsigned offset)> speciesByte;
    std::function<void(uint32_t, const std::array<uint16_t, 3>&)> strip;
    std::function<void(uint32_t, const std::array<uint16_t, 7>&)> health;
    std::function<uint32_t(unsigned size, uint32_t tag)> allocatePanel;
    std::function<unsigned(uint32_t buffer)> allocationSize;
    std::function<void(uint32_t buffer, unsigned message, unsigned x, unsigned y)> panelText;
    std::function<void(uint16_t species, uint32_t layer, uint16_t row)> placeIcon;
    std::function<void(uint16_t species, uint32_t target)> replaceIcon;
    // The last two serve only Seq_TeamSel: one tile, and an icon's tiles drawn in RAM first.
    std::function<void(uint32_t buffer, uint16_t tile)> digit;
    std::function<void(uint16_t species, uint32_t buffer, uint32_t target)> loadIcon;
};

enum class Label { part, species, partner, name };

// 020D26BC, 020D28F8, 020D2B18 and 020D2D8C
inline void drawLabel(Label type, uint32_t buffer, unsigned slot, const List& list,
                      const Records& pool, const StatusHost& host) {
    using Source = StatusHost::Source;
    const unsigned index = pages::entryAt(list, slot);
    const auto& r = pool[index];
    const auto id = pages::number(r);
    if (!id) return;
    switch (type) {
    case Label::part:
        host.label(buffer, Source::part, firstPart(id) + ((r[18] & 7) >> 1) + 1, 8);
        break;
    case Label::species:
        host.label(buffer, Source::species, speciesTableRow(id), 8);
        break;
    case Label::partner: {
        const auto at = pages::findStored(list, pool, halfword(r, 30));
        if (at != 0xFFFF) host.label(buffer, Source::record, list.stored[at], 6);
        break;
    }
    case Label::name:
        host.label(buffer, Source::record, index, 6);
        break;
    }
}

inline void statusLabel(sprites::Window& w, Label type, bool initial, const List& list,
                        const Records& pool, const StatusHost& host) {
    constexpr uint32_t tags[] = {0x020E92F8, 0x020E930C, 0x020E931C, 0x020E9330};
    const auto& g = host.graphics;
    auto& column = w.bytes40[0];
    auto& slot = w.bytes40[1];
    auto& buffer = w.field2C;
    const unsigned bytes = type == Label::part || type == Label::species ? 256 : 192;
    const auto draw = [&] {
        drawLabel(type, buffer, slot, list, pool, host);
        if (initial) g.wait();
        g.upload(buffer, w.target, bytes, initial);
    };
    if (initial) {
        column = slot = uint8_t(list.placing);
        w.size = 0;
    } else if (!column) {
        slot = pages::primarySlot(list);
    } else {
        if (list.next) return;
        slot = 1;
        // At full brightness the right column refreshes even on a cache hit.
        if (list.fade == 0x1000000) draw();
    }
    const auto& r = pool[pages::entryAt(list, slot)];
    const auto key = type == Label::species ? pages::number(r) : halfword(r, 28);
    if (initial || key != w.field3C) {
        if (initial) buffer = g.allocate(bytes, tags[unsigned(type)]);
        if (type == Label::partner || (!initial && type == Label::name && !pages::number(r)))
            g.clear(buffer, bytes, !initial);
        if (type != Label::partner) host.fill(buffer, bytes, 0x11);
        if (initial) g.font(2);
        draw();
    }
    w.field3C = key;
}

// 020D0950 blanks leading zeros and clamps to three decimal digits.
constexpr std::array<uint16_t, 13> statusDigits{{0xA002, 0xA003, 0xA004, 0xA005, 0xA006, 0xA007, 0xA008,
                                                0xA009, 0xA00A, 0xA00B, 0xA000, 0xA001, 0xA00C}};
inline std::array<uint16_t, 3> formatStatus(int value) {
    const unsigned n = value <= 0 ? 0u : value >= 999 ? 999u : unsigned(value);
    return {statusDigits[n < 100 ? 12 : n / 100], statusDigits[n < 10 ? 12 : n / 10 % 10], statusDigits[n % 10]};
}

// 020D3024 and 020D35DC cache by serial. The second column also redraws
// when the selected record obscures it or the page switch reaches full brightness.
inline void cachedNumber(sprites::Window& w, bool health, bool initial, const List& list,
                         const Records& pool, const StatusHost& host) {
    auto& column = w.bytes40[0];
    auto& slot = w.bytes40[1];
    const auto& g = host.graphics;
    if (initial) {
        column = slot = uint8_t(list.placing);
        const unsigned size = health ? 14 : 6;
        w.field2C = g.allocate(size, health ? 0x020E93A4 : 0x020E9368);
        g.clear(w.field2C, size, false);
    } else if (!column) slot = pages::primarySlot(list);
    else if (!list.next) slot = 1;
    else if (list.fade != 0x1000000) return;

    const auto draw = [&](bool hidden, bool covered) {
        w.cell = w.field2C;
        const auto& r = pool[pages::entryAt(list, slot)];
        const bool filled = !hidden && !covered && pages::number(r);
        const uint16_t blank = statusDigits[hidden || covered ? 10 : 12];
        if (!health) {
            host.strip(w.cell, filled ? formatStatus(r[17]) : std::array<uint16_t, 3>{blank, blank, blank});
        } else if (covered) {
            host.health(w.cell, {0x9B6F, 0x9F6F, 0x9B6F, 0x9F6F, 0x9B6F, 0x9F6F, 0x9B6F});
        } else {
            const auto a = filled ? formatStatus(int16_t(halfword(r, 2))) : std::array<uint16_t, 3>{blank, blank, blank};
            const auto b = filled ? formatStatus(int16_t(halfword(r, 4))) : std::array<uint16_t, 3>{blank, blank, blank};
            host.health(w.cell, {a[0], a[1], a[2], statusDigits[hidden ? 10 : 11], b[0], b[1], b[2]});
        }
    };
    if (!initial && column) {
        draw(list.next != 0, !list.next && (list.flags & 9));
        if (list.next) return;
    }
    const auto& r = pool[pages::entryAt(list, slot)];
    const auto serial = halfword(r, 28);
    if (initial) {
        w.field3C = health ? halfword(r, 2) : r[17];
        if (health) w.field3E = halfword(r, 4);
    }
    if (initial || serial != (health ? uint16_t(w.field34) : w.field3E)) draw(false, false);
    if (health) w.field34 = serial;
    else w.field3E = serial;
}

// 020D325C / 020D341C and their setups. Attack and defense follow the
// selected slot every frame, without the serial check used by HP.
inline void statusStat(sprites::Window& w, unsigned offset, bool initial, const List& list,
                       const Records& pool, const StatusHost& host) {
    auto& column = w.bytes40[0];
    unsigned slot = 0;
    if (initial) {
        column = uint8_t(list.placing);
        slot = column;
        w.field2C = host.graphics.allocate(6, offset == 12 ? 0x020E937C : 0x020E9390);
        host.graphics.clear(w.field2C, 6, false);
    } else if (!column) slot = pages::primarySlot(list);
    else if (list.flags & 9) { w.cell = 0; return; }
    else slot = 1;
    const auto& r = pool[pages::entryAt(list, slot)];
    w.cell = w.field2C;
    if (!initial && column && list.next) host.strip(w.cell, {0xA000, 0xA000, 0xA000});
    else if (!pages::number(r)) host.strip(w.cell, {0xA00C, 0xA00C, 0xA00C});
    else host.strip(w.cell, formatStatus(int16_t(halfword(r, offset))));
}

// 020D2E80 and 020D2F9C each submit three halfwords. Keep the complete
// strip even for the second template, which requests only two bytes.
inline bool runStatusWindow(uint32_t callback, sprites::Window& w, List& list,
                            const Records& pool, const StatusHost& host) {
    constexpr uint32_t frames[] = {0x020D251C, 0x020D2758, 0x020D2974, 0x020D2BA4};
    constexpr uint32_t setups[] = {0x020D2604, 0x020D2840, 0x020D2A60, 0x020D2CD4};
    for (unsigned i = 0; i < 4; ++i) {
        if (callback == frames[i] || callback == setups[i]) {
            statusLabel(w, Label(i), callback == setups[i], list, pool, host);
            return true;
        }
    }
    if (callback == 0x020D2E20 || callback == 0x020D2F3C) {
        const bool first = callback == 0x020D2E20;
        const unsigned size = first ? 6 : 2;
        w.field2C = host.graphics.allocate(size, first ? 0x020E9340 : 0x020E9354);
        host.graphics.clear(w.field2C, size, false);
        return true;
    }
    switch (callback) {
    case 0x020D594C: case 0x020D5ACC:
        if (!(list.flags & 16)) {
            host.graphics.clear(w.field2C, 6144, true);
            host.graphics.upload(w.field2C, w.target, 6144, false);
            w.wait = 1;
            w.script = callback == 0x020D594C ? 0x020E03C4 : 0x020E03B4;
        }
        return true;
    case 0x020D59A4: case 0x020D5B24: {
        const bool choices = callback == 0x020D5B24;
        w.size = 0;
        w.field2C = host.allocatePanel(6144, choices ? 0x020E9414 : 0x020E9400);
        host.graphics.clear(w.field2C, host.allocationSize(w.field2C), false);
        host.graphics.font(2);
        host.graphics.ink(0, 2);
        if (choices) {
            host.panelText(w.field2C, 0x406, 40, 0);
            host.panelText(w.field2C, 0x407, 52, 14);
            host.panelText(w.field2C, 0x408, 124, 14);
        } else host.panelText(w.field2C, list.flags & 512 ? 0x503 : 0x505, 0, 4);
        host.graphics.upload(w.field2C, w.target, 6144, false);
        list.flags |= 16;
        if (choices) {
            list.flags |= 32;
            list.row = 0;
        }
        return true;
    }
    case 0x020D5CDC: case 0x020D5C90: {
        const bool initial = callback == 0x020D5CDC;
        if (initial) w.field3C = uint16_t(list.placing);
        const auto id = pages::number(pool[pages::entryAt(list, w.field3C)]);
        if (initial) {
            w.size = 0;
            host.placeIcon(id, w.layer, w.row);
        } else if (w.field3E != id) host.replaceIcon(id, w.target);
        w.field3E = id;
        return true;
    }
    case 0x020D3024: case 0x020D313C:
        cachedNumber(w, false, callback == 0x020D313C, list, pool, host); return true;
    case 0x020D35DC: case 0x020D3718:
        cachedNumber(w, true, callback == 0x020D3718, list, pool, host); return true;
    case 0x020D325C: case 0x020D3310:
        statusStat(w, 12, callback == 0x020D3310, list, pool, host); return true;
    case 0x020D341C: case 0x020D34D0:
        statusStat(w, 8, callback == 0x020D34D0, list, pool, host); return true;
    case 0x020D2DEC: case 0x020D2F08: break;
    default: return false;
    }
    w.cell = 0;
    if (list.flags & 9) {
        const auto id = pages::number(pool[list.shown]);
        const unsigned i = id ? host.speciesByte(speciesTableRow(id), callback == 0x020D2DEC ? 69 : 68) : 12;
        host.strip(w.field2C, {statusDigits[12], statusDigits[i < 13 ? i : 12], statusDigits[12]});
        w.cell = w.field2C;
    }
    return true;
}
} // namespace spectrobes::team_list
