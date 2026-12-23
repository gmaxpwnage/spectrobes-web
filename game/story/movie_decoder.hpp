// The decoder of the films (VXDS files, 02001CC8 and the fast code at 01FF8000 to 01FFE893). A picture is made of blocks of 16 x 16
// that split down to 2 x 2: copied from one of the last three pictures, or guessed from the pixels around them, with corrections by
// a 4 x 4 transform. The sound is a voice codec: pulses and the pulses of before, through a filter of eight coefficients.
// The code tables come from the cartridge.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <vector>

namespace spectrobes::movie {

struct Tables {
    std::array<uint8_t, 0xA00> codes{};    // 027E0000: how many zeros, coefficients and runs
    std::array<int32_t, 48> scales{};      // 0206C6D4: six rows of eight
    std::array<uint8_t, 32> corrected{};   // 01FFD160: which parts of a block of 8 x 8 have corrections
    static constexpr uint32_t codesAt = 0x027E0000, scalesAt = 0x0206C6D4, correctedAt = 0x01FFD160;
};

struct Header {
    uint32_t frames, width, height, rate, scale, sampleRate, tracks, largest, soundTables, index, indexed;
    explicit Header(const std::vector<uint8_t>& file) {
        if (file.size() < 48 || std::memcmp(file.data(), "VXDS", 4)) throw std::runtime_error("This is not a film.");
        std::memcpy(this, file.data() + 4, sizeof *this);
        if (width > 256 || height > 256 || width % 16 || height % 16 || tracks > 2 || uint64_t(soundTables) + 0xC34 * tracks > file.size())
            throw std::runtime_error("This film has an unknown size.");
    }
};

// Colors stand in one plane: pairs, half as many rows and columns. Both planes have 256 bytes in a row.
struct Picture {
    static constexpr int stride = 256, margin = 16 * stride;  // around the picture, for what a broken file could reach
    std::vector<uint8_t> luma, colors;
    explicit Picture(int height = 0) : luma(size_t(height * stride + 2 * margin)), colors(size_t(height / 2 * stride + 2 * margin), 128) {}
};

// 01FF816C and 01FF81B0. The register holds at least 16 bits; a longer code loses its last ones, as in the original.
class BitReader {
    const uint8_t *at, *end;
    uint32_t bits = 0;
    int spare = 0;
    uint32_t next() {
        if (end - at < 2) throw std::runtime_error("A picture of the film ends too soon.");
        const uint32_t v = uint32_t(at[0] | at[1] << 8);
        return at += 2, v;
    }
public:
    BitReader(const uint8_t* from, const uint8_t* to) : at(from), end(to) { bits = next() << 16; }
    const uint8_t* position() const { return at - 2; }
    uint32_t peek(int n) const { return n ? bits >> (32 - n) : 0; }
    void skip(int n) {
        bits = n < 32 ? bits << n : 0, spare -= n;
        if (spare >= 0) return;
        spare += 16;
        const int by = 16 - spare;
        const auto v = next();
        bits |= by < 32 ? v << by : 0;
    }
    int zeros() const { return bits ? __builtin_clz(bits) : 32; }
    uint32_t take(int n) { const auto v = peek(n); return skip(n), v; }
    uint32_t number() {
        const int n = zeros();
        if (n > 15) throw std::runtime_error("A picture of the film is damaged.");
        bits <<= n, bits += bits;
        const uint32_t v = peek(n) + (1u << n) - 1;
        return bits <<= n, skipDone(2 * n + 1), v;
    }
    int change() {
        const auto k = int(number()) + 1;
        return (k & 1 ? 1 - k : k) >> 1;
    }
private:
    void skipDone(int n) {
        spare -= n;
        if (spare >= 0) return;
        spare += 16;
        const int by = 16 - spare;
        bits |= next() << by;
    }
};

class PictureDecoder {
    static constexpr int stride = Picture::stride;
    Tables tables;
    int width, height;
    std::array<int32_t, 8> scale{};
    std::vector<uint8_t> lumaCounts, colorCounts;  // of the coefficients, with a border on the left and above
    std::vector<int32_t> moves;
    std::array<uint8_t, 25> guesses{};
    BitReader* in = nullptr;
    const Picture* before[3]{};
    Picture* out = nullptr;
    int moveX = 0, moveY = 0;    // expected in this block of 16 x 16
    int32_t* move = nullptr;

