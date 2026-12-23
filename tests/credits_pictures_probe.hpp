// The sprites and pictures of the credits (overlay 6).
#pragma once

#include <cassert>
#include <vector>

#include "../game/story/credits_pictures.hpp"

namespace credits_pictures_test {
using namespace spectrobes::credits;
using B = CreditsBackdrop;

struct PictureHost {
    int* out;
    int count = 0;
    void log(int code, int a = 0, int b = 0, int c = 0) {
        if (!out) return;
        out[4 * count] = code, out[4 * count + 1] = a, out[4 * count + 2] = b, out[4 * count + 3] = c, ++count;
    }
    void load(const B::Load& f) { log(1, 8 * f.page + f.slot, f.file, f.byLanguage); }
    void free(int page, B::Slot slot) { log(2, 8 * page + slot); }
    void send(int page, B::Slot slot) { log(3, 8 * page + slot, B::layers[slot]); }
    void blank(B::Slot slot) { log(4, B::layers[slot]); }
    void copyColor(uint16_t color) { log(5, color); }
    void pageColor(uint16_t color) { log(6, color); }
    void firstColor() { log(7); }
    void lastColor() { log(8); }
    void direct(int file, int slot) { log(9, file, slot); }
    void lastTiles(int file, int layer) { log(10, file, layer); }
    void freeLast() { log(11); }
    void black() { log(12); }
    void start(uint32_t task) { log(13, int(task)); }
    void manyColors() { log(14); }
    void showNames(int mode) { log(15, mode); }
};

inline void testCreditsPictures() {
    assert(B::backdrop(0, 24) == 0x739C && B::backdrop(24, 24) == 0 && B::backdrop(12, 24) == 0x39CE);
    // Two seconds after it was loaded, the first picture darkens step by step for 24 times three frames.
    B b;
    PictureHost host{nullptr};
    b.mode = B::load, b.update(0, host);
    assert(b.mode == B::show && b.step == B::begin && b.loaded[0][B::map17] && !b.loaded[1][B::palette]);
    b.mode = B::fade;
    int frames = 0;
    while (b.step == B::begin) b.update(1, host), ++frames;
    assert(frames == 120 && b.alpha == 16);
    while (b.step == B::darken) b.update(1, host), ++frames;
    assert(frames == 192 && b.color == 0 && b.brightness == 0 && !b.loaded[0][B::tiles7]);
    while (b.mode == B::fade) b.update(1, host), ++frames;
    assert(b.mode == B::show && b.scene == 2 && b.step == B::reveal);
    b.mode = B::fade;
    while (b.mode == B::fade) b.update(1, host);
    assert(b.mode == B::loadPages && b.brightness == 16);

    spectrobes::sprites::Sprite label, left, right;
    NameRow row{&label, {&left, &right}, 100, -2, NameRow::moved | NameRow::left, 1};
    row.place();
    assert(label.x == 100 << 16 && right.y == -2 * 65536 && label.flags == skipped && left.flags == skipped && row.flags == NameRow::left);
}
} // namespace credits_pictures_test

#ifdef REFERENCE_TEST
extern "C" int creditsBackdrop(uint32_t view, int* s, int* out) {
    using namespace credits_pictures_test;
    B b;
    for (int i = 0; i < 12; ++i) b.loaded[unsigned(i / 6)][unsigned(i % 6)] = s[0] >> i & 1;
    b.color = uint16_t(s[1]), b.lastTiles = s[2], b.mode = uint8_t(s[3]), b.story = uint8_t(s[4]), b.stories_ = uint8_t(s[5]), b.step = uint32_t(s[6]);
    b.shade = uint8_t(s[7]), b.shades = uint8_t(s[8]), b.timer = s[9], b.scene = uint8_t(s[10]);
    b.blend = uint16_t(s[11]), b.alpha = uint16_t(s[12]), b.brightness = uint16_t(s[13]);
    PictureHost host{out};
    b.update(view, host);
    s[0] = 0;
    for (int i = 0; i < 12; ++i) s[0] |= b.loaded[unsigned(i / 6)][unsigned(i % 6)] << i;
    int k = 1;
    for (int v : {int(b.color), int(b.lastTiles), int(b.mode), int(b.story), int(b.stories_), int(b.step), int(b.shade), int(b.shades), int(b.timer), int(b.scene),
                  int(b.blend), int(b.alpha), int(b.brightness)}) s[k++] = v;
    return host.count;
}
// Rows: x, y, flags, present. Sprites: x, y, flags; three for each of the 12 rows, then five marks, the sign and the ten of the end.
extern "C" int creditsNames(uint32_t view, int mode, int* rows, int* sprites, int has) {
    using namespace credits_pictures_test;
    std::vector<spectrobes::sprites::Sprite> all(52);
    for (std::size_t i = 0; i < all.size(); ++i) all[i].x = sprites[3 * i], all[i].y = sprites[3 * i + 1], all[i].flags = uint8_t(sprites[3 * i + 2]);
    auto* next = all.data();
    NameSprites n;
    const auto row = [&](NameRow& r, int i) {
        r = {next, {next + 1, next + 2}, rows[4 * i], rows[4 * i + 1], uint32_t(rows[4 * i + 2]), uint32_t(rows[4 * i + 3])}, next += 3;
    };
    for (int i = 0; i < 10; ++i) row(n.rows[unsigned(i)], i);
    row(n.title, 10), row(n.second, 11);
    for (auto& s : n.marks) s = next++;
    n.sign = next++, n.hasMarks = has & 1, n.hasSign = has & 2;
    auto* first = next;
    if (has & 4) {
        n.ending.logo = first, n.ending.story = first + 1, n.ending.frame = first + 2;
        for (unsigned i = 0; i < 5; ++i) n.ending.marks[i] = first + 3 + i;
        n.ending.left = first + 8, n.ending.front = first + 9;
    }
    n.mode = uint8_t(mode);
    n.select(view);
    if (mode == 6) n.clear();
    else n.place();
    for (std::size_t i = 0; i < all.size(); ++i) sprites[3 * i] = all[i].x, sprites[3 * i + 1] = all[i].y, sprites[3 * i + 2] = all[i].flags;
    for (int i = 0; i < 12; ++i) {
        const auto& r = i < 10 ? n.rows[unsigned(i)] : i == 10 ? n.title : n.second;
        rows[4 * i + 2] = int(r.flags), rows[4 * i + 3] = int(r.present);
    }
    return n.mode;
}
#endif
