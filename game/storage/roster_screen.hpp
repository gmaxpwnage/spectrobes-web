// What the two choices of a team share in the app (Seq_TeamSel in the lab, Seq_TeamSelMB on the phone): the Spectrobe that
// turns on the upper screen, the lists of sprites, numbers and windows, and what their callbacks need from the console.
#pragma once

#include "../battle/roster_list.hpp"
#include "../battle/team_display.hpp"
#include "../graphics/tile_list.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {
namespace team = team_list;

class RosterScreen : public Screen {
public:
    const ScreenRegisters& registers(bool second) const override { return second ? lower : upper; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }

protected:
    using Sprite = sprites::Sprite;
    using Window = sprites::Window;
    using Display = battle::TeamDisplay;
    struct Textures { uint32_t pictures, colors; };
    struct Most { unsigned sprites, tiles, windows; };

    RosterScreen(Console& c, Storage& s, unsigned overlay, Textures room, Most most, uint32_t& placing, unsigned records)
        : console(c), save(s), world((c.begin(overlay), c), room.pictures, room.colors), species(Console::need(c.localized, 0x7D2)), pool(records),
          sprites(most.sprites), tiles(most.tiles), windows(most.windows), placing(placing) {}

    // A model with its clips. Each clip has a time of its own.
    struct Clip {
        std::vector<uint8_t> file;
        AnimationTrack track;
        int32_t ModelAnimation::*time;
    };
    struct Figure {
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        std::vector<Clip> clips;
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    Bytes species;  // rows of 80 bytes
    team::Records pool;
    Display figure;
    Display::Host files;
    std::array<Figure, Display::modelCount> figures;
    std::vector<Sprite> sprites;
    std::vector<sprites::TileRect> tiles;
    std::vector<Window> windows;
    sprites::Host spriteHost;
    sprites::TileHost tileHost;
    sprites::TileLayer numbers{};
    ScreenRegisters upper, lower;
    uint32_t& placing;  // which place the next sprites are for

    virtual void runWindow(uint32_t callback, Window& w) = 0;

    // The scene loads only the first 69 rows of the file (02098018). An empty place asks for the next one.
    uint16_t attributes(unsigned row) const { return row < 69 ? species.half(80 * row + 78) : 0; }
    // 020986C4: gray without health
    unsigned palette(uint16_t number, uint16_t health) const { return number && health ? 11 + (attributes(speciesTableRow(number)) & 7) : 15; }

    void render() {
        world.aim(), world.clear(), world.clearMatrices();
        draw();
        world.send(0x50, {3});
        console.runSprites(sprites, spriteHost);
        sprites::runTiles(tiles, tileHost);
        sprites::runWindows(windows, spriteHost);
        sprites::drawTiles(tiles, tileHost, [this](uint32_t at, unsigned) { return console.memory.half(at); },
                           [this](uint32_t at, unsigned, uint16_t value) { console.memory.writeHalf(at, value); });
        sprites::settleTiles(tiles), sprites::settleWindows(windows);
        console.blank();
    }

    void put(unsigned file, unsigned slot) { console.put(Console::need(console.localized, file), console.slot(slot)); }
    void text(uint32_t buffer, const std::vector<uint16_t>& line, unsigned columns, unsigned rows, unsigned mode, unsigned x = 0, unsigned y = 0) {
        screens::ScreenHost::Text t;
        t.columns = columns, t.rows = rows, t.mode = mode, t.x = uint16_t(x), t.y = uint16_t(y);
        console.write(buffer, line, t);
    }
    template <class Words>
    void words(uint32_t to, const Words& all, unsigned first = 0) {
        for (unsigned i = 0; i < all.size(); ++i) console.memory.writeHalf(to + 2 * (first + i), all[i]);
    }
    void putIcon(uint16_t number, uint32_t to) { console.put(Console::need(console.common, 0x79E, 512 * speciesTableRow(number), 512), to); }