    uint8_t* luma(int x, int y) { return out->luma.data() + Picture::margin + y * stride + x; }
    uint8_t* colors(int x, int y) { return out->colors.data() + Picture::margin + (y >> 1) * stride + (x & ~1); }
    static uint8_t clip(int v) { return uint8_t(std::clamp(v, 0, 255)); }
    static const uint8_t* source(const std::vector<uint8_t>& plane, int at, int rows) {
        const int last = int(plane.size()) - rows * stride - 16;
        return plane.data() + std::clamp(Picture::margin + at, 0, last);
    }

    // 01FF8ED8 and its like: a copy of an earlier picture
    void copy(int x, int y, int w, int h, const Picture& from, int dx, int dy, int light = 0, int first = 0, int second = 0) {
        auto* to = luma(x, y);
        auto* s = source(from.luma, (y + dy) * stride + x + dx, h);
        for (int r = 0; r < h; ++r, to += stride, s += stride)
            if (light) for (int c = 0; c < w; ++c) to[c] = clip(s[c] + 2 * light);
            else std::memcpy(to, s, size_t(w));
        to = colors(x, y);
        s = source(from.colors, ((y >> 1) + (dy >> 1)) * stride + x + (dx & ~1), h / 2);
        for (int r = 0; r < h / 2; ++r, to += stride, s += stride)
            for (int c = 0; c < w; ++c) to[c] = first || second ? clip(s[c] + 2 * (c & 1 ? second : first)) : s[c];
    }
    void follow(int x, int y, int w, int h, int from, bool changed) {
        int dx = moveX, dy = moveY;
        if (changed) dx += in->change(), dy += in->change();
        *move = dx + dy * 256;
        copy(x, y, w, h, *before[from], dx, dy);
    }
    void recolor(int x, int y, int w, int h) {  // 01FF91B4
        const int dx = in->change(), dy = in->change(), light = in->change(), first = in->change(), second = in->change();
        copy(x, y, w, h, *before[0], dx, dy, light, first, second);
    }

    // 01FF933C to 01FFD010: from the corner at the lower right, halfway to the pixels on the left and above, again and again
    static void spread(uint8_t* p, int step, int w, int h, int corner) {
        if (w == 1 && h == 1) return;
        const auto pixel = [&](int c, int r) -> uint8_t& { return p[r * stride + c * step]; };
        const int c = w / 2 - 1, r = h / 2 - 1;
        if (h == 1) {
            const int middle = (pixel(-1, 0) + corner) >> 1;
            pixel(c, 0) = uint8_t(middle);
            spread(p, step, w / 2, 1, middle), spread(&pixel(c + 1, 0), step, w / 2, 1, pixel(w - 1, 0));
            return;
        }
        if (w == 1) {
            const int middle = (pixel(0, -1) + corner) >> 1;
            pixel(0, r) = uint8_t(middle);
            spread(p, step, 1, h / 2, middle), spread(&pixel(0, r + 1), step, 1, h / 2, pixel(0, h - 1));
            return;
        }
        const int below = (pixel(-1, h - 1) + corner) >> 1, beside = (pixel(w - 1, -1) + corner) >> 1;
        const bool even = !((__builtin_ctz(unsigned(w)) ^ __builtin_ctz(unsigned(h))) & 1);
        pixel(c, h - 1) = uint8_t(below), pixel(w - 1, r) = uint8_t(beside);
        pixel(c, r) = uint8_t((even ? below + pixel(c, -1) : beside + pixel(-1, r)) >> 1);
        for (int bottom = 0; bottom < 2; ++bottom)
            for (int right = 0; right < 2; ++right) {
                auto* quarter = &pixel(right * w / 2, bottom * h / 2);
                spread(quarter, step, w / 2, h / 2, quarter[r * stride + c * step]);
            }
    }
    void slope(uint8_t* p, int step, int w, int h, bool changed) {
        int corner = (p[(w - 1) * step - stride] + p[(h - 1) * stride - step] + 1) >> 1;
        if (changed) corner += 2 * in->change();
        p[(h - 1) * stride + (w - 1) * step] = uint8_t(corner);
        spread(p, step, w, h, corner);
    }
    void slopes(int x, int y, int w, int h) {
        slope(luma(x, y), 1, w, h, true), slope(colors(x, y), 2, w / 2, h / 2, true), slope(colors(x, y) + 1, 2, w / 2, h / 2, true);
    }

