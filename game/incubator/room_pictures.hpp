// What the incubator shows (ASUE, overlay 2, 02098528 to 02099218 and 0209A834 to 0209E7D4): the sprites, the files of
// the models, the signs of feelings, the sounds and the camera. The rules are in room.hpp, chamber.hpp and walker.hpp.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

#include "../core/geometry.hpp"
#include "../save/species.hpp"
#include "../graphics/sprite_list.hpp"

namespace spectrobes::incubator {

struct RoomPictures {
    using Sprite = sprites::Sprite;
    static constexpr uint32_t idle = 0x0206EDF4;
    static constexpr int none = -1;
    static constexpr uint8_t skipped = 1;  // of Sprite::flags: left out for this frame

    // An arrow is there for thirty frames out of forty and moves by one pixel every five frames.
    static constexpr int pulse = 40, seen = 30, pace = 5;

    // 02098528. The arrow over a partner while the pen is on an entry that would do something for it. `foot` and `head`
    // are the partner's place on the screen in pixels.
    struct Choice {
        uint32_t state = 0;
        uint16_t entry = 0;  // 0xFFFE and 0xFFFF stand for none, others have a bit for each side
    };
    static void overPartner(Sprite& s, const Choice& choice, int footX, int headY) {
        s.x = shifted(footX - 8);
        s.y = shifted(headY - 16);
        if (choice.entry >= 0xFFFE || choice.state != 3 || !(choice.entry & (1u << s.bytes48[0]))) {
            s.flags |= skipped;
            s.words[0] = 0;
            return;
        }
        const int time = ++s.words[0];
        if (time >= pulse) {
            s.words[0] = 0;
            s.flags |= skipped;
        } else if (time >= seen) {
            s.flags |= skipped;
        } else {
            s.y = add(s.y, time / pace);
        }
    }

    // 02098AD0 and 02098A10. The face of each side on the upper screen. The calm one goes at once, others stay a moment.
    static constexpr std::array<uint32_t, 2> faces{0x020B3440, 0x020B3470};
    static void startFace(Sprite& s, uint8_t side) {
        s.x = shifted(side ? 192 : 0);
        s.y = 0;
        s.bytes48[0] = 7;
        s.bytes48[1] = side;
        s.words[0] = 0;
    }
    static void face(Sprite& s, uint8_t feeling, uint8_t priority) {
        if (feeling != s.bytes48[0]) {
            s.bytes48[0] = feeling;
            if (feeling == 7 || priority == 1) {
                s.bytes48[0] = 7;
            } else {
                s.script = faces[s.bytes48[1]];
                s.wait = 1;
                s.words[0] = feeling == 5 ? 0 : 32;
            }
        }
        if (!s.words[0] || --s.words[0]) return;
        s.script = idle;
        s.cell = 0;
        s.wait = 0;
    }

    // 02098B70 and 02098B40. A flash over one of the six values. It goes after 25 frames.
    static constexpr std::array<uint32_t, 2> flashes{0x020B3E78, 0x020B3F28};
    static void startFlash(Sprite& s, unsigned value) {
        const unsigned side = value / 3;
        s.x = shifted(side ? 192 : 32);
        s.y = shifted(96 + 24 * int(value % 3));
        s.script = flashes[side];
        s.wait = 1;
        s.bytes48[0] = uint8_t(side);
        s.bytes48[1] = 0;
    }
    static bool flash(Sprite& s) { return ++s.bytes48[1] <= 24; }

