// The box of the dialogue in the field (overlay 1): its frame, whose colors move, the tail that points at
// the speaker, and the plate with the name. What the box says and when it opens is in commands.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>

namespace spectrobes::map {

// The colors of the frame, at +0xBF8 of the dialogue. A cell stands for the tiles at one place of the box,
// and only the outer ones are ever seen next to each other.
struct BoxFrame {
    enum Style : uint16_t { wave, fastPulse, slowPulse, still };
    static constexpr int maximumRows = 8, maximumColumns = 24, tail = 5;  // the wave fades over five cells

    uint8_t tick = 0;                 // +0, how far the wave has come
    uint8_t columns = 0, rows = 0;    // +1
    uint8_t outline = 0;              // +3, the number of outer cells
    uint8_t period = 4, left = 4;     // +4, frames for a step
    uint8_t gap = 0;                  // +6, the dark cells between the two waves
    uint8_t phase = 0;                // +8
    std::array<std::array<uint8_t, maximumColumns>, maximumRows> cells{};  // +10, every other byte
    std::array<uint8_t, 3> palettes{};  // +393, for the three palettes of the box
    uint8_t style = wave;             // +396

    int half() const { return columns + rows - 2; }

    // A box can be two columns wider than there is room for. Then a row ends in the next one, and the last in the
    // palettes and the style, so that a pulse of ten steps goes on as one of seven.
    uint8_t& cell(int row, int column) {
        const auto at = unsigned(row * maximumColumns + column);
        constexpr auto end = unsigned(maximumRows * maximumColumns);
        return at < end ? cells[at / maximumColumns][at % maximumColumns] : at == end ? palettes[1] : style;
    }
    uint8_t cell(int row, int column) const { return const_cast<BoxFrame*>(this)->cell(row, column); }

    // 020C787C. `inner` is the table of the wave's palettes at 020CE674, three for each of nine phases.
    template <class Inner>
    void open(int width, int height, Style look, Inner&& inner) {
        *this = {};
        columns = uint8_t(width), rows = uint8_t(height), style = look;
        outline = uint8_t(2 * half());
        step(inner);
    }

    // 020C77C4 and 020C77FC
    template <class Inner>
    void update(Inner&& inner) {
        if (--left) return;
        left = period;
        tick = uint8_t(uint8_t(tick + 1) % half());
        step(inner);
    }

private:
    void fill(uint8_t color) {
        for (int y = 0; y < rows; ++y)
            for (int x = 0; x < columns; ++x) cell(y, x) = color;
    }

    template <class Inner>
    void step(Inner&& inner) {
        switch (style) {
        case wave: run(inner); break;
        // 020C7A70, 020C79B0 and 020C7924: the whole frame has one color.
        case fastPulse: palettes.fill(phase), fill(1), phase = uint8_t((phase + 1) % 7); break;
        case slowPulse: palettes.fill(phase), fill(1), phase = uint8_t((phase + 1) % 10); break;
        default: palettes.fill(phase), fill(0), phase = 0; break;
        }
    }

    // 020C7B34. Two waves run around the frame, half of the way apart: down on the left, then to the
    // right, up and back.
    template <class Inner>
    void run(Inner&& inner) {
        ++phase;
        if (phase == 9) fill(0), left = 1;  // a short dark step, which the wave draws over at once
        else if (phase == 10) phase = 0;
        const int along = tick % half();
        int color = along > tail ? 1 : tail - along, dark = along > tail ? along - tail : 0;
        gap = uint8_t(half() - tail);
        const auto next = [&](int x, int y) {
            auto& here = cell(y, x);
            if (dark > 0) return here = 0, void(--dark);
            here = uint8_t(color);
            if (++color > tail) dark = gap, color = 1;
        };
        for (int y = 0; y < rows; ++y) next(0, y);
        for (int x = 1; x < columns; ++x) next(x, rows - 1);
        for (int y = rows - 2; y >= 0; --y) next(columns - 1, y);
        for (int x = columns - 2; x > 0; --x) next(x, 0);
        for (unsigned i = 0; i < 3; ++i) palettes[i] = inner(3 * (phase % 9) + i);
    }
};

struct DialogueBox {
    static constexpr int lines[] = {4, 6, 8};             // 020CCFFC, for the three sizes
    static constexpr uint16_t firstTiles[] = {98, 56, 0};  // 020CC430
    // 020CDAD8: the tail above the right and the left speaker.
    static constexpr uint16_t tails[2][2][2] = {{{129, 130}, {136, 137}}, {{127, 128}, {134, 135}}};
    using Map = std::array<uint16_t, 32 * 32>;  // rows of 32 tiles, sent to the screen in parts

    int size = 1;                // +0xDB8
    int side = 0;                // +0xDAC: 0 the speaker is on the left, 1 on the right
    int kind = 0;                // +0xDB0: 3 has no tail
    bool centered = false;       // +0xDB4
    int width = 0;               // +0xDC4, in tiles
    int x = 0, y = 0;            // +0xDC8

    int rows() const { return lines[size - 1]; }

    // 020C81BC and 020C82A4. `palette` finds a cell's color in the table that 020D5730 names.
    template <class Palette>
    void draw(const BoxFrame& frame, Map& map, Palette&& palette) const {
        const auto color = [&](int row, int cell) {
            return uint16_t((palette(frame.cell(row, cell)) + 11) << 12);
        };
        const auto at = [&](int row, int column) -> uint16_t& { return map[unsigned(32 * row + column + x)]; };
        for (int row = 0; row < rows(); ++row)
            for (int i = 0; i < width; ++i) {
                // Three tiles at each end, and one that fills the middle.
                const int right = i - (width - 3);
                const int part = i < 3 ? i : right < 0 ? 3 : 4 + right;
                const int cell = i < 3 ? 0 : right < 0 ? i - 2 : width - 5;
                at(row, i) = uint16_t((firstTiles[size - 1] + 1 + 7 * row + part) | color(row, cell));
            }
        if (kind == 3) return;
        const bool left = centered || !side;
        const int start = (centered ? width / 2 - 4 : side ? width - 7 : 0) + 3;
        for (int row = 0; row < 2; ++row)
            for (int i = 0; i < 2; ++i)
                at(rows() + row, start + i) = uint16_t(tails[left][row][i] | color(rows() - 1, start + i - 2));
    }
};

// 020C6490: the plate with the name on four rows, 16 tiles for each side. A name takes as many tiles as
// 020C6F00 finds, and without one the rows are cleared.
inline void drawNamePlate(std::array<uint16_t, 4 * 32>& map, int columns, bool right) {
    const bool named = columns > 0;
    const int width = named ? columns : 32, first = named ? (16 - width) / 2 + (right ? 16 : 0) : 0;
    for (int row = 0; row < 4; ++row)
        for (int i = 0; i < width; ++i) {
            const int end = i - (width - 3), part = i < 3 ? i : end < 0 ? 3 : 4 + end;
            map[unsigned(32 * row + first + i)] = uint16_t((named ? 141 + 7 * row + part : 0) | 0xA000);
        }
}

// Rows of a map that goes around after 32: 020C8104 clears a part of it in one or two transfers.
template <class Send>
void sendRows(int first, int rows, Send&& send) {
    const int before = std::min(rows, 32 - first);
    send(first, 0, before);
    if (rows > before) send(0, before, rows - before);
}

} // namespace spectrobes::map