    // 01FF83C0 and 01FF8568: the average of the pixels around a block
    static int average(const uint8_t* p, int step, int w, int h, bool left, bool above) {
        int row = 0, column = 0;
        for (int i = 0; i < w; ++i) row += p[i * step - stride];
        for (int i = 0; i < h; ++i) column += p[i * stride - step];
        row = (row + w / 2) / w, column = (column + h / 2) / h;
        return left && above ? (row + column + 1) >> 1 : above ? row : left ? column : 128;
    }
    static void fill(uint8_t* p, int step, int w, int h, int v) {
        for (int r = 0; r < h; ++r)
            for (int c = 0; c < w; ++c) p[r * stride + c * step] = uint8_t(v);
    }
    static void across(uint8_t* p, int step, int w, int h) {
        for (int r = 0; r < h; ++r)
            for (int c = 0; c < w; ++c) p[r * stride + c * step] = p[r * stride - step];
    }
    static void down(uint8_t* p, int step, int w, int h) {
        for (int r = 0; r < h; ++r)
            for (int c = 0; c < w; ++c) p[r * stride + c * step] = p[c * step - stride];
    }
    void guessLuma(int x, int y, int w, int h, unsigned way) {  // 01FF81EC
        auto* p = luma(x, y);
        switch (way) {
        case 0: down(p, 1, w, h); break;
        case 1: across(p, 1, w, h); break;
        case 2: fill(p, 1, w, h, average(p, 1, w, h, x, y)); break;
        case 3: slope(p, 1, w, h, false); break;
        default: damaged();
        }
    }
    void guessColors(int x, int y, int w, int h, unsigned way) {  // 01FF81FC
        for (int k = 0; k < 2; ++k) {
            auto* p = colors(x, y) + k;
            switch (way) {
            case 0: fill(p, 2, w / 2, h / 2, average(p, 2, w / 2, h / 2, x, y >> 1)); break;
            case 1: across(p, 2, w / 2, h / 2); break;
            case 2: down(p, 2, w / 2, h / 2); break;
            case 3: slope(p, 2, w / 2, h / 2, false); break;
            default: damaged();
            }
        }
    }
    [[noreturn]] static void damaged() { throw std::runtime_error("A picture of the film is damaged."); }