    // 02098E68 and 02098C3C. The number by which a value has changed. It bobs for seventy frames. The sprite builds its
    // own picture of three tiles from 020B43B0, where `self` is its address, and takes the change from the list.
    static void startChange(Sprite& s) {
        s.buffer = s.data;
        s.bytes48[0] = 255;
        s.bytes48[1] = uint8_t(s.y >> 16);
    }
    static void change(Sprite& s, int8_t& value, uint32_t self, const std::array<uint16_t, 20>& tiles) {
        if (value) {
            const bool less = value < 0;
            std::array<uint16_t, 10> own;
            std::copy_n(tiles.begin() + (less ? 10 : 0), 10, own.begin());
            own[6] = uint16_t(own[6] + 2 * (value / 10 % 10));
            own[9] = uint16_t(own[9] + 2 * (value % 10));
            s.data = own[0] | uint32_t(own[1]) << 16;
            s.field38 = own[2] | uint32_t(own[3]) << 16;
            s.field3C = own[4] | uint32_t(own[5]) << 16;
            std::copy_n(own.begin() + 6, 4, s.words.begin());
            s.cell = self + 0x34;
            s.bytes48[0] = 0;
            s.field20 = less ? 1 : uint32_t(-1);
            s.y = shifted(s.bytes48[1]);
            value = 0;
            s.flags |= skipped;
            return;
        }
        uint8_t& time = s.bytes48[0];
        if (time == 255 || time >= 70) {
            time = 255;
            s.flags |= skipped;
            return;
        }
        ++time;
        const int direction = int32_t(s.field20), now = time % pulse;
        if (now == 0) s.y = add(s.y, -direction * pace);
        if (now == 0 || now >= seen) s.flags |= skipped;
        else if (now % pace == 0) s.y = add(s.y, direction);
    }

    // 02098FB0, 02098E88 and 02098FD4. The arrow that says where a value is going. It stays for at least 71 frames.
    static constexpr std::array<uint32_t, 2> trends{0x020B3B88, 0x020B3BC8};
    static void startTrend(Sprite& s, int16_t trend) {
        setTrend(s, trend);
        s.words[1] = 255;
    }
    static void trend(Sprite& s, int16_t now) {
        const auto shown = int16_t(s.words[2]);
        if (!(shown > 0 && now > 0) && !(shown < 0 && now < 0) && s.words[1] > 70) {
            if (shown == now) s.flags |= skipped;
            else setTrend(s, now);
            return;
        }
        ++s.words[1];
        const int time = ++s.words[0], direction = s.words[2] ? -1 : 1;
        if (time >= pulse) {
            s.words[0] = 0;
            s.y = add(s.y, -direction * pace);
        } else if (time < seen && time % pace == 0) {
            s.y = add(s.y, direction);
        }
    }

    // 02099218 and 02099098. A sign flies in from its side, slows down and drops. It returns once less often than its
    // number says, which also gives its side and height. False once it is over, when another one starts if `left` > 0.
    static void startSign(Sprite& s, int8_t number) {
        constexpr std::array<uint8_t, 3> heights{96, 120, 144};
        s.x = shifted(number / 3 ? 256 : -64);
        s.y = shifted(heights[unsigned(number % 3)]);
        s.words[0] = uint16_t(number);
        s.bytes48 = {uint8_t(s.x < 0 ? 1 : -1), 0, 0, 0};
    }
    static bool sign(Sprite& s, int8_t& left) {
        constexpr std::array<uint8_t, 12> flightTimes{8, 10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 22};
        constexpr std::array<int8_t, 12> flight{32, 24, 8, 8, 4, 4, 2, 2, 1, 1, 1, 1};
        constexpr std::array<uint8_t, 7> dropTimes{66, 70, 72, 74, 76, 78, 80};
        constexpr std::array<int8_t, 7> drop{-1, -1, -1, -1, -2, -4, 0};
        auto& [direction, time, step, phase] = s.bytes48;
        ++time;
        if (phase == 0) {
            if (time <= flightTimes[step]) return true;
            s.x = add(s.x, flight[step] * int8_t(direction));
            if (++step > 11) step = 0, ++phase;
        } else if (phase == 1) {
            if (time <= dropTimes[step]) return true;
            s.y = add(s.y, drop[step]);
            if (++step > 6) {
                step = 0, ++phase;
                left = int8_t(left - 1);
                return false;
            }
        }
        return true;
    }

