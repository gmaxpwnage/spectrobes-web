// The pictures of the puzzle with the ball and the ring (ASUE, overlay 0, 02095AF0 to 020970A0 and 020980A0 to
// 02098EDC). Its rules are in alignment_puzzle.hpp.
//
// The DS can only draw models on one screen. The scene draws for the lower screen in one frame and for the upper one
// in the next, and shows the last picture of the upper screen as twelve sprites meanwhile.
#pragma once

#include <array>
#include <cstdint>
#include <vector>

#include "alignment_puzzle.hpp"

namespace spectrobes {

struct AlignmentPictures {
    using Look = AlignmentPuzzle::Look;
    static constexpr int none = -1;

    // All files are in the pack at 0209E75C. A model has four places for clips, which run at a quarter of the speed.
    struct Model {
        int model, texture;
        std::array<int, 4> clips;
        bool visible() const { return model != none; }
    };
    static constexpr int clipSpeed = 1024, size = 153;
    static constexpr Model nothing{none, none, {none, none, none, none}};
    // 0209AE58, 0209AEA0 and 0209B008, by the look
    static constexpr std::array<Model, 3> machine{{{92, 84, {56, 70, none, 62}}, {93, 85, {57, none, none, 63}}, {94, 86, {58, 71, none, 64}}}};
    static constexpr std::array<Model, 3> base{{{95, 87, {59, 72, none, 65}}, {95, 87, {59, 72, none, 65}}, {97, 89, {61, 74, none, 67}}}};
    static constexpr std::array<Model, 3> opening{{nothing, {96, 88, {60, 73, none, 66}}, nothing}};
    // 0209A8F4 and 0209A8DC. What the pen turns, on the other screen
    static constexpr Model ball{98, 90, {none, none, none, 68}}, ring{99, 91, {none, none, none, 69}};

    struct File {
        int number, slot;  // the slot as in 0201E56C; the files of the text pack are marked
        bool texts;
    };
    static constexpr std::array<File, 10> files{{{76, 5, false}, {81, 15, false}, {82, 16, false}, {83, 17, false}, {75, 7, false}, {80, 17, false}, {1, 12, true}, {77, 1, false}, {79, 0, false}, {78, 0, false}}};
    static constexpr std::array<int, 3> palettes{79, 78, 77};  // backgrounds in the two kinds of frames, sprites

    // 020988CC. The sprites. Those with `other` belong to the frames for the other screen.
    struct Sprite {
        bool other;
        uint32_t look;
        int16_t x, y;
        bool operator==(const Sprite& b) const { return other == b.other && look == b.look && x == b.x && y == b.y; }
    };
    static std::vector<Sprite> sprites(Look look) {
        const unsigned l = unsigned(look);
        const bool open = look == Look::open;
        constexpr uint32_t still[]{0x0209E3F8, 0x0209E404, 0x0209E410, 0x0209E41C, 0x0209E434, 0x0209E440};
        constexpr uint32_t moving[]{0x0209E44C, 0x0209E470, 0x0209E2CC, 0x0209E2FC, 0x0209E320, 0x0209E338};
        const auto& side = open ? moving : still;
        constexpr std::array<std::array<uint32_t, 5>, 3> row{{{0x0209E368, 0x0209E2D8, 0x0209E2E4, 0x0209E2F0, 0x0209E308},
            {0x0209E314, 0x0209E32C, 0x0209E428, 0x0209E344, 0x0209E350}, {0x0209E35C, 0x0209E374, 0x0209E380, 0x0209E38C, 0x0209E308}}};
        std::vector<Sprite> all{{false, 0x0209E3C8, 208, 0}, {false, 0x0209E3EC, 128, 96}};
        for (int i = 0; i < 4; ++i) all.push_back({false, side[i], int16_t(8 + 20 * i), 12});
        all.push_back({false, side[0], 8, 42});
        all.push_back({false, side[1], 28, 42});
        all.push_back({false, side[4], 8, 32});
        all.push_back({false, side[5], 8, 60});
        if (open) all.push_back({false, 0x0209E3D4, 184, 144});
        if (look == Look::solved) all.push_back({false, 0x0209E3E0, 128, 96});
        all.push_back({true, 0x0209E398, 40, 64});
        all.push_back({true, 0x0209E458, 128, 96});
        for (int i = 0; i < 4; ++i) all.push_back({true, row[l][unsigned(i)], int16_t(88 + 20 * i), 120});
        all.push_back({true, row[l][4], 88, 140});
        all.push_back({true, 0x0209E464, 128, 164});
        all.push_back({true, 0x0209E3A4, 24, 132});
        return all;
    }