    // 01FF8268: a way for each block of 4 x 4
    void guessSmall(int x, int y, int w, int h) {
        for (int r = 0; r < h / 4; ++r)
            for (int c = 0; c < w / 4; ++c) {
                auto* own = &guesses[size_t(6 + 5 * r + c)];
                unsigned way = std::min(own[-5], own[-1]);
                if (way == 9) way = 2;
                if (in->take(1) == 0) {
                    const auto other = in->take(3);
                    way = other + (other >= way);
                }
                *own = uint8_t(way);
                guess4(x + 4 * c, y + 4 * r, way);
            }
        guessColors(x, y, w, h, in->number());
    }
    void guess4(int x, int y, unsigned way) {
        auto* p = luma(x, y);
        // The pixels from the lower left over the corner (4) to the upper right
        int e[13];
        for (int i = 0; i < 4; ++i) e[i] = p[(3 - i) * stride - 1];
        for (int i = 4; i < 13; ++i) e[i] = p[i - 5 - stride];
        const auto two = [&](int i) { return uint8_t((e[i] + e[i + 1] + 1) >> 1); };
        const auto three = [&](int i) { return uint8_t((e[i - 1] + 2 * e[i] + e[std::min(i + 1, 12)] + 2) >> 2); };
        const auto each = [&](auto rule) {
            for (int r = 0; r < 4; ++r)
                for (int c = 0; c < 4; ++c) p[r * stride + c] = rule(c, r);
        };
        switch (way) {
        case 0: down(p, 1, 4, 4); break;
        case 1: across(p, 1, 4, 4); break;
        case 2: {
            int sum = 0, shift = 1;
            if (x) sum += e[0] + e[1] + e[2] + e[3] + 2, ++shift;
            if (y) sum += e[5] + e[6] + e[7] + e[8] + 2, ++shift;
            fill(p, 1, 4, 4, x || y ? sum >> shift : 128);
            break;
        }
        case 3: each([&](int c, int r) { return three(6 + c + r); }); break;
        case 4: each([&](int c, int r) { return three(4 + c - r); }); break;
        case 5: each([&](int c, int r) { const int k = 2 * c - r; return k < 0 ? three(k == -1 ? 4 : 5 - r) : k & 1 ? three(4 + c - (r >> 1)) : two(4 + c - (r >> 1)); }); break;
        case 6: each([&](int c, int r) { const int k = 2 * r - c; return k < 0 ? three(k == -1 ? 4 : 3 + c) : k & 1 ? three(4 - r + (c >> 1)) : two(3 - r + (c >> 1)); }); break;
        case 7: each([&](int c, int r) { return r & 1 ? three(6 + c + (r >> 1)) : two(5 + c + (r >> 1)); }); break;
        case 8: each([&](int c, int r) {
            const int k = c + 2 * r;
            return k > 5 ? uint8_t(e[0]) : k == 5 ? uint8_t((e[1] + 3 * e[0] + 2) >> 2) : k & 1 ? three(2 - (k >> 1)) : two(2 - (k >> 1));
        }); break;
        default: damaged();
        }
    }

    // 01FFD180: which parts of the block have corrections
    static constexpr int lumaRow = 65, colorRow = 33;
    void correct(int x, int y, int w, int h) {
        for (int r = 0; r < h; r += 8)
            for (int c = 0; c < w; c += 8) {
                const auto code = in->number();
                if (code >= 32) damaged();
                const unsigned which = tables.corrected[code];
                for (int i = 0; i < 4; ++i) {
                    const int px = x + c + (i & 1) * 4, py = y + r + (i >> 1) * 4;
                    auto& count = lumaCounts[size_t((py / 4 + 1) * lumaRow + px / 4 + 1)];
                    if (which >> i & 1) count = uint8_t(corrections(luma(px, py), 1, (*(&count - 1) + *(&count - lumaRow) + 1) >> 1));
                    else count = 0;
                }
                auto& count = colorCounts[size_t(((y + r) / 8 + 1) * colorRow + (x + c) / 8 + 1)];
                if (which & 16) {
                    const int expected = (*(&count - 1) + *(&count - colorRow) + 1) >> 1;
                    auto* p = colors(x + c, y + r);
                    const int first = corrections(p, 2, expected), second = corrections(p + 1, 2, expected);
                    count = uint8_t((first + second + 1) >> 1);
                } else count = 0;
            }
    }
    void nothing(int x, int y, int w, int h) {  // 01FF946C
        for (int r = 0; r < h; r += 4)
            for (int c = 0; c < w; c += 4) lumaCounts[size_t(((y + r) / 4 + 1) * lumaRow + (x + c) / 4 + 1)] = 0;
        for (int r = 0; r < h; r += 8)
            for (int c = 0; c < w; c += 8) colorCounts[size_t(((y + r) / 8 + 1) * colorRow + (x + c) / 8 + 1)] = 0;
    }