    // 0209D274. All sprites at the start, in the order of making
    struct Placed {
        uint32_t look;
        bool lower;
        int16_t x, y;
        int entry;  // the entry of the menu, the value (three for each side), or the side
        bool operator==(const Placed& b) const { return look == b.look && lower == b.lower && x == b.x && y == b.y && entry == b.entry; }
    };
    static constexpr uint32_t changeLook = 0x020B9148, trendLook = 0x020B9130, entryLook = 0x020B90D0, arrowLook = 0x020B90AC,
                              faceLook = 0x020B9114;
    static std::vector<Placed> placed(bool fourth, bool fifth, std::array<bool, 2> present) {
        std::vector<Placed> all;
        for (int i = 0; i < 6; ++i) all.push_back({changeLook, true, int16_t((i < 3 ? 96 : 144) - 8), int16_t(86 + 24 * (i % 3) + 12), i});
        for (int i = 0; i < 6; ++i) all.push_back({trendLook, true, int16_t(i < 3 ? 96 : 144), int16_t(86 + 24 * (i % 3) + 8), i});
        constexpr std::array<std::array<int16_t, 2>, 6> corners{{{192, 192}, {224, 192}, {256, 192}, {256, 128}, {256, 160}, {208, 0}}};
        for (int i = 0; i < 6; ++i)
            if ((i != 3 || fourth) && (i != 4 || fifth)) all.push_back({entryLook, false, corners[unsigned(i)][0], corners[unsigned(i)][1], i + 1});
        for (int side = 0; side < 2; ++side)
            if (present[unsigned(side)]) all.push_back({arrowLook, false, 256, 192, side});
        for (int side = 0; side < 2; ++side)
            if (present[unsigned(side)]) all.push_back({faceLook, true, 256, 192, side});
        return all;
    }

    // The models. The files are in the pack at 020B9194; the values of a model's own file follow after loading.
    struct Model {
        int model, texture;
        std::array<int, 4> clips{none, none, none, none};
    };
    static constexpr Model shadow{271, 255, {none, none, none, none}};
    static constexpr int32_t clipSpeed = 2048, partnerClipSpeed = 0x999;

    // 0209E6D0. The room and its floor, by the light
    static constexpr std::array<Model, 2> room(int light) {
        return {{{257 + 2 * light, 241 + 2 * light, {none, none, none, none}}, {258 + 2 * light, 242 + 2 * light, {none, none, none, none}}}};
    }
    // 0209E7D4. Backgrounds of the lower screen from the language's pack, as (file, slot), and two more for its map
    static constexpr std::array<std::array<int, 2>, 5> backgrounds(int chamber) {
        return {{{0x594, 1}, {0x588, 12}, {0x58F, 0}, {0x582, 5}, {0x5BA + chamber, 15}}};
    }
    static constexpr std::array<std::array<int, 2>, 2> maps{{{0x5C0, 0x06003000}, {0x5BE, 0x06003800}}};

    // 0209DCD8. The seven feelings of walker.hpp as models with up to three clips. The third feeling has none
    static constexpr std::array<Model, 7> feelings{{{265, 249, {226, none, none, none}}, {266, 250, {227, 233, 237, none}}, {none, none, {none, none, none, none}},
        {267, 251, {228, 234, none, none}}, {268, 252, {229, 235, 238, none}}, {269, 253, {230, 236, 239, none}}, {270, 254, {231, 232, 240, none}}}};

    // 0209D6FC. The minerals on the ground by their number from 1 on. The numbers between have no clips of their own and
    // are never laid out.
    static constexpr Model mineral(int number) {
        const int group = number <= 41 ? number - 1 : number <= 60 ? 40 : number - 20;
        const bool first = number < 41, last = number >= 61 && number <= 64;
        return {0x52A + group, 0x4FD + group, {first ? number + 181 : last ? number + 161 : none, first ? number + 0x4CF : last ? number + 0x493 : none, none, none}};
    }
    static constexpr Vector3 mineralPlace(int plate) { return {14336 * plate - 28672, 0x3BC00, 0x40000}; }
    static constexpr Model pen{272, 256, {none, none, none, none}};  // it moves the minerals and needs one of them
    static constexpr Vector3 penPlace(bool anyMineral) { return {0, anyMineral ? 0x3C000 : 0x50000, 0x40000}; }
    static constexpr int32_t mineralSize = 1024, penSize = 4096;
    static constexpr uint16_t tilt = 0x2AAA;
    // 0209AC18. The mineral under the pen
    static constexpr Vector3 dropPlace(int penX) { return {(penX - 128) * 672, 0x3BC00, 0x40000}; }

