#pragma once

#include "transition.hpp"
#include <initializer_list>
#include <optional>
#include <string>

namespace spectrobes::map {

// 020957E0 and 02095914. Each area table contains eight-byte file
// descriptors. The low three bits of the location select no new file.
inline std::optional<std::string> archiveName(uint16_t flags, Save& save) {
    constexpr uint8_t counts[8][4] = {{2},          {2, 4, 1}, {1, 1, 3, 2}, {1, 2, 2, 1},
                                      {6, 2, 2, 2}, {2, 2, 2}, {3, 2, 1},    {2, 4, 3, 2}};
    const bool restoring = (flags >> 12) == 8;
    if (restoring) flags = save.display;
    const unsigned planet = flags >> 12, area = (flags >> 8) & 15;
    const unsigned room = (flags & 255) >> 3;
    if (planet >= 8 || !area || area > 4 || room >= counts[planet][area - 1]) return {};
    if (restoring) {
        save.location.flags = flags;
        save.status = 88;
    }
    // The adjacent descriptor at 020C86A0 points into planet 4.
    if ((flags & 0xfff8) == 0x7310) return std::string("Apl_Kan/P4A2a.bin");
    std::string path = "Apl_Kan/P0A1a.bin";
    path[9] = char('0' + planet);
    path[11] = char('0' + area);
    path[12] = char('a' + room);
    return path;
}

struct RoomSelection {
    unsigned entry = 4;
    uint8_t cue = 0; // 020D8DE0
};

// 0209B9DC, handlers 0209C93C..0209DD8C. Later progress checks
// override earlier ones, even when they restore the default entry.
template <class Flag>
RoomSelection selectRoom(uint16_t flags, const Save& save, Flag flag) {
    if ((flags >> 12) == 8) flags = save.display;
    struct Rule {
        unsigned id, entry;
    };
    auto select = [&](uint8_t cue, std::initializer_list<Rule> rules) {
        RoomSelection result{4, cue};
        for (auto rule : rules)
            if (flag(rule.id)) result.entry = rule.entry;
        return result;
    };
    const auto id = flags & 0xfff8;
    switch (id) {
    case 0x0100:
        return select(6, {{153, 5}, {157, 6}, {167, 7}, {170, 5}, {181, 7}, {182, 5}, {187, 7},
                          {188, 5}, {191, 6}, {194, 5}, {196, 7}, {197, 5}, {207, 7}, {208, 5},
                          {224, 6}, {226, 7}, {228, 8}, {229, 9}, {230, 8}, {621, 9}, {240, 8}});
    case 0x0108: {
        auto result = select(6, {{157, 5}, {158, 6}, {159, 7}, {165, 8}});
        const unsigned mask = bool(flag(332)) + 2 * bool(flag(330)) + 4 * bool(flag(331));
        constexpr unsigned entries[] = {9, 10, 11, 12, 13, 15, 14, 16};
        if (mask || flag(170)) result.entry = entries[mask] + (flag(191) && !flag(194) ? 8 : 0);
        if ((flag(238) && !flag(239)) || flag(611)) result.entry = 8;
        return result;
    }
    case 0x1100:
    case 0x1108:
    case 0x7310:
    case 0x1200:
    case 0x1208:
    case 0x1210:
    case 0x1218: {
        RoomSelection result;
        if (id == 0x1218)
            result = select(8, {{169, 5}, {187, 6}, {191, 7}, {193, 8}, {195, 5}});
        else if (id == 0x1200)
            result = select(8, {{170, 5}, {187, 6}, {191, 5}});
        else if (id == 0x1208 || id == 0x1210)
            result = select(8, {{187, 5}, {191, 4}});
        else
            result = select(7, {{187, 5}, {191, 6}, {228, 7}});
        const unsigned alternate = (id == 0x1200 || id == 0x1218) ? 6 : 5;
        if (result.entry == alternate) result.cue = 30;
        return result;
    }
    case 0x1300:
        return select(7, {{210, 5}});
    case 0x2100:
        return select(0, {{156, 5}});
    case 0x2200:
        return select(10, {{214, 5}, {228, 6}});
    case 0x2300:
        return select(10, {{214, 5}, {215, 6}});
    case 0x2308:
    case 0x2310:
    case 0x2400:
        return select(11, {{622, 5}});
    case 0x2408:
        return select(11, {{607, 5}, {615, 6}, {622, 7}});
    case 0x3100:
        return select(12, {{177, 5}, {228, 6}, {622, 7}});
    case 0x3200:
        return select(12, {{622, 5}});
    case 0x3208:
        return select(12, {{604, 5}, {177, 6}, {622, 7}});
    case 0x3300:
        return select(13, {{228, 5}, {622, 6}});
    case 0x3308:
        return select(13, {{622, 5}});
    case 0x3400:
        return select(13, {{616, 5}, {246, 6}});
    case 0x4100:
    case 0x4108:
    case 0x4120:
        return select(15, {{210, 5}, {615, 6}, {228, 7}, {622, 8}});
    case 0x4110:
        return select(15, {{210, 5}, {615, 6}});
    case 0x4118:
    case 0x4128:
        return select(15, {{210, 5}, {615, 6}, {228, 7}});
    case 0x4200:
        return select(14, {{206, 5}, {212, 4}});
    case 0x4208:
        return select(14, {{183, 5}, {228, 6}});
    case 0x4300:
    case 0x4308:
        return select(17, {{210, 5}, {615, 6}});
    case 0x4400:
        return {4, 17};
    case 0x4408:
        return select(17, {{221, 8}, {608, 4}, {223, 5}, {225, 6}, {226, 8}, {542, 7}, {228, 9}});
    case 0x5100:
    case 0x5200:
    case 0x5300:
        return select(18, {{228, 5}});
    case 0x5108:
        return select(18, {{209, 5}, {228, 6}});
    case 0x5208:
    case 0x5308:
        return select(18, {{606, 5}, {206, 6}, {228, 7}, {622, 8}});
    case 0x6100:
        return select(19, {{228, 5}, {622, 6}});
    case 0x6108:
    case 0x6110:
        return select(19, {{622, 5}});
    case 0x6200:
    case 0x6208:
    case 0x6300:
        return {4, 19};
    case 0x7100:
        return select(20, {{247, 5}, {622, 6}});
    case 0x7108:
    case 0x7200:
    case 0x7208:
    case 0x7210:
    case 0x7300:
    case 0x7308:
        return select(20, {{247, 5}});
    case 0x7218:
        return {4, 20};
    case 0x7400:
        return select(20, {{609, 5}});
    case 0x7408:
        return select(20, {{611, 5}});
    default:
        return {};
    }
}

} // namespace spectrobes::map