    // 01FFD3B4: sixteen coefficients and their transform. It gives their count.
    uint32_t tableAt(uint32_t place) const {
        uint32_t v;
        std::memcpy(&v, &tables.codes.at(place), 4);
        return v - Tables::codesAt;
    }
    // A table of codes: first the length for each value, from 16 on the value for the next bits
    int coded(uint32_t table, int bits) {
        const int value = tables.codes.at(table + 16 + in->peek(bits));
        in->skip(tables.codes.at(table + unsigned(value)));
        return value;
    }
    int corrections(uint8_t* p, int step, int expected) {
        const auto& codes = tables.codes;
        int count, ones;
        if (expected >= 8) {
            const int v = int(in->take(6));
            ones = v & 3, count = (v >> 2) + 1;
            if (ones > count) return 0;
        } else {
            const unsigned lengths = 0x6Cu + codes[size_t(0x6C + 8 + expected)];
            unsigned node = codes[size_t(0x6C + expected)];
            int v = 0;
            for (int digit = 1; digit <= 4; ++digit) {
                v = int8_t(codes.at(0x148 + 16 * node + (in->peek(4 * digit) & 15)));
                if (v >= 0) break;
                node = unsigned(-v);
            }
            if (v < 0) damaged();
            in->skip(codes.at(lengths + unsigned(v)));
            ones = v & 3, count = v >> 2;
            if (!count) return 0;
        }
        int32_t values[16]{};
        int zeros = 0;
        if (count < 16) zeros = coded(tableAt(uint32_t(16 + 4 * (count - 1))), codes[size_t(count - 1)]);
        int place = count + zeros - 1, size = 0;
        if (place > 15) damaged();
        for (int i = 0; i < count; ++i) {
            values[place--] = i < ones ? (in->take(1) ? -1 : 1) : level(size);
            if (i == count - 1 || !zeros) continue;
            int run;
            if (zeros >= 7) {
                const int n = in->zeros() + 1;
                if (n >= 4) run = n + 3, in->skip(n);
                else run = 7 - int(in->take(3));
            } else run = coded(tableAt(uint32_t(0x4C + 8 + 4 * (zeros - 1))), codes[size_t(0x4C + zeros - 1)]);
            if (run > zeros) damaged();
            zeros -= run, place -= run;
        }
        transform(values, p, step);
        return count;
    }
    int level(int& size) {
        static constexpr int limits[] = {2, 5, 11, 23, 47, 0x8000};
        const int n = in->zeros();
        if (n > 15) damaged();
        in->skip(n + 1);
        const int bits = n == 15 ? 11 : size;
        const int v = int(in->peek(bits)) + (n << size);
        const bool negative = in->peek(bits + 1) & 1;
        if (v > limits[size]) ++size;
        in->skip(bits + 1);
        return negative ? -(v + 1) : v + 1;
    }
    void transform(const int32_t (&v)[16], uint8_t* p, int step) const {
        static constexpr uint8_t order[4][4] = {{0, 3, 2, 9}, {1, 8, 4, 10}, {5, 11, 7, 14}, {6, 13, 12, 15}};
        int32_t m[4][4];
        for (int c = 0; c < 4; ++c) {
            const auto of = [&](int i) { return int16_t(v[order[c][i]]) * int16_t(scale[size_t(c + (i > 1 ? 4 : 0))]); };
            const int a = of(0) + of(1), b = of(0) - of(1), d = (of(2) >> 1) - of(3), e = of(2) + (of(3) >> 1);
            m[0][c] = a + e, m[1][c] = b + d, m[2][c] = b - d, m[3][c] = a - e;
        }
        for (int r = 0; r < 4; ++r, p += stride) {
            const auto* o = m[r];
            const int a = o[0] + o[2], b = o[0] - o[2], d = (o[1] >> 1) - o[3], e = o[1] + (o[3] >> 1);
            const int add[] = {a + e, b + d, b - d, a - e};
            for (int c = 0; c < 4; ++c) p[c * step] = clip(p[c * step] + ((add[c] + 32) >> 6));
        }
    }

