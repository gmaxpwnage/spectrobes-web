// The page of a stored Spectrobe in the app (overlay 5, 020A1E84 and 020A25D0): its card above, the model that turns, and
// the keyboard to give it another name. The course of the page is in game/excavation/name_entry.hpp.
#pragma once

#include "../excavation/name_pictures.hpp"
#include "../items/list_view.hpp"
#include "name_keys.hpp"

namespace app {

class RenameScreen : public ListView {
public:
    RenameScreen(Console& c, Storage& s, unsigned place)
        : ListView(c, s, 128, 0x11710, 5), at(64 * place), keys(c, sprites, host, kind, entry.keyboard) {
        closes = false;
        if (save.session.boxes.size() < at + 64) save.session.boxes.resize(at + 64);
        std::memcpy(&record, &save.session.boxes[at], 64);
        // 020A2C98
        above.control = 0x11F08, above.layers = {2, 0x1003, 0x1201, 0x1400}, above.blend = 0x1842, above.blendAlpha = 0x808;
        below.layers = {0x180B, 0x1902, 0x1A05, 0x1B08}, below.offsets = {};
        c.placeLayers(above, below);

        entry.kind = kind, entry.phase = Phase::editing;
        auto& k = entry.keyboard;
        k.page = 1, k.limit = 6;
        std::copy_n(record.name.begin(), 7, k.text.begin());
        while (k.length < k.limit && k.text[k.length] != dig::NameKeyboard::end) ++k.length;
        k.submitEnabled = true, entry.saved = k.text;
        species = Console::need(c.localized, 0x7D2, 80 * speciesTableRow(record.species), 80);
        entry.infoAvailable = species.half(78);
        c.text.spacing = {};
        loadCard();
        show(Names::lowerFiles(kind, s.flag(dig::AwakeningScreen::bothModesFlag)));
        keys.load();
        put(0x644, 8);
        keys.place();
        placeCard();

        // 020A727C and 020AA238
        auto& d = world.display;
        d.clearColor = 0x7310 | 63u << 24, d.clearDepth = 0x7FFF;
        world.camera.type = SceneCamera::Type::perspective;
        world.camera.lens = {0x800, 0xDDB, 0x1555, 0x199, 0x800000, 0x2666};
        world.camera.eye = {0, 0xF000, 0x32000}, world.camera.target = {0, 0xF000, 0}, world.camera.up = {0, 4096, 0};
        world.aim();
        placeModels();
        c.sound(1, 148);
        c.blank();
    }
    bool frame(const Input& in) override {
        input = in;
        yaw = uint16_t(yaw + 182);
        return ListView::frame(in);
    }

private:
    using Names = dig::NamePictures;
    using Phase = dig::NameEntry::Phase;
    using Event = dig::NameEntry::Event;
    static constexpr auto kind = dig::NameEntry::Kind::rename;

    size_t at;
    SpectrobeRecord record;
    Bytes species;
    dig::NameEntry entry;
    NameKeys keys;
    Input input{};
    std::array<Sprite*, 2> window{};

    static void hide(Sprite*& s) {
        if (s) s->flags |= 2;
        s = nullptr;
    }
    using ListView::show;
    void show(const std::vector<Names::File>& files) {
        for (const auto& f : files) ListView::put(f.id, unsigned(f.slot));
    }

