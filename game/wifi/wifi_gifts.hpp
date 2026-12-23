#pragma once

#include <functional>

#include "../save/collection.hpp"
#include "wifi_progress.hpp"

// What the Wi-Fi scene (overlay 11) does with a file from the server's list that is a gift: a Spectrobe, a custom part
// or an item. The scripts 020F4FCC, 020F502C and 020F50A4 read it, show it on both screens and put it into the save.
namespace spectrobes {

struct WifiGift {
    static constexpr unsigned languages = 6, nameLength = 6;
    // The names in the file are not in the order of save+0x1C60 (020ED5EC).
    static constexpr std::array<uint8_t, languages> nameOrder{0, 1, 4, 5, 3, 2};

    uint8_t first = 0;                          // Not used: scene+0x76C0, +0x7772 or +0x77FC
    uint8_t number = 0;                         // The Spectrobe (+0x76C1), the part (+0x7773) or the item (+0x77FD)
    // A Spectrobe's, from scene+0x76C2 on
    uint8_t part = 0, color = 0, level = 0;
    uint16_t hp = 0, attack = 0, defense = 0;
    std::array<std::array<uint16_t, nameLength + 1>, languages> names{};  // +0x76CC, ended by FFFF

    // 0209A244 and 0209A678 start with this.
    static WifiGift simple(const uint8_t* file) {
        WifiGift g;
        g.first = file[0], g.number = file[1];
        return g;
    }
    // 0209B834. The numbers have the high byte first.
    static WifiGift spectrobe(const uint8_t* file) {
        const auto half = [&](unsigned at) { return uint16_t(file[at] << 8 | file[at + 1]); };
        WifiGift g = simple(file);
        g.part = file[2], g.color = file[3], g.level = file[4];
        g.hp = half(5), g.attack = half(7), g.defense = half(9);
        unsigned at = 11;
        for (uint8_t language : nameOrder) {
            for (unsigned i = 0; i < nameLength; ++i, at += 2) g.names[language][i] = half(at);
            g.names[language][nameLength] = 0xFFFF;
        }
        return g;
    }
    // 0209B74C. The record gets 32 bytes from the name on, so also the names of the languages after it. With the last
    // two languages the original copies what lies behind them; here those characters are the terminator.
    SpectrobeRecord record(unsigned language) const {
        SpectrobeRecord r;
        r.species = number;
        r.hp = r.maxHp = hp, r.attack = attack, r.defense = defense;
        r.color = color, r.level = level;
        r.flags = uint8_t((part & 3) << 1);
        for (unsigned i = 0; i < r.name.size(); ++i) {
            const unsigned at = language * (nameLength + 1) + i;
            r.name[i] = at < languages * (nameLength + 1) ? names[at / (nameLength + 1)][at % (nameLength + 1)] : 0xFFFF;
        }
        return r;
    }
};

// The models on the upper screen: 0209A48C, 0209A9C4, 0209B480 and 0209B1A0. File 0 is none.
struct WifiGiftModel {
    struct Clip { uint16_t file = 0; int16_t bone = -1; };  // -1: the clip moves the whole model.
    unsigned file = 0, texture = 0;
    std::array<Clip, 4> clips{};
    std::array<int32_t, 3> scale{}, at{};
    static constexpr int32_t clipSpeed = 0x800;