    // 01FF97AC and its fifteen copies for other sizes
    void block(int x, int y, int w, int h) {
        const bool whole = w >= 8 && h >= 8;  // Only these can have corrections.
        bool clear = whole, corrected = false;
        switch (const auto way = in->number()) {
        case 8: if (!whole) damaged(); corrected = true; [[fallthrough]];
        case 0:
            if (w == 2) damaged();
            block(x, y, w / 2, h), block(x + w / 2, y, w / 2, h), clear = whole && w == 8;
            break;
        case 13: if (!whole) damaged(); corrected = true; [[fallthrough]];
        case 2:
            if (h == 2) damaged();
            block(x, y, w, h / 2), block(x, y + h / 2, w, h / 2), clear = whole && h == 8;
            break;
        case 1: follow(x, y, w, h, 0, false); break;
        case 9: follow(x, y, w, h, 1, false); break;
        case 14: follow(x, y, w, h, 2, false); break;
        case 4: case 5: case 6: follow(x, y, w, h, int(way) - 4, true); break;
        case 10: corrected = true; [[fallthrough]];
        case 3: recolor(x, y, w, h); break;
        case 23: corrected = true; [[fallthrough]];
        case 7: slopes(x, y, w, h); break;
        case 22: corrected = true; [[fallthrough]];
        case 11:
            if (w > 2 && h > 2) {
                const auto light = in->number(), color = in->number();
                guessLuma(x, y, w, h, light), guessColors(x, y, w, h, color);
            }
            break;
        case 19: corrected = true; [[fallthrough]];
        case 15: if (w > 2 && h > 2) guessSmall(x, y, w, h); break;
        case 12: corrected = true, follow(x, y, w, h, 0, false); break;
        case 20: case 21: corrected = true, follow(x, y, w, h, int(way) - 19, false); break;
        case 16: case 17: case 18: corrected = true, follow(x, y, w, h, int(way) - 16, true); break;
        default: damaged();
        }
        if (corrected && !whole) damaged();
        if (corrected) correct(x, y, w, h);
        else if (clear) nothing(x, y, w, h);
    }
    static int median(int a, int b, int c) { return std::max(std::min(a, b), std::min(std::max(a, b), c)); }

public:
    PictureDecoder(const Tables& t, const Header& h)
        : tables(t), width(int(h.width)), height(int(h.height)), lumaCounts(size_t(lumaRow * (height / 4 + 1) + lumaRow)),
          colorCounts(size_t(colorRow * (height / 8 + 1) + colorRow)), moves(size_t(18 * (height / 16 + 2))) {
        for (size_t i = 0; i < 8; ++i) scale[i] = t.scales[size_t(h.scale % 6 * 8) + i] << h.scale / 6;
        guesses.fill(9);
    }
    // 01FF8000. It gives the place of the sound behind the picture.
    const uint8_t* decode(const uint8_t* from, const uint8_t* end, Picture& to, const Picture& last, const Picture& second, const Picture& third) {
        BitReader bits(from, end);
        in = &bits, out = &to, before[0] = &last, before[1] = &second, before[2] = &third;
        const auto low = [](int32_t v) { return int(int8_t(v)); };
        const auto high = [](int32_t v) { return int((v >> 8) + (int8_t(v) < 0)); };
        for (int y = 0; y < height; y += 16)
            for (int x = 0; x < width; x += 16) {
                move = &moves[size_t((y / 16 + 1) * 18 + x / 16 + 1)];
                *move = 0;
                const auto a = move[-1], b = move[-18], c = move[-17];
                moveX = median(low(a), low(b), low(c)), moveY = median(high(a), high(b), high(c));
                block(x, y, 16, 16);
            }
        return bits.position();
    }
};

// 01FFE708: 128 samples from 10 to 20 bytes
class SoundDecoder {
    static constexpr unsigned block = 128;
    std::array<std::array<int16_t, 8>, 192> book{};  // three books of 64 rows
    std::array<int16_t, 8> gains{};
    std::array<int32_t, 8> firstShape{}, shape{}, filter{}, memory{};
    int32_t firstGain = 0, gain = 0;
    std::array<int32_t, 2 * block> pulses{};         // of the last two blocks

