// What the title shows of the saved game (overlay 6).
#pragma once

#include <cassert>

#include "../game/title/save_summary.hpp"

namespace save_summary_test {
using spectrobes::title::SaveSummary;

inline void testSaveSummary() {
    assert(SaveSummary::time(3600 * 12 + 60 * 5 + 59) == std::u16string({0, 17, 18, 26, 16, 21}));
    assert(SaveSummary::time(0)[2] == 16 && SaveSummary::time(UINT32_MAX)[0] == 25);
    const auto s = SaveSummary::spot(0x4108);
    assert(s.planet == 3 && s.part == 2 && SaveSummary::picture(s).map == 0x66A);
}
} // namespace save_summary_test

#ifdef REFERENCE_TEST
extern "C" void saveSummaryRun(int room, uint32_t seconds, const int* widths, int* out) {
    using spectrobes::title::SaveSummary;
    const auto s = SaveSummary::spot(uint16_t(room));
    const auto& p = SaveSummary::picture(s);
    for (int v : {int(SaveSummary::namesOf(s.planet)), int(s.part), int(p.map), int(p.label), int(p.x), int(p.y)}) *out++ = v;
    for (char16_t c : SaveSummary::time(seconds)) *out++ = c;
    for (unsigned i = 0; i < 4; ++i)
        *out++ = int(SaveSummary::lines[i].offset), *out++ = SaveSummary::start(SaveSummary::lines[i], widths[i]);
}
#endif