    // 0209E36C and 0209E174. A partner with up to four parts for its element. `half` and `word` read the cartridge.
    struct Look {
        uint32_t row = 0;  // a row with the files; its bones for the clips are at +24 with 8 bytes for each set
        Model model{none, none, {none, none, none, none}};
        std::array<int16_t, 4> bones{};
    };
    struct Partner {
        Look body;
        std::array<Look, 4> parts;
        int32_t shadowSize = 0;
    };
    template <class Half, class Word>
    static Partner partner(uint16_t species, uint8_t color, unsigned element, unsigned set, Half&& half, Word&& word) {
        const unsigned kind = species & 255, row = speciesTableRow(kind);
        const auto look = [&](uint32_t at) {
            Look l;
            l.row = at;
            l.model.model = int(half(at));
            l.model.texture = int(half(at + 2 + 2 * (color % 3)));
            for (unsigned i = 0; i < 4; ++i) {
                const int clip = int(half(at + 16 + 2 * i));
                l.model.clips[i] = clip ? clip : none;
                l.bones[i] = int16_t(half(at + 24 + 8 * set + 2 * i));
            }
            return l;
        };
        uint32_t body = word(0x020837F4 + 4 * row);
        if (!body) body = word(0x020837F4 + 4 * speciesTableRow(1));
        Partner p;
        p.body = look(body);
        for (unsigned i = 0; i < 4; ++i)
            if (const uint32_t part = word(body + 152 + 16 * element + 4 * i)) p.parts[i] = look(part);
        p.shadowSize = larger(int32_t(word(word(0x020B8E84 + 4 * row) + 64)));
        return p;
    }
    // Everything in the room is a little larger than elsewhere.
    static constexpr int32_t larger(int32_t size) { return size + size * 3 / 10; }

    // 0209BB0C. The sign of a feeling over a partner's head. The chosen partner gets a ring around it, turned to the camera.
    struct FeelingChange {
        int hidden = none, shown = none, sound = none;
        bool restarted = false;  // the clips start again, and those of the ring at half the speed
    };
    static constexpr int happier = 141, sadder = 142, canEvolve = 143;
    static FeelingChange feelingChange(uint8_t before, uint8_t now, uint8_t mood) {
        FeelingChange c;
        if (before == now) return c;
        const auto model = [](uint8_t f) { return f < feelings.size() && feelings[f].model != none ? int(f) : none; };
        c.hidden = model(before);
        c.shown = model(now);
        c.sound = now == 5 ? canEvolve : now > mood && now != 7 ? happier : now < mood ? sadder : none;
        c.restarted = c.shown != none;
        return c;
    }
    struct Body {
        Vector3 place;
        int32_t size, height, depth;  // of the partner's model; its height above the ground and what it stands for
        int16_t bob;                  // of the clip it runs
    };
    static Vector3 signPlace(const Body& b) {
        const auto up = int32_t(uint32_t(b.size) * uint32_t(b.depth + 0x10000 + b.height + b.bob));
        return {b.place.x, b.place.y + up / 4096, b.place.z};
    }
    static Vector3 ringPlace(const Body& b, const Vector3& eye) {
        const Vector3 to = normalizedVector({eye.x - b.place.x, eye.y - b.place.y, eye.z - b.place.z});
        return along(0x30000, to, {b.place.x, b.place.y + b.height + b.depth / 2, b.place.z});
    }
    static constexpr int32_t arrowHeight(const Body& b) {  // for the arrow over a partner
        return int32_t(uint32_t(b.height + b.depth + 0xC000) * uint32_t(b.size)) / 4096;
    }

    // 0209A834. The sounds of a side are asked for as bits. Two of them wait ten frames, and none repeats within thirty.
    struct Voices {
        static constexpr int first = 137, count = 8, late = 4, ringing = 6;
        uint32_t asked = 0;
        std::array<int16_t, count> time{};
        void ask(int sound) {  // 0209AA50
            if (sound >= first && sound < first + count) asked |= 1u << (sound - first);
        }
        template <class Play>
        void update(Play&& play) {
            for (int i = 0; i < count; ++i) {
                const uint32_t bit = 1u << i;
                if (asked & bit && !time[unsigned(i)]) {
                    if (i == late || i == late + 1) time[unsigned(i)] = 10;
                    else play(first + i);
                }
                int16_t& t = time[unsigned(i)];
                if (t > 0) {
                    if (--t == 0) play(first + i), --t;
                } else if (asked & bit && t > -30 && --t == -30 && i != ringing) {
                    t = 0;
                    asked &= ~bit;
                }
            }
        }
        // The long sound of a partner that can evolve ends (0202751C) when no one shows it any more.
        static bool stop(std::array<Voices, 2>& all, std::array<bool, 2> present, std::array<uint8_t, 2> feeling) {
            int quiet = 0, asking = 0;
            for (unsigned side = 0; side < 2; ++side) {
                quiet += !present[side] || feeling[side] != 5;
                asking += present[side] && all[side].asked & 1u << ringing;
            }
            if (quiet != 2 || !asking) return false;
            for (auto& v : all) v.asked &= ~(1u << ringing), v.time[ringing] = 0;
            return true;
        }
    };