    static int32_t times(int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)); }
    static int32_t sum(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }

public:
    static constexpr unsigned samples = block, tableBytes = 0xC34;
    SoundDecoder() = default;
    explicit SoundDecoder(const uint8_t* tables) {
        std::memcpy(book.data(), tables, 3072), std::memcpy(gains.data(), tables + 3072, 16);
        std::memcpy(firstShape.data(), tables + 3088, 32), std::memcpy(&firstGain, tables + 3120, 4);
    }
    const uint8_t* decode(const uint8_t* at, const uint8_t* end, int16_t (&out)[samples]) {
        const auto next = [&] {
            if (end - at < 2) throw std::runtime_error("The sound of the film ends too soon.");
            return at += 2, unsigned(at[-2] | at[-1] << 8);
        };
        const unsigned head = next(), lag = head >> 9;
        const bool restart = lag == 127;
        if (restart) gain = firstGain, memory = {}, shape = firstShape;
        // 01FFDF68: the pulses of before, softer at both ends
        std::array<int32_t, block> now{};
        if (lag < 126)
            for (unsigned i = 0; i < block; ++i) {
                const auto v = pulses[127 - lag + i];
                const unsigned edge = std::min(i, block - 1 - i) + 1;
                now[i] = edge < 8 ? times(v, int32_t(edge)) >> 4 : v >> 1;
            }
        // 01FFE784: new ones
        const unsigned more = next(), kind = more >> 12 & 3, books[] = {head & 63, 64 + (more >> 6 & 63), 128 + (more & 63)};
        gain = times(gains[head >> 6 & 7], gain) >> 13;
        unsigned place = more >> 14;
        const auto pulse = [&](int amount, unsigned gap) {
            if (place < block) now[place] = sum(now[place], times(gain, amount));
            place += gap;
        };
        if (!kind) {
            unsigned rest = 0;
            for (int i = 0; i < 8; ++i) {
                const unsigned w = next();
                for (int s = 13; s > 0; s -= 3) pulse(int(w >> s & 7) * 2 - 7, 3);
                rest = rest << 1 | (w & 1);
            }
            pulse(int(rest >> 5 & 7) * 2 - 7, 3), pulse(int(rest >> 2 & 7) * 2 - 7, 3);
        } else
            for (unsigned i = 0; i < 6 - kind; ++i) {
                const unsigned w = next();
                for (int s = 14; s >= 0; s -= 2) pulse(int(w >> s & 3) * 2 - 3, kind + 2);
            }
        // 01FFE184: the filter
        for (unsigned row : books)
            for (unsigned i = 0; i < 8; ++i) shape[i] = sum(shape[i], book[row][i]);
        auto a = shape;
        for (unsigned m = 1; m < 8; ++m) {
            const auto old = a;
            for (unsigned i = 0; i < m; ++i) a[i] = sum(a[i], times(old[m - 1 - i], old[m]) >> 15);
        }
        for (auto& v : a) v = -(v >> 1);
        const auto between = [](const auto& p, const auto& q) {
            std::array<int32_t, 8> r{};
            for (unsigned i = 0; i < 8; ++i) r[i] = sum(p[i], q[i]) >> 1;
            return r;
        };
        std::array<std::array<int32_t, 8>, 4> steps;
        if (restart) steps.fill(a);
        else steps[1] = between(a, filter), steps[0] = between(steps[1], filter), steps[2] = between(steps[1], a), steps[3] = a;
        filter = a;
        // 01FFE338
        for (unsigned i = 0; i < block; ++i) {
            auto v = int32_t(uint32_t(now[i]) << 14);
            for (unsigned k = 0; k < 8; ++k) v = sum(v, times(steps[i / 32][k], memory[(i - 1 - k) & 7]));
            v >>= 14;
            memory[i & 7] = v, out[i] = int16_t(std::clamp(v, -0x8000, 0x7FFF));
        }
        std::copy(pulses.begin() + block, pulses.end(), pulses.begin()), std::copy(now.begin(), now.end(), pulses.begin() + block);
        return at;
    }
};

