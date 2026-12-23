// What the ring menus of the incubator show (ASUE, overlay 2): the lights (020A428C to 020A4F8C), the custom parts of a
// Spectrobe (020A9488 to 020AAB24) and the four chambers (020ABD54 to 020AD08C), and the scene in which a Spectrobe
// changes (020A7588 to 020A83F8). How the rings turn is in ring_menu.hpp, and what the pen does there in evolution.hpp.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include "../core/geometry.hpp"
#include "../console/screen_host.hpp"
#include "../save/species.hpp"
#include "room_pictures.hpp"

namespace spectrobes::incubator {

struct RingPictures {
    using Model = RoomPictures::Model;
    static constexpr int none = RoomPictures::none;

    struct Shown {
        Vector3 place;
        int32_t size;
    };
    // `place` is where RingMenu has an entry. The one in front moves a little out of the ring.
    // 020A428C. All lights are at the same height.
    static Shown light(const Vector3& place, bool front, int32_t size = 60) {
        return {{place.x, front ? 0x4FF : 0x998, place.z}, scaled(size, 0.68)};
    }
    // 020A9488. A part has a sixth of the size that its Spectrobe has (0206F1DC).
    static Shown part(const Vector3& place, bool front, int32_t size) {
        return {{place.x, place.y + 0x800 - (front ? 0x499 : 0), place.z}, scaled(size, 0.58)};
    }
    // 020ABD54. A chamber, and the lamp over it
    static Shown chamber(const Vector3& place, bool front, int32_t size = 8192) {
        return {{place.x, place.y + 0x5000, place.z - (front ? 0x1266 : 0)}, scaled(size / 3, 0.66)};
    }
    static Shown lamp(const Shown& chamber, int32_t size = 8192) {
        return {{chamber.place.x, chamber.place.y + 0x555, chamber.place.z - 0x555}, scaled(size / 4, 0.88)};
    }

    // 020AC6E4, 020AC680, 020AC5EC and 020AC56C. The clips of the chambers: the new one opens, the last one closes, and
    // all shine together once the player has decided.
    struct Lamps {
        struct Clip {
            bool running = false;
            int32_t frame = 0, speed = 0;
        };
        static constexpr int32_t end = 0x6000, step = 1024;
        std::array<Clip, 4> doors, shine;
        uint8_t now = 0, before = 0;
        bool opens = false, closes = false;     // still to start
        bool opening = false, closing = false;  // until the clip runs, and until it is back at its start
        bool decided = false, waiting = false;

        void choose(uint8_t entry, uint8_t last) {
            now = entry, before = last;
            opens = opening = true;
            closes = closing = entry != last;
        }
        void update() {  // the clips themselves run elsewhere
            if (opening && opens) {
                doors[now].speed = step;
                doors[now].running = true;
                opens = opening = false;
            }
            if (closing) {
                Clip& door = doors[before];
                if (closes) {
                    door = {true, end, -step};
                    closes = false;
                } else if (door.frame <= step) {
                    door.running = closing = false;
                }
            }
            if (waiting && decided) {
                for (auto& s : shine) s.speed = step, s.running = true;
                waiting = decided = false;
            }
        }
    };

    // The files of the models
    static constexpr Model lightModel(int light) { return RoomPictures::room(light)[0]; }  // 020A4DBC: the room itself
    static constexpr Model chamberModel{0x60B, none, {0x602, 0x604, none, none}}, lampModel{0x60E, 0x609, {0x603, 0x607, none, none}};  // 020ACCB4
    static constexpr int32_t firstNumber = 4 << 12;  // the lamps show the frames 4 to 7 of their second clip, a number

    // 020AA7A8 and 020AA57C. The parts of a Spectrobe on the model and on the ring. `row` is 02022EAC.
    struct Part {
        uint32_t row = 0;
        Model model{none, none, {none, none, none, none}};
        int16_t bone = 0;
        bool operator!() const { return !row; }
    };
    template <class Half, class Word>
    static Part partOf(uint32_t row, int element, uint8_t color, bool onRing, Half&& half, Word&& word) {
        Part p;
        p.row = word(row + 152 + 16 * unsigned(element));
        if (!p.row) return p;
        p.model.model = int(half(p.row)), p.model.texture = int(half(p.row + 2 + 2 * color));
        if (onRing) {
            p.model.clips[0] = int(half(p.row + 16));
            p.bone = int16_t(half(p.row + 80));
            return p;
        }
        for (unsigned i = 0; i < 4; ++i)
            if (const int clip = int(half(p.row + 16 + 2 * i))) {  // the first one it has
                p.model.clips[0] = clip;
                p.bone = int16_t(half(p.row + 48 + 2 * i));
                break;
            }
        return p;
    }
    static constexpr Vector3 wearer{0, -0x19B0, -0x2000};  // 020AA6EC
    static constexpr uint16_t turning = 91;                // 020A95A0, in each frame

    // 020AA0D4 with 020AA3DC. Who tries the parts on, and which of the three the player has (save+0x1477 on, by number)
    struct Wearer {
        uint8_t species = 206, color = 2, element = 1;  // for an empty chamber
        std::array<uint16_t, 3> numbers{};
        void find() {
            for (int i = 0; i < 3; ++i) numbers[unsigned(i)] = uint16_t(firstPart(species) + i + 1);
        }
    };

