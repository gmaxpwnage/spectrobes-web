// The status screen of the Mobile in the app (Seq_MobStatus, overlay 6, 020B7B48 and 020B83D8): the player and the team on
// eight fields of the lower screen, the values and the turning model of the chosen one on the upper screen. The rules are in
// game/mobile/mobile_status.hpp, the pictures in game/mobile/mobile_pictures.hpp.
#pragma once

#include "../graphics/brightness.hpp"
#include "mobile_pictures.hpp"
#include "mobile_status.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class StatusScreen : public Screen {
public:
    StatusScreen(Console& c, Storage& s) : console(c), save(s), world((c.begin(6), c), 0x20000, 0x8000), sprites(256) {
        // 020B8290
        above.control = 0x11F18, above.layers = {0x2C1A, 0x2013, 0x2410, 0x2811};
        below.control = 0x11F10, below.layers = {0x2010, 0x2413, 0x2812, 0x2C11};
        above.blend = 0x1748, below.blend = 0x1E41, above.blendAlpha = below.blendAlpha = 0x808;
        above.brightness = below.brightness = 0x401F;
        c.placeLayers(above, below);
        spriteHost = c.spriteHost();

        // 020B7CD8
        c.put(raw(Pictures::files[0].tiles), c.slot(2)), c.loadPacked(0x5B6, 3);
        c.text.names = {}, c.text.ink = c.text.previous = 2, c.text.spacing = {}, c.text.spacing[0] = 2;
        for (unsigned slot : {2u, 0u}) c.memory.writeHalf(c.slot(slot), c.memory.half(0x020DA280));

        // 020B8098
        for (unsigned i = 0; i < equipment.size(); ++i) equipment[i] = save.state[0x1574 + worn[i]];
        wearSixth();
        tasks = {Task::fadeOut, Task::choose, Task::fadeIn, Task::load};
        world.display.control = 0x19, world.display.clearColor = 63u << 24;
        for (int i = 0; i < 4; ++i) world.view.projection[i][i] = 4096, world.view.view[i][i % 3] = i < 3 ? 4096 : 0;  // until the model comes
        world.view.viewport = {0, 0, 255, 191};
        save.session.beginLoad();
        if (s.half(0x7A) == 30) c.sound(0, 2);  // 020B7C58: from the field
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        runTasks(in);
        if (answer) runScene(in);
        world.placeOrigin();
        console.runSprites(sprites, spriteHost);
        world.clear(), world.clearMatrices(), world.send(0x50, {1});
        console.blank();
        if (!tasks.empty()) return true;
        save.session.boxes.clear();
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? below : above; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }

private:
    using Pictures = MobilePictures;
    using Models = MobileModels;
    using Sprite = sprites::Sprite;
    enum class Task { fadeOut, choose, fadeIn, load, failed };
    static constexpr std::array<unsigned, 6> worn{0, 1, 2, 3, 5, 4};  // the places of the equipment in the save
    static constexpr uint32_t team = 0x1124, health = 0x15FC, portraitCells = 0x020DA680;

    struct Figure {
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        struct Clip {
            std::vector<uint8_t> file;
            AnimationTrack track;
            int32_t ModelAnimation::*time;
        };
        std::vector<Clip> clips;
        int scale = 4096;
        title::Triple position{};
        uint16_t yaw = 0;
    };
    struct Kept { uint32_t at = 0, bytes = 0; };  // a file that stays in memory

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<Sprite> sprites;
    sprites::Host spriteHost;
    ScreenRegisters above, below;  // the main part and the second one
    std::optional<MobileStatus> rules;
    std::vector<Task> tasks;
    std::array<uint8_t, 6> equipment{};
    std::array<std::vector<uint16_t>, 7> friends;
    int answer = 0;
    bool loaded = false, noted = false, gone = false;
    unsigned page = 0;  // of what is wrong
    int pictured = 0, marked = 0;  // the slot and the glove that the sprites show
    std::array<Figure, 2> figures;  // the body, and a glove or a part

    std::array<Kept, 3> labels;
    std::array<Kept, 2> icons;
    Kept details, detailsMap, names, fields, colors, numbers, notice;
    Sprite *back = nullptr, *text = nullptr;
    std::array<Sprite*, 3> player{};
    std::array<Sprite*, 8> child{};
    std::array<Sprite*, 7> grown{};

    Bytes raw(unsigned file) const { return Console::need(console.common, file); }
    std::vector<uint8_t> common(unsigned file) const {  // 0201DB2C
        const auto data = raw(file);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    void keep(Kept& kept, Bytes file) {  // 0201E184
        if (kept.bytes < file.size) kept.at = console.memory.allocate(uint32_t(file.size));
        kept.bytes = uint32_t(file.size);
        console.put(file, kept.at);
    }
    void send(const Kept& kept, uint32_t from, uint32_t to, uint32_t bytes) { console.queue.push_back({kept.at + from, to, bytes}); }
    void sendAll(const Kept& kept, unsigned slot) { send(kept, 0, console.slot(slot), kept.bytes); }
    uint16_t* cells(uint32_t at, uint32_t bytes) { return reinterpret_cast<uint16_t*>(console.memory.at(at, bytes)); }
    uint32_t word(uint32_t at) const { return console.memory.word(at); }
    // One picture of a file with many
    void put(unsigned file, unsigned index, unsigned bytes, unsigned slot, unsigned place) {
        console.put(Console::need(console.common, file, bytes * index, bytes), console.slot(slot) + place);
    }
    void putPalette(unsigned file, unsigned index, unsigned slot, unsigned palette) { put(file, index, 32, slot, 32 * palette); }
    void putIcon(unsigned file, unsigned index, unsigned slot, uint32_t look) { put(file, index, 512, slot, 32 * (console.memory.half(look + 6) & 0x3FF)); }

    // The player in slot 0, and the team behind
    uint32_t record(int slot) const { return team + 64 * uint32_t(slot - 1); }
    uint16_t species(int slot) const { return slot ? save.half(record(slot)) : 0; }
    uint16_t hp(int slot) const { return save.half(slot ? record(slot) + 2 : health); }
    uint16_t maxHp(int slot) const { return save.half(slot ? record(slot) + 4 : health + 2); }
    Bytes row(int slot) const { return Console::need(console.localized, 0x7D2, 80 * speciesTableRow(species(slot)), 80); }
    Pictures::Traits traits(int slot) const { return Pictures::Traits::of(row(slot).half(78)); }
    Bytes item(unsigned place) const {  // 02023614
        static const std::array<uint8_t, 80> nothing = [] { std::array<uint8_t, 80> r{}; r[2] = r[3] = 0xFF; return r; }();
        if (!equipment[place]) return {nothing.data(), nothing.size()};
        return Console::need(console.localized, 0x7CB, 80 * (equipment[place] - 1u), 80);
    }

    // --- What waits for its turn
    void runTasks(const Input& in) {
        switch (tasks.back()) {
            case Task::load:  // 020B7E94
                answer = save.poll(save_file::Job::readBoxes);
                if (!answer) break;
                tasks.pop_back();
                if (answer == 1) takeTeam();
                else tasks.push_back(Task::failed), tasks.push_back(Task::fadeIn);
                break;
            case Task::fadeIn:
                if (fadeScreens(above.brightness, below.brightness, 0)) tasks.pop_back();
                break;
            case Task::choose:  // 020B86AC
                if (rules->decided()) tasks.pop_back();
                break;
            case Task::fadeOut:  // 020B893C
                if (fadeScreens(above.brightness, below.brightness, 31)) tasks.pop_back(), gone = true;
                break;
            case Task::failed:  // 020B8754. The game goes no further.
                if ((in.pressed || in.newKeys & Input::a) && page + 1 < messages().size()) ++page, writeNotice();
                break;
        }
    }
    // 020B7FEC and 020B7F50
    void takeTeam() {
        auto& boxes = save.session.boxes;
        unsigned next = 0;
        for (unsigned i = 0; i < 256; ++i) {
            const uint8_t place = boxes[64 * i + 0x13];
            if (place < 1 || place > 7) continue;
            while (next < 7 && !save.half(team + 64 * next)) ++next;
            if (next < 7) std::copy_n(&save.state[team + 64 * next], 64, &boxes[64 * i]);
            ++next;
        }
        const auto half = [&](unsigned at) { return uint16_t(boxes[at] | boxes[at + 1] << 8); };
        for (unsigned i = 0; i < 7; ++i) {
            friends[i] = {0xFFFF};
            const uint16_t other = save.half(team + 64 * i + 30);
            for (unsigned k = 0; other && k < 256; ++k)
                if (half(64 * k + 28) == other) {
                    friends[i] = Console::textOf({&boxes[64 * k + 32], 32});
                    break;
                }
        }
    }

    // --- One frame, once the storage has been read
    void runScene(const Input& in) {
        if (gone) {
            if (tasks.empty()) sprites.assign(sprites.size(), Sprite{}), release();
            return;
        }
        if (!rules) {
            std::array<bool, MobileStatus::slots - 1> members;
            for (int i = 0; i < 7; ++i) members[unsigned(i)] = species(i + 1);
            rules.emplace(members, std::array<bool, 3>{equipment[0] != 0, equipment[1] != 0, equipment[2] != 0}, 2);
        }
        const bool begins = !loaded, works = answer == 1;
        const int before = rules->shown(), blinks = rules->blinked();
        const bool wasLeaving = rules->leaving();
        Drawer drawer{*this};
        if (works) {
            MobileStatus::Input input;
            input.x = in.x, input.y = in.y, input.pressed = in.pressed && !(begins && in.y < 24);
            if (!begins) {
                input.back = tasks.back() == Task::choose && in.newKeys & Input::b;
                input.shoulder = in.newKeys & (Input::l | Input::r), input.shoulderHeld = in.keys & (Input::l | Input::r);
            }
            const bool told = rules->detailsVisible();
            if (!begins) followSprites(before);
            rules->update(input, drawer);
            if (told != rules->detailsVisible()) rules->detailsVisible() ? showText(before) : hideText();
        }
        const int now = rules->shown();
        if (begins) load();
        else if (now != before) mark(now), drawPanel(now);
        if (begins) loadSprites();
        else if (wasLeaving) {  // 020B9D14
            if (!rules->leaving()) back->script = word(0x020DA298), back->wait = 1;
            else if (rules->blinked() != blinks) back->script = word(0x020DA298 + 4 * uint32_t(blinks % 2));
        }
        pause(before, now);
        if (begins && works) {  // 020B8D88
            auto& camera = world.camera;
            camera.orbit = {0, 0, 0, 0x3000}, camera.eye = {0, 0x10000, 0x1C000}, camera.target = {0, 0x8000, 0};
            world.aim(), showPlayer(0);
        }
        if (works) drawModels(now != before);
        if (begins && !works) writeNotice();
        loaded = true;
    }
    struct Drawer {
        StatusScreen& screen;
        void sound(int number) { screen.console.sound(1, unsigned(number)); }
        void showModel(int slot) { slot ? screen.showSpectrobe(slot) : screen.showPlayer(0); }
        void showGear(int glove) { screen.showGlove(glove, true); }
    };

    // --- What is wrong (020B87F0)
    std::vector<uint16_t> messages() const { return Pictures::messages(answer); }
    void writeNotice() {
        const uint32_t at = 32 * (console.memory.half(0x020D4104 + 6) & 0x3FF), bytes = 4608;
        std::memset(console.memory.at(notice.at + at, bytes), 0, bytes);
        console.write(notice.at + at, console.message(messages()[page]), {0, 24, 8, 0, 3});
        send(notice, at, console.slot(13) + at, bytes);
        noted = true;
    }

    // --- Texts and numbers
    void load() {  // 020BB2E4 and 020BB5F0
        auto& c = console;
        for (unsigned i = 0; i < 3; ++i) keep(labels[i], Console::need(c.localized, Pictures::files[i].labels));
        sendAll(labels[0], 5);
        keep(details, raw(0x5AF)), keep(detailsMap, raw(0x5C0));
        c.put(raw(Pictures::files[0].backdrop), c.slot(15));
        keep(names, raw(0x5B0));
        c.loadPacked(0x5C4, 19), c.loadPacked(0x5C5, 20);
        keep(fields, raw(0x5C7));
        c.put(raw(0x5C7), c.slot(18));
        mark(0);
        c.loadPacked(0x5C6, 21);
        write(names, 32 * Pictures::nameTiles[0], c.message(Pictures::playerMessage), 6);
        for (int i = 1; i < Pictures::slots; ++i) write(names, 32 * Pictures::nameTiles[unsigned(i)], name(i), 6);
        sendAll(names, 11);
        drawPanel(rules->shown());
    }
    std::vector<uint16_t> name(int slot) const {
        auto line = Console::textOf({&save.state[record(slot) + 32], 32});
        if (line.size() > 7) line.resize(7), line.back() = 0xFFFF;
        return line;
    }
    // One line in the tiles of a file, cleared first
    void write(const Kept& to, uint32_t offset, const std::vector<uint16_t>& line, unsigned columns, bool clear = true) {
        if (clear) std::memset(console.memory.at(to.at + offset, 32 * columns), 0, 32 * columns);
        console.write(to.at + offset, line, {2, columns, 1, 0, 0});
    }
    void mark(int slot) {  // 020BB7E8
        Pictures::markField(cells(console.slot(18), 2048), cells(fields.at, fields.bytes), fields.bytes, slot);
    }
    void drawPanel(int slot) {  // 020BB880
        auto& c = console;
        const auto kind = Pictures::kindOf(slot);
        const auto& files = Pictures::files[kind];
        c.put(raw(files.tiles), c.slot(2));
        keep(colors, raw(files.colors));
        if (answer != 1) c.memory.writeHalf(colors.at + 330, 31);
        sendAll(colors, 0);
        const auto& tiles = labels[kind];
        keep(numbers, raw(files.numbers));
        auto* map = cells(numbers.at, numbers.bytes);
        const Bytes frame = raw(files.frame);
        c.send(frame.data, c.slot(17), uint32_t(frame.size));
        if (kind == Pictures::player) {
            Pictures::Player p;
            p.money = int(save.word(0x12E4)), p.rank = console.rank(save.half(0x10EE));
            p.weapon = item(0).half(62), p.blaster = item(1).half(60), p.third = int16_t(item(2).half(68)), p.armor = item(3).half(64);
            p.maxHp = maxHp(0), p.sixth = equipment[5];
            Pictures::fill(map, p);
        } else {
            const auto own = row(slot);
            Pictures::Spectrobe s{species(slot), hp(slot), maxHp(slot), save.half(record(slot) + 8), save.half(record(slot) + 12),
                                  save.state[record(slot) + 17], {own.data[68], own.data[69]}};
            Pictures::fill(map, kind, s);
        }
        const auto page = Pictures::page(kind, species(slot));
        std::memset(c.memory.at(tiles.at + page.paper, page.paperSize), 17, page.paperSize);
        std::memset(c.memory.at(tiles.at + page.clear, page.clearSize), page.clearColor, page.clearSize);
        for (const auto& line : page.lines) write(tiles, line.offset, textOf(line, slot), line.columns, false);
        send(tiles, 0x3800, c.slot(5) + 0x3800, 0x4800);
        sendAll(numbers, 16);
    }
    std::vector<uint16_t> textOf(const Pictures::Line& line, int slot) const {
        switch (line.text) {
            case Pictures::Line::name: return name(slot);
            case Pictures::Line::species: return Console::textOf(row(slot), 2);
            case Pictures::Line::part:
                return Console::textOf(Console::need(console.localized, 0x7D0, 54 * (Pictures::partNumber(species(slot), save.state[record(slot) + 18]) - 1u), 54), 26);
            case Pictures::Line::family: return friends[unsigned(slot - 1)];
            default: return Console::textOf(item(line.index), 2);
        }
    }
    // 020BB038: the text about a Spectrobe in place of its model
    void showText(int slot) {
        auto& c = console;
        above.control = 0x11F10, above.layers[0] = 0x2C18;
        above.layers[2] = uint16_t((above.layers[2] & 0xFFFC) | 1), above.layers[3] = uint16_t((above.layers[3] & 0xFFFC) | 2);
        const auto own = row(slot);
        if (own.half(66))
            c.write(details.at + 1024, Console::textOf(Console::need(c.localized, Pictures::detailsFile, own.half(64), own.half(66))), {0, 24, 8, 0, 2});
        for (uint32_t i = 0; i < 8; ++i) send(details, 1024 + 768 * i, c.slot(4) + 1024 + 1024 * i, 768);
        c.memory.copy(detailsMap.at + 1024, c.slot(14) + 1024, 512);
    }
    void hideText() {  // 020BB1F0
        auto& c = console;
        std::memset(c.memory.at(details.at + 1024, 6144), 0, 6144);
        send(details, 1024, c.slot(4) + 1024, 6144);
        std::memset(c.memory.at(c.slot(14) + 1024, 512), 0, 512);
        above.control = 0x11F18, above.layers[0] = 0x2C1A;
        above.layers[2] &= 0xFFFC, above.layers[3] = uint16_t((above.layers[3] & 0xFFFC) | 1);
    }

    // --- The sprites
    Sprite* add(bool second, Pictures::Place p) {
        auto* s = sprites::addSprite(sprites, second ? 0x07000400 : 0x07000000, p.x, p.y, p.look, 0, spriteHost);
        if (!s) throw std::runtime_error("The status screen has too many sprites.");
        return s;
    }
    void wearSixth() {  // the picture of what is in the last place
        if (!equipment[5]) return;
        putPalette(0x7A0, console.memory.half(0x0206F080 + 2 * equipment[5]), 1, 14);
        putIcon(0x79A, console.memory.half(0x0206F11C + 2 * equipment[5]), 12, 0x020D2CF0);
    }
    void wear() {
        putPalette(0x7A0, console.memory.half(0x0206F080 + 2 * equipment[4]), 1, 15);
        putIcon(0x79A, console.memory.half(0x0206F11C + 2 * equipment[4]), 12, 0x020D2CE0);
        wearSixth();
    }
    void loadSprites() {
        auto& c = console;
        // 020BA7C4
        keep(notice, Console::need(c.localized, 0x68D));
        c.put(Console::need(c.localized, 0x68D), c.slot(13));
        back = add(true, Pictures::back[0]), add(true, Pictures::back[1]);
        if (answer != 1)
            for (const auto& p : Pictures::waiting) add(true, p);
        for (int i = 0; i < Pictures::slots; ++i) {
            add(true, Pictures::slash(i));
            add(true, Pictures::bar(i))->script = word(0x020DA99C + 4 * uint32_t(Pictures::barFrame(hp(i), maxHp(i))));
        }
        std::array<Sprite*, 8> portraits;
        for (int i = 0; i < Pictures::slots; ++i) portraits[unsigned(i)] = add(true, Pictures::portrait(i));
        for (unsigned i = 0; i < 3; ++i) putPalette(0x7A4, i, 3, 13 + i);
        putPalette(0x7A4, 3, 3, 11), putPalette(0x79F, 0, 3, 12);
        putIcon(0x799, 0, 13, word(portraitCells));
        for (int i = 1; i < Pictures::slots; ++i) {
            putIcon(0x79E, speciesTableRow(species(i)), 13, word(portraitCells + 4 * uint32_t(i)));
            portraits[unsigned(i)]->paletteFrom = 0xD000;
            portraits[unsigned(i)]->paletteTo = uint16_t(Pictures::portraitPalette(hp(i), traits(i).element) << 12);
        }
        for (int i = 0; i < Pictures::slots; ++i) {
            const auto now = Pictures::digits(hp(i), 3), most = Pictures::digits(maxHp(i), 3);
            for (unsigned k = 0; k < 3; ++k) add(true, Pictures::digit(i, k, now[k])), add(true, Pictures::digit(i, k + 4, most[k]));
            add(true, Pictures::separator(i));
        }
        // 020BA40C
        keep(icons[0], raw(0x5AD)), keep(icons[1], raw(0x5AE));
        if (answer == 1) showIcons(0);
        text = add(false, Pictures::details), text->flags |= 1, text->bytes27[4] = 129;
        for (unsigned i = 0; i < 3; ++i) player[i] = add(false, Pictures::playerSprites[i]);
        wear();
        for (unsigned i = 0; i < 8; ++i) child[i] = add(false, Pictures::childSprites[i]);
        for (unsigned i = 0; i < 7; ++i) grown[i] = add(false, Pictures::grownSprites[i]);
    }
    void showIcons(unsigned which) {
        console.put(raw(which ? 0x5B5 : 0x5B1), console.slot(1));
        console.memory.copy(icons[which].at, console.slot(12), icons[which].bytes);
    }
    // 020B9DA8, before the pen moves on
    void followSprites(int slot) {
        if (!slot && marked != rules->shownGear()) {  // 020BAE18
            marked = rules->shownGear();
            player[2]->script = 0x020D404C, player[2]->wait = 1;
            player[2]->x = 0, player[2]->y = Pictures::gearRow(marked) << 16;
        }
        if (pictured == slot) return;
        if (!slot) showIcons(0), wear();
        else {
            const auto t = traits(slot);
            if (!pictured) showIcons(1);
            putPalette(0x7A4, unsigned(Pictures::largePalette(hp(slot), t.element)), 1, 12);
            putIcon(0x79E, speciesTableRow(species(slot)), 12, 0x020D2CC0);
            if (slot == 1) {
                child[1]->script = Pictures::families[t.family], child[3]->script = Pictures::elements[t.element];
                for (unsigned i = 0; i < 4; ++i) child[4 + i]->script = Pictures::mark(t, i);
            } else {
                grown[2]->script = Pictures::elements[t.element];
                const auto own = row(slot);
                for (unsigned i = 0; i < 4; ++i) {
                    const auto rating = Pictures::rating(int8_t(own.data[70 + i]), i);
                    auto& s = *grown[3 + i];
                    s.script = rating.animation, s.flags |= 1, s.wait = 1, s.y = rating.y << 16;
                }
            }
        }
        pictured = slot;
    }
    void pause(int shown, int next) {  // 020B9A84
        const auto h = Pictures::hidden(shown, next, pictured, noted || rules->detailsVisible(), equipment[5]);
        const auto stop = [](Sprite* s, bool hidden) { if (hidden) s->flags |= 1; };
        stop(text, h.details);
        for (unsigned i = 0; i < 3; ++i) stop(player[i], h.player[i]);
        for (auto* s : child) stop(s, h.child);
        for (unsigned i = 0; i < 7; ++i) {
            stop(grown[i], i < 3 ? h.grown : h.ratings);
            if (i >= 3) grown[i]->bytes27[4] = h.ratingLayer;
        }
    }

    // --- The turning model
    void release() { for (auto& f : figures) release(f); }
    void release(Figure& f) {
        if (f.dress) world.release(*f.dress);
        f = {};
    }
    template <class Half>
    void open(Figure& f, Half&& half, unsigned color, unsigned texture = 0) {
        const auto m = Models::model(half, color);
        if (!m.file) return;
        f.model = world.actor(common(m.file));
        if (texture || m.texture) f.dress = world.textures(common(texture ? texture : m.texture)), ModelWorld::dress(*f.model, *f.dress);
        for (const auto& from : m.clips) {
            if (!from.file) continue;
            const auto data = raw(from.file);
            auto& clip = f.clips.emplace_back();
            clip.file.assign(data.data, data.data + data.size);
            clip.time = ModelWorld::timeOf(clip.file);
            clip.track.present = clip.track.playing = clip.track.loop = true, clip.track.speed = Models::clipSpeed;
            clip.track.start(ModelWorld::bind(*f.model, clip.file, unsigned(std::max<int>(from.bone, 0))));
        }
    }
    void openRow(Figure& f, uint32_t at, unsigned color, unsigned texture = 0) {
        if (at) open(f, [this, at](unsigned i) { return console.memory.half(at + i); }, color, texture);
    }
    void showPlayer(int glove) {  // 020B9A08
        release();
        openRow(figures[0], Models::playerRow, 0, Models::armorTextures[look(3)]);
        showGlove(glove, false);
    }
    unsigned look(unsigned place) const { return Models::look(item(place).word(76)); }
    void showGlove(int glove, bool keepsTime) {  // 020B9754
        auto& f = figures[1];
        release(f);
        openRow(f, word(Models::gloveRows[unsigned(glove)] + 4 * look(unsigned(glove))), 0);
        if (keepsTime && !f.clips.empty() && !figures[0].clips.empty()) f.clips[0].track.frame = figures[0].clips[0].track.frame;
    }
    void showSpectrobe(int slot) {  // 020B99C0
        release();
        const uint32_t at = word(0x020837F4 + 4 * speciesTableRow(species(slot)));
        const uint8_t flags = save.state[record(slot) + 18];
        const unsigned color = save.state[record(slot) + 16];
        openRow(figures[0], at, color), openRow(figures[1], word(at + Models::partRow(flags)), color);
        for (auto& f : figures)
            f.scale = Models::scale(int32_t(word(0x0206F1DC + 4 * speciesTableRow(species(slot))))), f.position = {0, Models::y, Models::z};
    }
    void drawModels(bool changes) {
        if (!rules->modelVisible() && !changes) return release();
        if (figures[0].model) figures[0].yaw = uint16_t(figures[0].yaw - Models::turn), figures[1].yaw = figures[0].yaw;
        for (auto& f : figures)
            for (auto& clip : f.clips) clip.track.advance();
        for (unsigned i = 2; i-- > 0;) {  // The library puts a new model before the others.
            auto& f = figures[i];
            if (!f.model) continue;
            for (auto& clip : f.clips) f.model->animation.*clip.time = clip.track.frame;
            world.placeUnderCamera({f.scale, f.scale, f.scale}, title::Rotation::axis(world.angles, 1, f.yaw), f.position);
            world.drawPosed(*f.model);
        }
    }
};

} // namespace app