    // 02096FE8. The last picture of the other screen as sprites of 64 by 64 pixels in the format of the hardware
    static std::array<std::array<uint16_t, 3>, 12> captured() {
        std::array<std::array<uint16_t, 3>, 12> all{};
        for (unsigned i = 0; i < all.size(); ++i) {
            const unsigned x = i % 4, y = i / 4;
            all[i] = {uint16_t(64 * y | 0xC00), uint16_t(64 * x | 0xC000), uint16_t(8 * x + 256 * y + 0xF000)};
        }
        return all;
    }

    // 02098DA4, 02098E00, 02098E58. Up to twenty models take turns: each is only drawn in every other frame.
    template <class Drawn>
    class Turns {
    public:
        static constexpr int places = 20;
        bool add(Drawn* model, bool odd) {
            for (auto& e : entries)
                if (!e.model) {
                    e = {model, odd};
                    return true;
                }
            return false;
        }
        void remove(const Drawn* model) {
            for (auto& e : entries)
                if (e.model == model) {
                    e.model = nullptr;
                    return;
                }
        }
        // Calls back with each model and whether it is drawn in this frame.
        template <class Set>
        void frame(unsigned number, Set&& set) const {
            for (const auto& e : entries)
                if (e.model) set(*e.model, bool(number & 1) == e.odd);
        }
    private:
        struct Entry {
            Drawn* model = nullptr;
            bool odd = false;
        };
        std::array<Entry, places> entries{};
    };

    // 02098210. The lines of the background sway. Each line takes over the shift of the one below it in every frame,
    // and the last one follows a curve of 54 steps, one in three frames.
    struct Wave {
        static constexpr int lines = 192, steps = 54;
        std::array<uint8_t, lines> shift{};  // 0209B270 at the start
        uint8_t last = 0, step = 0, waited = 0;
        void update(const std::array<uint8_t, steps>& curve) {  // 0209AB40
            for (unsigned i = 0; i + 1 < lines; ++i) shift[i] = shift[i + 1];
            shift[lines - 1] = last;
            waited = uint8_t((waited + 1) % 3);
            if (waited) return;
            if (++step == steps) step = last = 0;
            last = uint8_t(last + curve[step]);
            if (last == 255) last = 0;
        }
    };

    // 02096A04. The eye on a sphere around the target, and what is up for it
    struct Orbit {
        Vector3 target;
        int32_t distance;
        uint16_t pitch, yaw, roll;
        struct View {
            Vector3 eye, up;
        };
        View view(const int16_t* sinCos) const {
            const auto sine = [&](uint16_t a) { return int32_t(sinCos[2 * (a >> 4)]); };
            const auto cosine = [&](uint16_t a) { return int32_t(sinCos[2 * (a >> 4) + 1]); };
            const auto cut = [](int32_t a, int32_t b) { return int32_t(uint32_t(a) * uint32_t(b)) >> 12; };
            const auto round = [](int32_t a, int32_t b) { return int32_t((int64_t(a) * b + 2048) >> 12); };
            const int32_t flat = cut(cosine(pitch), distance);
            return {{target.x + cut(flat, sine(yaw)), target.y + cut(sine(pitch), distance), target.z + cut(flat, cosine(yaw))},
                    {round(sine(roll), cosine(yaw)), cosine(roll), -round(sine(roll), sine(yaw))}};
        }
    };
};

} // namespace spectrobes