    void connectPages(team::PageHost& p) {
        auto& m = console.memory;
        p.attributes = [this](unsigned row) { return attributes(row); };
        p.sound = [this](unsigned number) { console.sound(1, number); };
        p.newIcon = [&m](uint32_t, uint32_t look) {
            const uint32_t to = m.allocate(26);
            return m.copy(look, to, 26), to;
        };
        p.icon = [this, &m](uint32_t to, uint16_t number, uint16_t health, uint32_t) {  // 02098670
            for (unsigned i = 1; i <= 4; ++i) m.writeHalf(to + 6 * i, uint16_t(palette(number, health) << 12 | (m.half(to + 6 * i) & 0xFFF)));
        };
        connectGraphics(p.graphics);
    }
    void connectGraphics(team::PageGraphics& g) {
        auto& m = console.memory;
        g.allocate = [&m](unsigned bytes, uint32_t) { return m.allocate(bytes); };
        g.clear = [&m](uint32_t at, unsigned bytes, bool) { std::memset(m.at(at, bytes), 0, bytes); };
        g.font = [this](unsigned ink) { console.text.ink = uint8_t(ink); };
        g.ink = [this](unsigned which, unsigned by) { console.text.spacing[which] = int16_t(by); };
        g.wait = [] {};
        g.upload = [this](uint32_t from, uint32_t to, unsigned bytes, bool now) {
            if (now) console.memory.copy(from, to, bytes);
            else console.queue.push_back({from, to, bytes});
        };
        g.description = [](unsigned row) { return row; };
        g.drawText = [this](uint32_t to, uint32_t row, unsigned columns, unsigned rows, unsigned x) {  // 02023714
            const uint32_t from = species.half(80 * row + 64), size = species.half(80 * row + 66);
            if (size) text(to, Console::textOf(Console::need(console.localized, 0x7D3, from, size)), columns, rows, 0, x);
        };
        g.releaseText = [](uint32_t) {};
        g.picture = [this](uint32_t to, const auto& picture) { words(to, picture); };
        g.iconTiles = [this](uint16_t number, unsigned tile, bool) { putIcon(number, console.slot(12) + 32 * tile); };
        g.bonus = [this](unsigned row, unsigned axis) { return int8_t(species.data[80 * row + 70 + axis]); };
        g.chart = [this](uint32_t to, bool, const auto& parts) { console.memory.writeHalf(to, 8), words(to, parts, 1); };
    }
    void connectWindows(team::StatusHost& w) {
        auto& m = console.memory;
        connectGraphics(w.graphics);
        w.fill = [&m](uint32_t at, unsigned bytes, uint8_t value) { std::memset(m.at(at, bytes), value, bytes); };
        w.label = [this](uint32_t to, team::StatusHost::Source source, unsigned index, unsigned columns) {
            using Source = team::StatusHost::Source;
            std::vector<uint16_t> line;
            if (source == Source::part) line = Console::textOf(Console::need(console.localized, 0x7D0, 54 * (index - 1), 54), 26);
            else if (source == Source::species) line = Console::textOf(species.slice(80 * index, 80), 2);
            else line = Console::textOf({pool[index].data(), pool[index].size()}, 32);
            text(to, line, columns, 1, 2);
        };
        w.speciesByte = [this](unsigned row, unsigned at) { return species.data[80 * row + at]; };
        w.strip = [this](uint32_t to, const auto& digits) { words(to, digits); };
        w.health = [this](uint32_t to, const auto& digits) { words(to, digits); };
        w.digit = [&m](uint32_t to, uint16_t tile) { m.writeHalf(to, tile); };
        w.placeIcon = [this](uint16_t number, uint32_t layer, uint16_t row) { putIcon(number, console.slot(layer) + 32 * row); };
        w.loadIcon = [this](uint16_t number, uint32_t buffer, uint32_t to) { putIcon(number, buffer), console.queue.push_back({buffer, to, 512}); };
    }
    void connectTiles() {
        auto& m = console.memory;
        numbers = {console.slot(5), 32, console.slot(15), 2048, 0, 0, 32, 32};
        numbers.entryBytes = 2;
        tileHost.layer = [this](uint32_t) -> const sprites::TileLayer& { return numbers; };
        tileHost.read = spriteHost.read;
        tileHost.callback = [this](uint32_t callback, sprites::TileRect& t) {  // the callbacks see it as a window
            static_assert(sizeof(Window) == sizeof t);
            Window w;
            std::memcpy(static_cast<void*>(&w), &t, sizeof w);
            runWindow(callback, w);
            std::memcpy(static_cast<void*>(&t), &w, sizeof w);
        };
        tileHost.command = [](uint32_t command, sprites::TileRect&) -> bool { throw std::runtime_error("The team has numbers with an unknown command: " + std::to_string(command)); };
        tileHost.error = [] { throw std::runtime_error("The team has a number beside its layer."); };

        files.record = [&m](uint16_t number) { return Bytes{m.at(m.word(0x020837F4 + 4 * speciesTableRow(number)), 200), 200}; };  // 02022EAC
        files.part = [&m](uint32_t at) { return Bytes{m.at(at, 200), 200}; };
        files.size = [&m](uint16_t number) { return int32_t(m.word(0x0206F1DC + 4 * speciesTableRow(number))); };  // 02022E44
    }
    void addSprite(const team::Placement& p) {
        placing = p.placing;
        if (!sprites::addSprite(sprites, p.screen, p.x, p.y, p.sprite, 1, spriteHost)) throw std::runtime_error("The team has too many sprites.");
    }
    void add(const team::ScreenPlacements& all) {
        const uint32_t last = placing;
        for (const auto& p : all.sprites) addSprite(p);
        for (const auto& p : all.tiles) placing = p.placing, sprites::addTiles(tiles, p.screen, uint16_t(p.x), uint16_t(p.y), p.sprite, tileHost, 1);
        for (const auto& p : all.windows) placing = p.placing, sprites::addWindow(windows, p.screen, uint32_t(p.x), uint16_t(p.y), p.sprite, 1, spriteHost);
        placing = last;
    }