    using Row = std::function<uint16_t(unsigned offset)>;
    // The scene stands a Spectrobe, whose size is 02022E44, four fifths as high.
    static WifiGiftModel body(const Row& row, unsigned color, int32_t size) {
        WifiGiftModel m;
        m.file = row(0);
        if (!m.file) return m;
        m.texture = row(2 + 2 * color);
        for (unsigned i = 0; i < 4; ++i) m.clips[i] = {row(16 + 2 * i), int16_t(row(48 + 2 * i))};
        m.scale.fill(int32_t(size * 0.8));
        m.at = {0x10000, -0x8000, -0xD000};
        return m;
    }
    // The body and, in the other place, the custom part that it wears. `worn` is empty if the species has none.
    static std::array<WifiGiftModel, 2> spectrobe(const Row& row, const Row& worn, unsigned color, int32_t size) {
        std::array<WifiGiftModel, 2> models{body(row, color, size), {}};
        if (models[0].file && worn) models[1] = body(worn, color, size);
        return models;
    }
    static WifiGiftModel part(const Row& row) {
        WifiGiftModel m;
        m.file = row(0);
        if (!m.file) return m;
        m.texture = row(2);
        m.scale.fill(0x800);
        m.at = {0xE000, -0x3000, -0x4000};
        return m;
    }
    // Of 020F0694, 020F0794 and 020F0894
    static WifiGiftModel item(unsigned model, unsigned texture, unsigned clip) {
        WifiGiftModel m;
        m.file = model;
        if (!m.file) return m;
        m.texture = texture;
        m.clips[2].file = uint16_t(clip);
        m.scale.fill(0x1800);
        m.at = {0x8000, 0x6000, -0x4000};
        return m;
    }
};

struct WifiGifts {
    WifiScene& scene;
    WifiGift gift{};
    int paid = 0;                              // scene+0x7BC4, see WifiLists
    using S = WifiScene;
    enum : unsigned { title = 65, frame = 66, partSprite = 67, partColor = 68 };
    static constexpr S::Look spectrobeTitle{0x020F4458, 0x020F4470}, partTitle{0x020F43D4, 0x020F447C}, itemTitle{0x020F420C, 0x020F4350},
        mineralTitle{0x020F4140, 0x020F4494}, frameLook{0x020F4098, 0x020F495C};
    static constexpr std::array<S::Look, 3> attributeLooks{{{0x020F4128, 0x020F42D8}, {0x020F41DC, 0x020F42F0}, {0x020F40D4, 0x020F42CC}}},
        partLooks{{{0x020F4200, 0x020F4284}, {0x020F408C, 0x020F42B4}, {0x020F41F4, 0x020F42C0}}};
    static constexpr int spectrobeMusic = 53, otherMusic = 48, sceneMusic = 5, most = 99;
    // The numbers of the texts for the upper screen
    enum Name : uint8_t { ownName, speciesName, partName, itemName };

