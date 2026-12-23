// What the screens with lists share in the app (overlay 7: the player's things, the equipment): files that come in with the
// next blank, texts on panels, the list with its icons, tabs, sprites that drive the tabs and the scroll bar, turning
// models, and the order of a frame. The pictures are in game/items/list_pictures.hpp, the rules in game/items/list_screen.hpp.
#pragma once

#include <map>

#include "../graphics/brightness.hpp"
#include "equipment_model.hpp"
#include "list_pictures.hpp"
#include "../map/field_save.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"

namespace app {

class ListView : public Screen {
public:
    bool frame(const Input& in) override {
        console.clearSprites();
        pen = {in.pressed, in.released, in.x, in.y, bool(in.newKeys & Input::a), bool(in.newKeys & Input::b),
               bool(in.newKeys & Input::left), bool(in.newKeys & Input::right)};
        down = in.touching, shoulder = in.keys & 0x300;
        const bool over = !runTask(in);
        console.runSprites(sprites, host);
        world.clear(), world.clearMatrices(), world.aim();
        drawModels();
        world.send(0x50, {swap});
        console.blank();
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? below : above; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }

protected:
    using Sprite = sprites::Sprite;
    using Panel = list_screen::Panel;
    using Text = std::vector<uint16_t>;
    struct Line { Text text; int x, y; };
    enum class Goods : uint8_t { battleItem, gear, fossil, mineral, spectrobe };

    ListView(Console& c, Storage& s, unsigned most, uint32_t belowControl, unsigned overlay = 7, uint32_t texels = 0x20000, uint32_t colors = 0x4000)
        : console(c), save(s), world((c.begin(overlay), c), texels, colors), sprites(most) {
        // 02098814 and 020A4008
        above.control = 0x11F18, above.layers = {2, 0x1D08, 0x5E01, 0x5F03};
        below.control = belowControl, below.layers = {0x1000, 0x1101, 0x1202, 0x1303};
        above.blend = 0x144, above.blendAlpha = 0x60A;
        above.brightness = below.brightness = 0x401F;
        scrollLayers(0);
        c.placeLayers(above, below);
        c.text.names = {}, c.text.ink = c.text.previous = 2, c.text.spacing = {}, c.text.spacing[0] = 2;
        icons = c.memory.allocate(iconCount * iconSize);
        host = c.spriteHost();
        // 02096A28 and 020A2EF0
        world.display.control = 0x19, world.display.clearColor = 63u << 24;
        world.camera.orbit = {0, 0, 0, 0};
        world.camera.lens.farZ = 2048 * 4096, world.camera.lens.scale = 0x2666;
        world.camera.eye = {0, 0, 0x32000}, world.camera.target = {}, world.camera.up = {0, 4096, 0};
        world.aim();
    }

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<Sprite> sprites;
    sprites::Host host;
    ScreenRegisters above, below;  // the main part and the second one
    list_screen::Input pen;
    bool down = false, shoulder = false;  // the pen is on the screen, L or R is held

    // --- What waits for its turn. The scene itself runs until act() ends it, then closing() until that is over.
    virtual bool act() = 0;
    virtual bool closing() = 0;
    bool closes = true;  // closing() has something to do
    bool runTask(const Input&) {
        switch (task) {
            case Task::fadeIn:
                if (fadeScreens(above.brightness, below.brightness, 0)) task = Task::act;
                return true;
            case Task::act:
                if (!act()) task = closes ? Task::closing : Task::fadeOut;
                return true;
            case Task::closing:
                if (!closing()) task = Task::fadeOut;
                return true;
            case Task::fadeOut: return !fadeScreens(above.brightness, below.brightness, 31);
        }
        return false;
    }

    // --- Files
    uint32_t word(uint32_t at) const { return console.memory.word(at); }
    uint16_t half(uint32_t at) const { return console.memory.half(at); }
    void put(unsigned file, unsigned slot) { console.put(Console::need(console.localized, file), console.slot(slot)); }  // 0201E294
    void stream(unsigned file, unsigned slot, uint32_t tile = 0) {  // 020CAC98, with the next blank
        const auto data = Console::need(console.localized, file);
        auto& at = files[file];
        if (!at) at = console.memory.allocate(uint32_t(data.size)), console.put(data, at);
        console.queue.push_back({at, console.slot(slot) + 32 * tile, uint32_t(data.size)});
    }
    void putPart(const Pack& pack, unsigned file, unsigned index, unsigned bytes, uint32_t to) {
        console.put(Console::need(pack, file, bytes * index, bytes), to);
    }