    // --- The Spectrobe in hand

    std::vector<uint8_t> file(unsigned number) const {
        const auto data = Console::need(console.common, number);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    void showFirst() { figure.open(files), dress(); }
    void turnFigure(const team::Record& own, uint16_t flags) {  // 02095CDC and 020CE874
        const auto before = figure.shown;
        figure.update(files, {team::pages::number(own), team::halfword(own, 28), own[16], uint8_t(own[18] >> 1 & 3)}, flags);
        if (figure.shown != before) dress();
        for (auto& f : figures)
            for (auto& clip : f.clips) clip.track.advance();
    }
    void dress() {  // 02095F50, 02095E60 and 0209615C
        for (auto& f : figures) {
            if (f.dress) world.release(*f.dress);
            f = {};
        }
        for (unsigned i = 0; i < figures.size(); ++i) {
            if (!figure.models[i]) continue;
            const auto& from = *figure.models[i];
            auto& f = figures[i];
            f.model = world.actor(file(from.model)), f.dress = world.textures(file(from.texture));
            ModelWorld::dress(*f.model, *f.dress);
            for (unsigned track = 0; track < from.clips.size(); ++track) {
                if (!from.clips[track]) continue;
                auto& clip = f.clips.emplace_back();
                clip.file = file(from.clips[track]);
                clip.time = ModelWorld::timeOf(clip.file);
                clip.track.present = clip.track.playing = clip.track.loop = true, clip.track.speed = Display::clipRate;
                clip.track.start(ModelWorld::bind(*f.model, clip.file, unsigned(std::max<int>(from.poses[track], 0))));
            }
        }
    }
    void draw() {
        // The library puts a new model before the others.
        for (unsigned i = figures.size(); i-- > 0 && figure.animation == Display::turning;) {
            auto& f = figures[i];
            if (!f.model) continue;
            for (auto& clip : f.clips) f.model->animation.*clip.time = clip.track.frame;
            world.placeUnderCamera({figure.scale, figure.scale, figure.scale}, title::Rotation::axis(world.angles, 1, figure.turn), {});
            world.drawPosed(*f.model);
        }
        world.placeOrigin();
    }
};

} // namespace app