// 0200179C to 02001BE4: the film, picture by picture
class Decoder {
    std::vector<uint8_t> file;
    Header head;
    PictureDecoder pictures;
    std::array<Picture, 4> kept;
    std::vector<SoundDecoder> tracks;
    unsigned current = 0, done = 0;
    size_t at = 48;
public:
    Decoder(std::vector<uint8_t> data, const Tables& tables) : file(std::move(data)), head(file), pictures(tables, head) {
        kept.fill(Picture(int(head.height)));
        for (unsigned i = 0; i < head.tracks; ++i) tracks.emplace_back(file.data() + head.soundTables + i * SoundDecoder::tableBytes);
    }
    const Header& header() const { return head; }
    unsigned frame() const { return done; }
    bool finished() const { return done == head.frames; }
    const uint8_t* luma() const { return kept[current].luma.data() + Picture::margin; }
    const uint8_t* colors() const { return kept[current].colors.data() + Picture::margin; }

    // The next picture. Its sound goes to `sound(track, samples)`, 128 at a time.
    template<class Sound> bool next(Sound&& sound) {
        if (finished()) return false;
        if (file.size() - at < 4) throw std::runtime_error("The film ends too soon.");
        const unsigned size = unsigned(file[at] | file[at + 1] << 8), blocks = unsigned(file[at + 2] | file[at + 3] << 8);
        const auto* from = file.data() + at + 4;
        const auto* end = file.data() + std::min<size_t>(file.size(), at + 2 + size + 2);
        current = (current + 1) % 4;
        from = pictures.decode(from, end, kept[current], kept[(current + 3) % 4], kept[(current + 2) % 4], kept[(current + 1) % 4]);
        for (unsigned i = 0; i < blocks; ++i)
            for (unsigned t = 0; t < tracks.size(); ++t) {
                int16_t samples[SoundDecoder::samples];
                from = tracks[t].decode(from, end, samples);
                sound(t, samples);
            }
        at += 2 + size, ++done;
        return true;
    }

    // 01FFD9E0: 15-bit colors with a pattern of 2 x 2 pixels
    void colors15(uint16_t* out, unsigned stride) const {
        each([&](unsigned x, unsigned y, int light, int red, int green, int blue) {
            const int less = (x ^ y) & 1 ? 4 : 0;
            const auto five = [&](int v) { return unsigned(std::clamp(light - less + v, 0, 255)) >> 3; };
            out[y * stride + x] = uint16_t(0x8000 | five(blue) << 10 | five(green) << 5 | five(red));
        });
    }
    // The same without loss, four bytes for a pixel
    void colors24(uint8_t* out) const {
        each([&](unsigned x, unsigned y, int light, int red, int green, int blue) {
            auto* p = out + (y * head.width + x) * 4;
            for (int v : {red, green, blue}) *p++ = uint8_t(std::clamp(light + v, 0, 255));
            *p = 255;
        });
    }
private:
    template<class Put> void each(Put&& put) const {
        for (unsigned y = 0; y < head.height; ++y)
            for (unsigned x = 0; x < head.width; ++x) {
                const auto* c = colors() + y / 2 * Picture::stride + (x & ~1u);
                const int second = c[1] - 128, first = c[0] - 128;
                put(x, y, luma()[y * Picture::stride + x], 2 * second, -(second + (first >> 1)), 2 * first);
            }
    }
};

} // namespace spectrobes::movie
