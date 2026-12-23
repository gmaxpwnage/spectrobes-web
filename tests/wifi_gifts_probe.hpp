// The gifts of the Wi-Fi scene (overlay 11).
#pragma once

#include "../game/wifi/wifi_gifts.hpp"
#include "wifi_scene_probe.hpp"

namespace wifi_gifts_test {
using Gifts = spectrobes::WifiGifts;
using spectrobes::WifiGift;
using spectrobes::WifiGiftModel;

struct Host : wifi_scene_test::Host {
    std::array<uint8_t, 256> bytes{}, items{}, parts{};
    bool full = false;
    int recordKind = 0, track = 0, texts = 2;
    std::function<void(int)> loadModels = [](int) {};
    const uint8_t* file() { return bytes.data(); }
    unsigned attribute(uint16_t species) { return 1 + species % 3; }
    uint16_t partSpecies(unsigned part) { return uint16_t(101 + part % 100); }
    unsigned partIndex(unsigned part) { return part % 3; }
    void models(int kind) { loadModels(kind); }
    void freeModels() { add({61, 61}); }
    void palette(unsigned attribute) { add({50, int(attribute)}); }
    void icon(uint16_t species) { add({51, species}); }
    void openTexts() { add({52}); }
    void closeTexts() { add({53}); }
    void name(int which, int x, int y) { add({54, which, x, y}); }
    void value(unsigned number, int x, int y) { add({55, int(number), x, y}); }
    void story(int text, int a, int b) { add({56, text, a, b}); }
    uint8_t& itemCount(unsigned number) { return items[number]; }
    uint8_t& partCount(unsigned number) { return parts[number]; }
    void storeSpectrobe(const spectrobes::SpectrobeRecord& r) {
        add({57, r.species, r.hp, r.maxHp, r.hpPoints, r.attack, r.attackPoints, r.defense, r.defensePoints, r.color, r.level, r.flags, r.location, int(r.value24)});
        for (uint16_t c : r.name) add({c});
    }
    void storePart(uint16_t species, unsigned part) { add({58, species, int(part)}); }
    bool storageFull() { return full; }
    int kind() { return recordKind; }
    void music(int number) { add({59, number}); }
    int playing() { return track; }
    void camera() { add({60}); }
    void moveModel() { add({21}); }
    void freeTexts() {
        for (; texts; --texts) add({62});
    }
};

inline void testWifiGifts() {
    spectrobes::WifiScene scene;
    Gifts gifts{scene};
    Host host;
    int result = 0;
    scene.scripts.jump(0x020F4FCC);
    host.bytes = {0, 122, 2, 1, 30, 1, 0x2C, 0, 50, 0, 60, 0, 33};
    host.bytes[12 + 4 * 12] = 65;  // The fifth name of the file is that of language 3.
    assert(gifts.run(0x0209B834, {}, host, result) && gifts.gift.hp == 300 && gifts.gift.names[3][0] == 65 && gifts.gift.names[5][6] == 0xFFFF);
    const auto record = gifts.gift.record(0);
    assert(record.species == 122 && record.part() == 2 && record.level == 30 && record.name[0] == 33 && record.name[6] == 0xFFFF);
    gifts.run(0x0209AAFC, {}, host, result);
    assert(result == 0 && scene.sprites[Gifts::title] && scene.sprites[Gifts::partSprite] && !scene.sprites[Gifts::partColor]);
    host.bytes[1] = 7, host.items[7] = 98;
    gifts.run(0x0209A244, {}, host, result);
    gifts.run(0x0209A1D8, {}, host, result);
    assert(gifts.paid && host.items[7] == 99);
    gifts.run(0x0209A1D8, {}, host, result);
    assert(!gifts.paid && host.items[7] == 99);
    const auto model = WifiGiftModel::body([](unsigned offset) { return uint16_t(offset + 1); }, 2, 4096);
    assert(model.file == 1 && model.texture == 7 && model.clips[3].file == 23 && model.clips[3].bone == 55 && model.scale[0] == 3276);
}
} // namespace wifi_gifts_test