    // One callback, as WifiScene::run. `host` has, besides WifiProgress's,
    //   file(), the bytes of the file (scene+0x6C98),
    //   partOf(species, part), the number of a custom part (020238C8), and attribute(species), 1 to 3 (02023758),
    //   partSpecies(number) and partIndex(number), whose part it is (02023394),
    //   models(kind), which loads WifiGiftModel's, and freeModels(),
    //   palette(attribute) and icon(species) for the lower map, and openTexts() and closeTexts() around
    //   name(which, x, y) and value(number, x, y) there,
    //   story(text, name, name) for the lower window, with the title of the record below it at (65, 1),
    //   itemCount(number) and partCount(number), bytes of the save, storeSpectrobe(record), storePart(species, part),
    //   storageFull() (020A45F8), kind(), the record's (scene+0x6E56), music(number), playing(), camera(), freeTexts().
    template<class Host>
    bool run(uint32_t address, const S::Input& input, Host& host, int& result) {
        result = 2;
        switch (address) {
        case 0x0209B834: gift = WifiGift::spectrobe(host.file()); break;
        case 0x0209AAFC: showSpectrobe(host); result = 0; break;
        case 0x0209A678: showPart(host); result = 0; break;
        case 0x0209A244: showItem(host); result = 0; break;
        case 0x0209B74C:
            paid = 1;
            host.storeSpectrobe(gift.record(scene.language));
            break;
        case 0x0209A5F0:
            paid = host.partCount(gift.number) <= most;
            host.storePart(host.partSpecies(gift.number), host.partIndex(gift.number));
            break;
        case 0x0209A1D8:
            paid = host.itemCount(gift.number) < most;
            if (paid) ++host.itemCount(gift.number);
            break;
        case 0x02099C50:
            if (host.storageFull()) host.story(0x553, -1, -1);
            else if (gift.part) host.story(0x54F, speciesName, partName);
            else host.story(0x54E, speciesName, -1);
            break;
        case 0x02099BB0: host.story(0x550, partName, -1); break;
        case 0x02099AD8: host.story(host.kind() == 3 ? 0x551 : 0x552, itemName, -1); break;
        case 0x0209AAD0: host.music(otherMusic); break;
        case 0x0209B124:
            if (!host.storageFull()) host.music(spectrobeMusic);
            break;
        case 0x0209B164:
            if (host.playing() != sceneMusic) host.music(sceneMusic);
            break;
        case 0x0209BA98: host.camera(); break;
        case 0x02099DD0: case 0x02099E68: case 0x02099F00:
            host.freeModels();
            scene.scripts.next();
            for (uint32_t script : {0x020F4EA4, 0x020F4D38, 0x020F4074}) scene.scripts.insert(script);
            return true;
        case 0x02099878: scene.remove(title, host); break;
        case 0x020998D0: clear(host); break;
        case 0x02099F98:
            scene.scripts.next();
            if (host.storageFull()) return true;
            clear(host);
            scene.scripts.call(0x020F4E1C);
            return true;
        case 0x020999C0: case 0x02099A1C:
            result = 0;
            if (address == 0x020999C0) host.moveModel();
            if (!input.touched && !(input.keys & S::keyA)) return true;
            if (address == 0x02099A1C) host.sound(S::acceptSound);
            break;
        default: return false;
        }
        scene.scripts.next();
        return true;
    }

private:
    template<class Host> void add(unsigned slot, int x, int y, const S::Look& look, Host& host) {
        if (!scene.sprites[slot]) scene.sprites[slot] = host.addSprite(S::above, x, y, look.in(scene.language));
    }
    template<class Host> void clear(Host& host) {
        host.freeTexts();
        for (unsigned slot : {frame, partSprite, partColor}) scene.remove(slot, host);
    }
    template<class Host> void portrait(uint16_t species, Host& host) {
        host.palette(host.attribute(species));
        host.icon(species);
        host.openTexts();
    }

    template<class Host> void showSpectrobe(Host& host) {
        host.models(1);
        add(title, 18, 5, spectrobeTitle, host);
        add(frame, 68, 32, frameLook, host);
        add(partSprite, 84, 72, attributeLooks[host.attribute(gift.number) - 1], host);
        portrait(gift.number, host);
        host.name(ownName, 160, 168);
        host.name(speciesName, 160, 176);
        if (gift.part) host.name(partName, 160, 184);
        const auto digits = [](unsigned value) {
            int n = 0;
            for (; value; value /= 10) ++n;
            return n;
        };
        host.value(gift.level, 208, 168);
        int y = 192;
        for (uint16_t value : {gift.hp, gift.attack, gift.defense}) host.value(value, 208 - 8 * digits(value), y), y += 8;
        host.closeTexts();
    }

    template<class Host> void showPart(Host& host) {
        gift = WifiGift::simple(host.file());
        const uint16_t species = host.partSpecies(gift.number);
        host.models(2);
        add(title, 18, 5, partTitle, host);
        add(frame, 68, 32, frameLook, host);
        add(partColor, 84, 74, partLooks[host.partIndex(gift.number)], host);
        portrait(species, host);
        host.name(partName, 160, 176);
        host.closeTexts();
    }

    template<class Host> void showItem(Host& host) {
        gift = WifiGift::simple(host.file());
        host.models(3);
        add(title, 18, 5, host.kind() == 3 ? mineralTitle : itemTitle, host);
        host.openTexts();
        host.name(itemName, 160, 176);
        host.closeTexts();
    }
};

} // namespace spectrobes