    void loadCard() {  // 020AB990
        const bool grown = record.species >= 101;
        const auto files = Names::upperFiles(kind, grown);
        show({files.begin(), files.end() - 2});  // those of the sprites come last
        const uint32_t map = console.slot(17);
        std::array<uint16_t, 1024> cells;
        for (unsigned i = 0; i < cells.size(); ++i) cells[i] = half(map + 2 * i);
        const int values[] = {record.level, record.maxHp, record.hp, record.attack, record.defense, species.data[68], species.data[69]};
        for (unsigned i = 0; i < 7; ++i) Names::renamedNumbers[i].draw(values[i], cells.data());
        for (unsigned i = 0; i < cells.size(); ++i) console.memory.writeHalf(map + 2 * i, cells[i]);

        const uint32_t tiles = console.slot(5);
        console.memory.fillWords(0, tiles + 416, 704);
        const auto line = [&](const Text& text, unsigned columns, uint8_t paper, uint32_t to) {
            std::vector<uint8_t> all(32 * columns, paper);
            console.text.draw({all.data(), columns, 1, 8 * columns, 8}, text.data(), 2, 0, 0);
            console.put({all.data(), all.size()}, tiles + to);
        };
        line(Console::textOf(species, 2), 8, 0x11, 608);
        line(Console::textOf({reinterpret_cast<const uint8_t*>(record.name.data()), 32}), 6, 0, 416);
        line(partName(), 8, 0x11, 864);
        show({files.end() - 2, files.end()});
    }
    Text partName() const {  // 020AC3B8
        const unsigned n = record.species;
        if (n < 101 || !record.part()) return {0xFFFF};
        const unsigned first = n >= 223 ? 132 + 3 * (n - 223) : 6 * (n % 100 - 1) + 3 * (n / 100 - 1);
        return Console::textOf(Console::need(console.localized, 0x7D0, 54 * (first + record.part()), 54), 26);
    }
    void placeCard() {  // 020AAAF4
        Names::Card card{species.half(78), {}, {}};
        for (unsigned i = 0; i < 4; ++i) card.changes[i] = int8_t(species.data[70 + i]);
        for (const auto& s : Names::renamed(card)) add(s);
        putPart(console.common, 0x79E, speciesTableRow(record.species), 512, console.slot(12) + 32 * (half(0x020B8520 + 24) & 0x3FF));
        putPart(console.common, 0x7A4, unsigned(card.nature() - 1), 32, console.slot(1) + 384);
    }
    Sprite* add(const Names::Sprite& s) { return sprites::addSprite(sprites, 0x07000000, s.x, s.y, s.look, 0, host); }

    void placeModels() {  // 020A9E74
        const unsigned row = speciesTableRow(record.species);
        const uint32_t models = word(0x020837F4 + 4 * row);
        const auto size = int32_t(word(0x0206F1DC + 4 * row));
        int place = 0;
        const auto put = [&](uint32_t m) {
            const auto clip = [&](uint32_t i) { return std::pair<unsigned, int>{half(m + 16 + 2 * i), int16_t(half(m + 48 + 2 * i))}; };
            show(place++, half(m), half(m + 2 + 2 * record.color), {clip(0), clip(1), clip(2), clip(3)}, 0x4CC);
            figures.front().size = size;
        };
        put(models);
        if (record.species >= 101)
            for (uint32_t i = 0; i < 4; ++i)
                if (const uint32_t piece = word(models + 152 + 16 * record.part() + 4 * i)) put(piece);
    }

    bool act() override {  // 020AA54C
        const auto before = entry.keyboard;
        const bool editing = entry.phase == Phase::editing;
        const auto listed = Console::need(console.localized, 0x7C6);
        std::vector<uint16_t> refused(listed.size / 2);
        for (unsigned i = 0; i < refused.size(); ++i) refused[i] = listed.half(2 * i);
        const auto& in = input;
        entry.tick(true, {in.newKeys, in.pressed, uint16_t(in.x), uint16_t(in.y), in.keys}, keys.tables, NameFilter{refused.data(), refused.size()},
                   [this](auto event) { run(event); });
        if (editing) keys.redraw(before, in.pressed, in.newKeys);
        return entry.phase != Phase::closed;
    }
    bool closing() override { return false; }
    void run(dig::NameKeyboard::Sound sound) { console.sound(1, unsigned(sound)); }
    void run(Event event) {
        switch (event) {
            case Event::showInfo:  // 020ACA34
                openWindow(Console::textOf(Console::need(console.localized, 0x7D3, species.half(64), species.half(66))), 64);
                break;
            case Event::showError: openWindow(console.message(Names::rejected), 48), entry.info = 2; break;
            case Event::hideInfo: closeWindow(); break;
            case Event::clearError: closeWindow(), entry.info = 0; break;
            case Event::finish: std::copy_n(entry.saved.begin(), 7, reinterpret_cast<uint16_t*>(&save.session.boxes[at + 32])); break;
            default: break;
        }
    }
    void openWindow(const Text& text, unsigned height) {
        closeWindow();
        const auto looks = Names::message(kind);
        for (unsigned i = 0; i < 2; ++i) window[i] = add(looks[i]);
        std::vector<uint8_t> tiles(0x2000);
        console.text.draw({tiles.data(), 32, height / 8, 192, height}, text.data(), 0, 0, 8);
        const uint32_t to = console.slot(12) + 32 * (half(0x020B8170 + 6) & 0x3FF);
        for (unsigned i = 0; i < 8; ++i) console.put({&tiles[1024 * i], 768}, to + 1024 * i);
    }
    void closeWindow() {
        for (auto*& s : window) hide(s);
    }
};

} // namespace app