#ifdef REFERENCE_TEST
extern "C" {
// `in`: keys, touched, the storage is full, the music that plays, the size of the Spectrobe
int wifiGifts(uint32_t address, uint8_t* ram, uint32_t at, uint32_t save, const int* in, uint32_t rows, int* events, int* result) {
    using namespace wifi_scene_test;
    using wifi_gifts_test::WifiGift;
    using wifi_gifts_test::WifiGiftModel;
    Scene s;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) s.sprites[i] = get<uint32_t>(ram, at + 0x7BC8 + 4 * i);
    s.language = get<uint32_t>(ram, save + 0x1C60);
    s.scripts = stack(ram, at + 0x4B4);
    wifi_gifts_test::Gifts g{s};
    g.paid = get<int>(ram, at + 0x7BC4);
    auto& gift = g.gift;
    const uint32_t part = at + 0x7773, item = at + 0x77FD;
    const bool isPart = address == 0x0209A5F0 || address == 0x02099BB0, isItem = address == 0x0209A1D8;
    gift.first = get<uint8_t>(ram, at + 0x76C0);
    gift.number = get<uint8_t>(ram, isPart ? part : isItem ? item : at + 0x76C1);
    gift.part = get<uint8_t>(ram, at + 0x76C2), gift.color = get<uint8_t>(ram, at + 0x76C3), gift.level = get<uint8_t>(ram, at + 0x76C4);
    gift.hp = get<uint16_t>(ram, at + 0x76C6), gift.attack = get<uint16_t>(ram, at + 0x76C8), gift.defense = get<uint16_t>(ram, at + 0x76CA);
    std::memcpy(&gift.names, ram + (at + 0x76CC - 0x02000000), sizeof gift.names);
    wifi_gifts_test::Host host;
    host.full = in[2], host.track = in[3];
    host.recordKind = get<uint8_t>(ram, at + 0x6E56 + 0x110 * get<uint16_t>(ram, at + 0x6E3C));
    std::memcpy(host.bytes.data(), ram + (get<uint32_t>(ram, at + 0x6C98) - 0x02000000), host.bytes.size());
    for (unsigned i = 1; i < 256; ++i) host.items[i] = get<uint8_t>(ram, save + 0x1503 + i);
    for (unsigned i = 0; i < 256; ++i) host.parts[i] = get<uint8_t>(ram, save + 0x1478 + i);
    host.texts = (get<uint32_t>(ram, at + 0x7850) != 0) + (get<uint32_t>(ram, at + 0x7854) != 0);
    const int texts = host.texts;
    std::vector<int> models;
    const auto keep = [&](int slot, const WifiGiftModel& m) {
        if (!m.file) return;
        models.insert(models.end(), {40, slot, int(m.file), int(m.texture), m.scale[0], m.scale[1], m.scale[2], m.at[0], m.at[1], m.at[2]});
        for (int i = 0; i < 4; ++i)
            if (m.clips[i].file) models.insert(models.end(), {41, slot, i, m.clips[i].file, m.clips[i].bone, WifiGiftModel::clipSpeed});
    };
    host.loadModels = [&](int kind) {
        const auto rowAt = [&](uint32_t start) { return [=](unsigned offset) { return get<uint16_t>(ram, start + offset); }; };
        const uint16_t species = kind == 1 ? gift.number : host.partSpecies(gift.number);
        const uint32_t row = rows + 0x100 * (species % 8);
        const uint32_t worn = get<uint32_t>(ram, row + 0x98 + 16 * (kind == 1 ? gift.part : host.partIndex(gift.number)));
        if (kind == 1) {
            const auto both = WifiGiftModel::spectrobe(rowAt(row), worn ? WifiGiftModel::Row(rowAt(worn)) : nullptr, gift.color, in[4]);
            keep(0, both[0]), keep(1, both[1]);
        } else if (kind == 2) {
            keep(1, WifiGiftModel::part(rowAt(worn)));
        } else {
            const auto entry = [&](uint32_t table) { return get<uint32_t>(ram, table + 4 * (gift.number - 1)); };
            keep(1, WifiGiftModel::item(entry(0x020F0694), entry(0x020F0794), entry(0x020F0894)));
        }
    };
    if (!g.run(address, {uint16_t(in[0]), in[1] != 0, 0, 0}, host, *result)) return -1;
    for (unsigned i = 0; i < Scene::spriteCount; ++i) put(ram, at + 0x7BC8 + 4 * i, s.sprites[i]);
    put(ram, at + 0x7BC4, g.paid), put(ram, at + 0x4B4, s.scripts);
    if (address == 0x0209B834) {
        put(ram, at + 0x76C0, gift.first), put(ram, at + 0x76C1, gift.number), put(ram, at + 0x76C2, gift.part), put(ram, at + 0x76C3, gift.color);
        put(ram, at + 0x76C4, gift.level), put(ram, at + 0x76C6, gift.hp), put(ram, at + 0x76C8, gift.attack), put(ram, at + 0x76CA, gift.defense);
        std::memcpy(ram + (at + 0x76CC - 0x02000000), &gift.names, sizeof gift.names);
    }
    if (texts != host.texts) put(ram, at + 0x7850, uint32_t(0)), put(ram, at + 0x7854, uint32_t(0));
    for (unsigned i = 1; i < 256; ++i) put(ram, save + 0x1503 + i, host.items[i]);
    host.events.insert(host.events.end(), models.begin(), models.end());
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
}
#endif