    // 0209D1E8 with 0209CF54 and 0209D0F0. The camera comes to a partner and goes back, by three units at most.
    struct View {
        Vector3 eye{0, 0x40000, 0x60000}, at{};
        static constexpr int32_t speed = 0x3000, near = 256;
        void home() {
            const int32_t left = vectorDistance(at, {});
            if (left <= near) {
                *this = View{};
                return;
            }
            approach({0, 0x40000, 0x60000}, left);
            at = {eye.x, eye.y - 0x40000, eye.z - 0x60000};
        }
        // `breadth` is a value of the partner's model file. The larger forms are seen from farther away.
        void to(const Body& b, uint16_t species, int32_t breadth) {
            const int form = species / 100, up = (4 * form + 12) << 12, back = (6 * form + 18) << 12, middle = b.height + b.depth;
            const int32_t left = vectorDistance(at, {b.place.x, b.place.y + middle, b.place.z});
            if (left <= near) return;
            approach({b.place.x, middle + b.place.y + breadth / 2 + up, b.place.z + breadth + back}, left);
            at = {eye.x, eye.y - (up + breadth / 2), eye.z - (breadth + back)};
        }
    private:
        void approach(const Vector3& goal, int32_t left) {
            eye = along(std::min(left, speed), normalizedVector({goal.x - eye.x, goal.y - eye.y, goal.z - eye.z}), eye);
        }
    };

    // 0209AC70. A value takes over what waits for it, `step` at a time. Beyond the limit it starts again.
    struct Pour {
        bool over = false, done = false;
    };
    static Pour pour(uint16_t& value, int16_t& waiting, int step, int limit) {
        Pour p;
        if (waiting > 0) {
            const int part = waiting > step ? step : waiting;
            p.done = waiting <= step;
            value = uint16_t(value + part);
            waiting = int16_t(p.done ? 0 : waiting - step);
            if (value >= limit) value = uint16_t(value % limit), p.over = true;
        } else if (waiting < 0) {
            if (-waiting <= step) {
                value = value >= -waiting ? uint16_t(value + waiting) : uint16_t(0);
                waiting = 0;
                p.done = true;
            } else if (value < step) {
                value = 0, waiting = 0;
                p.done = true;
            } else {
                value = uint16_t(value - step);
                waiting = int16_t(waiting + step);
            }
        }
        return p;
    }

private:
    static constexpr int32_t shifted(int pixels) { return int32_t(uint32_t(pixels) << 16); }
    static constexpr int32_t add(int32_t place, int pixels) { return int32_t(uint32_t(place) + (uint32_t(pixels) << 16)); }
    static Vector3 along(int32_t length, const Vector3& to, const Vector3& from) {  // 02039484
        const auto part = [&](int32_t v) { return int32_t(int64_t(length) * v >> 12); };
        return {from.x + part(to.x), from.y + part(to.y), from.z + part(to.z)};
    }
    static void setTrend(Sprite& s, int16_t trend) {
        if (trend) {
            s.script = trends[trend < 0];
            s.wait = 1;
            s.words[1] = 0;
        } else {
            s.script = idle;
            s.wait = 0;
            s.words[1] = 255;
            if (s.words[0]) {
                s.words[0] = std::min<uint16_t>(s.words[0], 25);
                s.y = add(s.y, -(s.words[0] / pace) * (s.words[2] ? -1 : 1));
            }
        }
        s.words[0] = 0;
        s.words[2] = uint16_t(trend);
    }
};

} // namespace spectrobes::incubator