    // The colors and the pictures of things (02022234 to 02022540). `kind` names one of the palettes.
    void putColors(Goods g, unsigned kind, unsigned count, uint32_t to) {
        constexpr unsigned files[]{0x7A0, 0x7D5, 0x7A2, 0x7A3, 0x7A4};
        console.put(Console::need(g == Goods::gear ? console.localized : console.common, files[unsigned(g)], 32 * kind, 32 * count), to);
    }
    void putIcon(Goods g, unsigned id, uint32_t to) {
        switch (g) {
            case Goods::battleItem: return putPart(console.common, 0x79A, half(0x0206F11C + 2 * id), iconSize, to);
            case Goods::gear: return putPart(console.localized, 0x7D4, id ? half(0x0206F11C + 2 * id) : 46, iconSize, to);
            case Goods::fossil: return putPart(console.common, 0x79C, id ? id - 501 : 22, iconSize, to);
            case Goods::mineral: return putPart(console.common, 0x79D, id ? id - 1 : 64, iconSize, to);
            case Goods::spectrobe: return putPart(console.common, 0x79E, speciesTableRow(id), iconSize, to);
        }
    }
    int itemKind(unsigned id) const { return half(0x0206F080 + 2 * id); }     // 02022D14
    int mineralKind(unsigned id) const { return half(0x0206EF74 + 2 * id); }  // 02022CA0
    Bytes itemRow(unsigned id) const {  // 02023614
        static const std::array<uint8_t, 80> nothing{};
        return id ? Console::need(console.localized, 0x7CB, 80 * (id - 1), 80) : Bytes{nothing.data(), nothing.size()};
    }
    // A text about something: where it is in its file is in the row (02023588, 02023444)
    Text about(unsigned file, Bytes row) const {
        const unsigned size = row.half(74);
        return size ? Console::textOf(Console::need(console.localized, file, row.half(72), size)) : Text{0xFFFF};
    }

    // --- Texts
    uint32_t panel(const Panel& p) {  // its tiles until the next blank
        auto& at = panels[p.layer << 16 | p.tile];
        if (!at) at = console.memory.allocate(uint32_t(p.size()));
        return at;
    }
    void write(const Panel& p, std::initializer_list<Line> lines) {
        const uint32_t to = panel(p);
        std::memset(console.memory.at(to, p.size()), p.paper, p.size());
        for (const auto& l : lines) console.write(to, l.text, {p.mode, p.columns, p.lines, l.x, l.y});
        for (unsigned i = 0; i < p.lines; ++i)
            console.queue.push_back({to + 32u * p.columns * i, console.slot(p.layer) + 32 * (p.tile + 32 * i), 32u * p.columns});
    }
    void write(const Panel& p, const Text& text) { write(p, {{text, p.x, p.y}}); }
    void clear(const Panel& p) { write(p, std::initializer_list<Line>{}); }
    // The picture beside the name of the entry in hand, four strips of the sprites' tiles (0209BD68, 020A64A8)
    void showBubble(Goods g, unsigned id, unsigned kind, uint32_t cells, uint16_t tiles = 13, unsigned colors = 3) {
        const uint32_t from = panel({uint8_t(tiles), 0xFFFF, 4, 4, 0, 0, 0, 0});
        putIcon(g, id, from);
        putColors(g, kind, 1, console.slot(colors) + 384);
        for (uint32_t i = 0; i < 4; ++i) console.queue.push_back({from + 128 * i, console.slot(tiles) + 32 * (half(cells + 24 - 6 * i) & 0x3FF), 128});
    }

    // --- The list
    void scrollLayers(int scroll) { below.offsets[5] = below.offsets[7] = uint16_t(scroll - 38); }
    template <class Id, class Color>
    void drawList(const list_screen::Patterns& patterns, int scroll, int selected, Goods g, Id&& id, Color&& color) {
        auto& c = console;
        if (g == Goods::spectrobe) putColors(g, 0, 4, c.slot(2) + 384);
        else putColors(g, 0, g == Goods::fossil ? 2 : 6, c.slot(2) + 320);
        const std::array<uint32_t, 2> maps{c.slot(20), c.slot(21)};
        list_screen::drawList(patterns, scroll, selected, [&](uint32_t at) { return word(at); }, [&](uint32_t at) { return half(at); },
                              [&](int layer, int line, int column, uint16_t v) { c.memory.writeHalf(maps[unsigned(layer - 20)] + 2 * (32 * line + column), v); });
        for (int i = 0; i < iconCount; ++i) {
            const auto at = list_screen::icon(scroll, i);
            const uint32_t from = icons + iconSize * uint32_t(i);
            if (at.entry == selected) std::memset(c.memory.at(from, iconSize), 0, iconSize);
            else putIcon(g, id(at.entry), from);
            c.queue.push_back({from, c.slot(10) + 32 * uint32_t(at.tile), iconSize});
            const auto palette = uint16_t(color(at.entry) << 12);
            for (int k = 0; k < 36; ++k) {
                const uint32_t cell = maps[0] + 2 * uint32_t((32 * (at.line + k / 6) + at.column + k % 6) % 1024);
                c.memory.writeHalf(cell, uint16_t((half(cell) & 0xFFF) | palette));
            }
        }
    }
    // 02097054 and 020A33CC: the paper under the tabs, on the lines 2 and 3 of layer 19
    void drawTabs(uint32_t table, int front, int count) {
        const uint32_t map = console.slot(19);
        for (int tab = 0; tab < count; ++tab) {
            const uint32_t from = word(table + (tab < front ? 0 : tab > front ? 4 : 8));
            for (uint32_t i = 0; i < 6; ++i) console.memory.writeHalf(map + 2 * (64 + 32 * (i / 3) + 3 * uint32_t(tab) + i % 3), half(from + 2 * i));
        }
    }