    // Files of the backgrounds from the language's pack, and their slots
    static constexpr std::array<int, 7> slots{0, 4, 15, 16, 17, 1, 12};
    static constexpr std::array<int, 7> lightFiles{0x595, 0x589, 0x5A4, 0x5A5, 0x5A6, 0x593, 0x587};    // 020A4F8C
    static constexpr std::array<int, 7> partFiles{0x595, 0x589, 0x5AD, 0x5AE, 0x5AF, 0x593, 0x587};     // 020AAB24
    static constexpr std::array<int, 7> chamberFiles{0x596, 0x58A, 0x5B0, 0x5B1, 0x5B2, 0x597, 0x58B};  // 020AD08C
    static constexpr std::array<int, 7> changeFiles{0x591, 0x585, none, 0x5A7, 0x5AA, 0x593, 0x587};    // 020A83F8

    // The sprites, all on the upper screen. The values they follow are offsets from work+0x11F00.
    using Placement = screens::Placement;
    static std::vector<Placement> lightSprites() {  // 020A4AF4
        std::vector<Placement> all{at(0x020B992C, 216, 0, 0), at(0x020B9944, 184, 120, 0), at(0x020B9998, 160, 160, 8), at(0x020B9950, 128, 112, 0),
            at(0x020B9938, 128, 112, 0), at(0x020B99CC, 128, 98, 0)};
        for (int i = 0; i < 3; ++i) all.push_back(at(0x020B9980, 4, 109 + 24 * i, uint32_t(i)));
        all.insert(all.end(), {at(0x020B99A4, 24, 110, 10), at(0x020B9974, 24, 134, 10), at(0x020B995C, 24, 158, 10), at(0x020B99C0, 128, 98, 0)});
        return all;
    }
    static std::vector<Placement> chamberSprites() {  // 020ACA94
        std::vector<Placement> all{at(0x020B9C3C, 216, 0, 0), at(0x020B9C54, 152, 160, 0), at(0x020B9C48, 220, 128, 8)};
        for (int i = 0; i < 3; ++i) all.push_back(at(0x020B9C94, 4, 109 + 24 * i, uint32_t(i)));
        all.insert(all.end(), {at(0x020B9C70, 24, 110, 0x14DC), at(0x020B9CA0, 24, 134, 0x14DC), at(0x020B9CAC, 24, 158, 0x14DC)});
        return all;
    }
    static std::vector<Placement> partSprites() {  // 020A9FF8
        return {at(0x020B9B34, 216, 0, 0), at(0x020B9B58, 192, 112, 0), at(0x020B9B4C, 21, 3, 0x1354), at(0x020B9B40, 8, 24, 0x1308)};
    }
    static std::vector<Placement> partWindows(bool any) {  // 020A9EF0
        std::vector<Placement> all{line(0x020B9B64, 64, 0x1324), line(0x020B9B64, 72, 0x133C), line(0x020B9B7C, 80, 0x1354)};
        if (any) all.push_back(line(0x020B9B70, 89, 0x1354));
        return all;
    }

    // 020A7588. The change of a Spectrobe: it grows up, or it takes another color or element from a mineral (save+0x1BF8).
    struct Change {
        enum Kind : uint8_t { grows, color, element };
        struct Form {
            uint8_t species, color, element;
        };
        Kind kind = grows;
        Form before{110, 0, 1}, after{110, 0, 1};  // for an empty chamber

        // 020A7814
        static Change of(Kind kind, std::optional<Form> who, int8_t value) {
            Change c;
            c.kind = kind;
            if (who) c.before = c.after = *who;
            if (kind == grows) c.after.species = uint8_t(c.before.species + 100), c.after.element = 0;
            if (kind == Kind::color) c.after.color = uint8_t(value);
            if (kind == Kind::element) c.after.element = uint8_t(value);
            return c;
        }
        // 020A8214, 020A8100, 020A7FEC. The case that bursts, with one clip at half the speed
        Model shell() const { return {178 + kind, 174 + kind, {170 + kind, none, none, none}}; }
        static constexpr Vector3 shellPlace{0, -0x4000, -0x1000};
        static constexpr int32_t shellSize = 5120, shellSpeed = 2048;
        static constexpr uint16_t shellTilt = 0x578;
        // 020A7DFC. Four sparks, which wait out of sight with a size of 64
        static constexpr Model spark{181, 177, {168, 169, 173, none}};
        static constexpr int sparks = 4, sparkSize = 64;
        // 020A7A5C. Only grown forms have an attack. Its name is at +26 of its row (020233F0).
        static constexpr int attack(const Form& f) { return f.species < 100 ? none : firstPart(f.species) + f.element + 1; }
        // 020A7C10
        std::vector<Placement> sprites() const {
            std::vector<Placement> all;
            if (kind == grows) all = {at(0x020B9A4C, 20, 3, 0x1E30), at(0x020B9A34, 8, 20, 0x1E38)};
            else all = {at(0x020B9A40, 20, 3, 0)};
            all.push_back(at(0x020B9A28, 0, 0, 0));
            all.push_back(at(0x020B9A58, 0, 142, 0));
            return all;
        }
    };

private:
    static Placement at(uint32_t look, int x, int y, uint32_t value) {
        return {Placement::sprite, screens::upper, int16_t(x), int16_t(y), look, 0, value};
    }
    static Placement line(uint32_t look, int y, uint32_t value) { return {Placement::window, 4, 0, int16_t(y), look, 0, value}; }
    static int32_t scaled(int32_t size, double by) { return int32_t(double(size) * by); }
};

} // namespace spectrobes::incubator
