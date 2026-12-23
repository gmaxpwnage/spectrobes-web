// The pictures of the Mobile's status screen (overlay 6).
#pragma once

#include <cassert>

#include "../game/mobile/mobile_pictures.hpp"

namespace mobile_pictures_test {
using spectrobes::MobilePictures;

inline void testMobilePictures() {
    using P = MobilePictures;
    assert((P::digits(7, 3) == std::vector<uint8_t>{10, 10, 7}) && (P::digits(1234, 3) == std::vector<uint8_t>{9, 9, 9}));
    assert((P::digits(-5, 2) == std::vector<uint8_t>{10, 0}) && (P::digits(105, 4) == std::vector<uint8_t>{10, 1, 0, 5}));
    assert(P::slash(3).x == 172 && P::bar(6).y == 172 && P::portrait(1).x == 136);
    assert(P::page(P::grown, P::partless).lines.size() == 3 && P::page(P::grown, 104).lines.size() == 4);
    const auto h = P::hidden(2, 3, 2, false, true);
    assert(!h.grown && h.ratings && h.child && h.player[0] && h.details);
    std::vector<uint16_t> map(0x400, 0x2001);
    P::fill(map.data(), P::Player{12, 1, 100, 5, 0, 3, 4, true});
    assert(map[0xA8] == 0x23C7 && map[0x128] == 0x23BF && map[0x1A8] == 0x23BF && map[0x3E] == 0x23B7);
}
} // namespace mobile_pictures_test

#ifdef REFERENCE_TEST
extern "C" {
int mobilePanelRun(int kind, const int* v, uint16_t* map, int* out) {
    using P = spectrobes::MobilePictures;
    const auto k = P::Kind(kind);
    int count = 0;
    const auto log = [&](auto... a) { ((out[count++] = int(a)), ...); };
    const auto& f = P::files[kind];
    log(f.tiles, f.colors, f.numbers, f.frame, f.labels, f.backdrop);
    if (k == P::player) {
        P::fill(map, P::Player{v[0], v[1], v[2], uint16_t(v[3]), uint16_t(v[4]), int16_t(v[5]), uint16_t(v[6]), v[7] != 0});
    } else {
        P::fill(map, k, P::Spectrobe{uint16_t(v[0]), uint16_t(v[1]), uint16_t(v[2]), uint16_t(v[3]), uint16_t(v[4]), uint8_t(v[5]),
                                     {uint8_t(v[6]), uint8_t(v[7])}});
    }
    const auto page = P::page(k, uint16_t(v[0]));
    log(17, page.paper, page.paperSize, page.clearColor, page.clear, page.clearSize);
    for (const auto& line : page.lines) log(line.offset, line.text, line.index, line.columns);
    return count;
}
int mobilePart(int species, int flags) { return spectrobes::MobilePictures::partNumber(uint16_t(species), uint8_t(flags)); }
void mobileField(uint16_t* shown, const uint16_t* map, int bytes, int slot) {
    spectrobes::MobilePictures::markField(shown, map, unsigned(bytes), slot);
}
int mobilePlaces(int what, int ready, const int* hp, const int* elements, int* out) {
    using P = spectrobes::MobilePictures;
    int count = 0;
    const auto put = [&](uint32_t screen, const P::Place& p) { for (int v : {int(screen), int(p.look), int(p.x), int(p.y)}) out[count++] = v; };
    if (what == 0) {
        for (const auto& p : P::back) put(P::lower, p);
        if (!ready) for (const auto& p : P::waiting) put(P::lower, p);
        for (int i = 0; i < 8; ++i) put(P::lower, P::slash(i)), put(P::lower, P::bar(i));
        for (int i = 0; i < 8; ++i) put(P::lower, P::portrait(i));
        for (int i = 0; i < 8; ++i) {
            const auto now = P::digits(hp[2 * i], 3), most = P::digits(hp[2 * i + 1], 3);
            for (unsigned j = 0; j < 3; ++j) put(P::lower, P::digit(i, j, now[j])), put(P::lower, P::digit(i, 4 + j, most[j]));
            put(P::lower, P::separator(i));
        }
        for (int i = 0; i < 8; ++i) out[count++] = P::barFrame(uint16_t(hp[2 * i]), uint16_t(hp[2 * i + 1]));
        for (int i = 1; i < 8; ++i) out[count++] = P::portraitPalette(uint16_t(hp[2 * i]), unsigned(elements[i]));
    } else {
        put(P::upper, P::details);
        for (const auto& p : P::playerSprites) put(P::upper, p);
        for (const auto& p : P::childSprites) put(P::upper, p);
        for (const auto& p : P::grownSprites) put(P::upper, p);
    }
    return count;
}
void mobileHidden(int shown, int next, int pictured, int text, int sixth, uint8_t* out) {
    const auto h = spectrobes::MobilePictures::hidden(shown, next, pictured, text != 0, sixth != 0);
    *out++ = h.details;
    for (bool v : h.player) *out++ = v;
    *out++ = h.child, *out++ = h.grown, *out++ = h.ratings, *out++ = h.ratingLayer;
}
void mobileTraits(int kind, int traits, int hp, const int8_t* ratings, int* out) {
    using P = spectrobes::MobilePictures;
    const auto t = P::Traits::of(uint16_t(traits));
    *out++ = P::largePalette(uint16_t(hp), t.element);
    *out++ = int(t.element < 4 ? P::elements[t.element] : P::nothing);
    if (kind == P::child) *out++ = int(P::families[t.family]);
    for (unsigned i = 0; i < 4; ++i) {
        if (kind == P::child) *out++ = int(P::mark(t, i));
        else *out++ = int(P::rating(ratings[i], i).animation), *out++ = P::rating(ratings[i], i).y;
    }
}
int mobileModelRun(const uint8_t* row, int color, int texture, int* out) {
    using M = spectrobes::MobileModels;
    const auto m = M::model([&](unsigned at) { return uint16_t(row[at] | row[at + 1] << 8); }, unsigned(color));
    int count = 0;
    if (!m.file) return 0;
    out[count++] = m.file;
    if (texture >= 0 ? M::armorTextures[unsigned(texture)] : m.texture) out[count++] = texture >= 0 ? M::armorTextures[unsigned(texture)] : m.texture;
    for (int i = 0; i < 4; ++i)
        if (m.clips[unsigned(i)].file)
            for (int v : {int(m.clips[unsigned(i)].file), i, int(m.clips[unsigned(i)].bone)}) out[count++] = v;
    return count;
}
int mobileModelScale(int size) { return spectrobes::MobileModels::scale(size); }
int mobileModelLook(int traits) { return int(spectrobes::MobileModels::look(uint32_t(traits))); }
int mobileGloves(int glove) { return int(spectrobes::MobileModels::gloveRows[unsigned(glove)]); }
int mobileBack(int blinks) { return int(spectrobes::MobilePictures::backAnimations[unsigned(blinks % 2)]); }
}
#endif