    // --- The sprites. Their templates get the callbacks first.
    template <class Record>
    void addAll(const std::vector<Record>& all) {
        for (const auto& r : all) {
            console.memory.writeWord(r.look + 4, r.update);
            if (!sprites::addSprite(sprites, r.lower ? 0x07000400 : 0x07000000, r.x, r.y, r.look, r.data, host))
                throw std::runtime_error("The screen has too many sprites.");
        }
    }

    // --- Models that turn on the upper screen
    static constexpr int32_t modelSize = 8192;
    struct Figure {
        int place = 0;  // one model for each
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        struct Clip {
            std::vector<uint8_t> file;
            AnimationTrack track;
            int32_t ModelAnimation::*time;
        };
        std::vector<Clip> clips;
        int32_t y = 0, size = modelSize, z = 0;
        bool hidden = false;  // its clips go on
    };
    std::vector<Figure> figures;  // the newest first, as the library draws them
    uint16_t yaw = 0;
    bool moving = true;  // the clips go on
    uint32_t swap = 1;   // how the engine sorts what is translucent, and which depth it takes

    std::vector<uint8_t> common(unsigned file) const {  // 0201DB2C
        const auto data = Console::need(console.common, file);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    void show(int place, unsigned model, unsigned texture, std::initializer_list<std::pair<unsigned, int>> clips, int32_t y) {
        Figure f;
        f.place = place, f.y = y;
        f.model = world.actor(common(model)), f.dress = world.textures(common(texture));
        ModelWorld::dress(*f.model, *f.dress);
        for (const auto& [number, start] : clips) {
            if (!number) continue;
            const auto data = Console::need(console.common, number);
            auto& clip = f.clips.emplace_back();
            clip.file.assign(data.data, data.data + data.size);
            clip.time = ModelWorld::timeOf(clip.file);
            clip.track.present = clip.track.playing = clip.track.loop = true, clip.track.speed = 2048;
            clip.track.start(ModelWorld::bind(*f.model, clip.file, unsigned(std::max(start, 0))));
        }
        figures.insert(figures.begin(), std::move(f));
    }
    // 0209C22C and 020A6AA8: the player in a suit, or something to wear
    void showWorn(int place, Bytes row, int32_t y) {
        const auto m = EquipmentModel::fromItem(row);
        if (!m.model) return;
        show(place, m.model, m.texture, {{m.tracks[0], m.start[0]}, {m.tracks[1], m.start[1]}, {m.tracks[2], m.start[2]}, {m.tracks[3], m.start[3]}}, y);
    }
    void release(int place) {
        for (size_t i = 0; i < figures.size(); ++i)
            if (figures[i].place == place) return world.release(*figures[i].dress), void(figures.erase(figures.begin() + long(i)));
    }

    void drawModels() {
        for (auto& f : figures)
            for (auto& clip : f.clips) {
                if (moving) clip.track.advance();
                f.model->animation.*clip.time = clip.track.frame;
            }
        for (auto& f : figures) {
            if (f.hidden) continue;
            world.placeUnderCamera({f.size, f.size, f.size}, title::Rotation::axis(world.angles, 1, yaw), {0, f.y, f.z});
            world.drawPosed(*f.model);
        }
        world.placeOrigin();
    }

private:
    enum class Task { fadeIn, act, closing, fadeOut };
    static constexpr uint32_t iconSize = 512;
    static constexpr int iconCount = 20;
    Task task = Task::fadeIn;
    std::map<unsigned, uint32_t> files, panels;
    uint32_t icons = 0;
};

} // namespace app
