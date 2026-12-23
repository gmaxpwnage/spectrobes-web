// The menu of the ship's lab in the app (Seq_Labo, overlay 6, 020ABFDC and 020AC890): a wall of blocks with a ring of entries
// on the lower screen, a map of the places on the upper one. The Mobile's menu (Seq_Mobile, 020B23C8 and 020B2A5C) is a copy
// of the same code with other files, and without the storage. The rules are in game/lab/lab_menu.hpp.
#pragma once

#include "../save/backup_display.hpp"
#include "../graphics/brightness.hpp"
#include "lab_menu_pictures.hpp"
#include "../save/storage_order.hpp"
#include "../title/menu_input.hpp"
#include "../title/model_view.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class LabScreen : public Screen {
public:
    // What the two copies have of their own: files, and places in the overlay
    struct Kind {
        const MenuPages& pages;
        const LabMenuPictures::Labels& labels;
        const LabMenuPictures::Sprites& looks;
        bool stores;                      // the storage is loaded on the way in and saved on the way out
        uint32_t last;                    // in the state: the number of the entry of last time
        std::array<uint16_t, 4> below, above;  // layers
        uint32_t control;
        int far;                          // where the ring comes from
        int lit;                          // the last frame of a cover's glow
        uint32_t color, numbers, texts, messages, blocks, glows, shapes, waysBack, labelSprites, labelLooks;
        uint32_t textAt;                  // in the hints, for the tiles of a text
        uint16_t textX;
        uint32_t nameLook, placeLook, chosenMarker, chosenName, closedMarker, closedName;  // sprites and scripts
        unsigned mapColors, hintColors, hints, panelMap, hintsMap, mapTiles, mapA, mapB;
        unsigned labelColors, labelTiles, names, nameColors, nameTiles, places;
        unsigned wall, front, frontMoves, frontGlow, wallGlow, rimColors, rim, rimMoves, rimGlow, side, sideColors, sideMoves, backdrop, backdropMoves;
    };
    static constexpr Kind lab{labPages, LabMenuPictures::lab, LabMenuPictures::labSprites, true, 0x1112,
        {1, 0x2018, 0xE21A, 0x211B}, {0x2408, 0x200A, 0xE609, 0x220B}, 0x10B18, -286720, 24576,
        0x020D9A60, 0x020D9C60, 0x020D9E14, 0x020D9D9C, 0x020D9D60, 0x020D9DD8, 0x020D1554, 0x020D9A70, 0x020D9BE0, 0x020D9BF4,
        12288, 6, 0x020D0EF4, 0x020D0E64, 0x020D1378, 0x020D14DC, 0x020D1074, 0x020D0FA4,
        0x612, 0x614, 0x610, 0x625, 0x623, 0x616, 0x624, 0x626, 0x613, 0x695, 0x697, 0x615, 0x696, 0x698,
        0x60C, 0x60B, 0x602, 0x604, 0x605, 0x609, 0x60E, 0x603, 0x607, 0x60F, 0x60A, 0x608, 0x60D, 0x606};
    static constexpr Kind mobile{mobilePages, LabMenuPictures::mobile, LabMenuPictures::mobileSprites, false, 0x1110,
        {1, 0x2010, 0xE619, 0x211B}, {0x2A10, 0x200A, 0xE609, 0x220B}, 0x10B08, -225280, 32768,
        0x020D9EAC, 0x020D9FEC, 0x020DA128, 0x020DA04C, 0x020DA0D8, 0x020DA100, 0x020D2344, 0x020D9EB8, 0x020D9FC4, 0x020DA000,
        32768, 7, 0x020D1F80, 0x020D1FB0, 0x020D21E0, 0x020D22F4, 0x020D2070, 0x020D2000,
        0x62B, 0x62A, 0x628, 0x630, 0x62F, 0x62E, 0x63D, 0x63E, 0x62C, 0x699, 0x69B, 0x62D, 0x69A, 0x69C,
        0x648, 0x649, 0x63F, 0x642, 0x641, 0x646, 0x64B, 0x640, 0x644, 0x64C, 0x647, 0x645, 0x64A, 0x643};

    LabScreen(Console& c, Storage& s, const Kind& which = lab)
        : console(c), save(s), kind(which), world((c.begin(6), c), 0x20000, 0x8000), sprites(64), spriteHost(c.spriteHost()) {
        // 020AC730. The main part of the display is below.
        below.control = kind.control, below.layers = kind.below;
        above.control = 0x11810, above.layers = kind.above;
        below.blend = 0x1F45, below.blendAlpha = 0x060A;
        above.blend = 0x1F46, above.blendAlpha = 0x0808;
        below.brightness = above.brightness = 0x401F;
        c.placeLayers(below, above);
        world.display.control = 0x19, world.display.clearColor = 0x2100 | 63u << 24;
        for (unsigned slot : {2u, 0u}) c.memory.copy(kind.color, c.slot(slot), 2);
        world.surroundings.lights[0].direction = {0, 0, -4096}, world.surroundings.lights[1].direction = {0, 4096, 4096};
        world.surroundings.lights[2].direction = {4096, 0, 0}, world.surroundings.lights[3].direction = {-4096, 0, 0};
        for (int i = 0; i < 4; ++i) world.view.projection[i][i] = 4096, world.view.view[i][i % 3] = i < 3 ? 4096 : 0;  // until the ring comes
        world.view.viewport = {0, 0, 255, 191};
        block = world.actor(common(kind.wall));
        hidden.fill(false);

        // 020ABFDC: the entry that the player took last. Coming back from outside, the ring rises from below.
        int last = int16_t(save.half(kind.last));
        fromFar = last > 1000;
        if (fromFar) last -= 1000;
        int page = 0, turns = 1;
        int entries = 0;
        for (const auto& p : kind.pages.pages) entries += p.count;
        if (last > 0 && last <= entries) {
            while (last > kind.pages.pages[unsigned(page)].count) last -= kind.pages.pages[unsigned(page++)].count;
            turns = last;
        }
        menu.emplace(kind.pages, page, turns);
        tasks = {Task::fadeOut, Task::choose, Task::fadeIn, Task::wait};
        if (kind.stores && save.session.boxes.empty()) save.session.beginLoad(), tasks.push_back(Task::load);
        else map = panel = ring = Step::load;
        if (kind.stores && s.half(0x1112) == 2) c.sounds().stop(0);  // 020AC220
        c.sound(0, 2);
        console.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        const auto wasRing = menu->ring();
        const int wasPage = menu->page(), wasMarked = menu->marked();
        const bool described = menu->described().has_value();
        // The menu begins in the frame that shows the map.
        const bool runs = map == Step::open || map == Step::runs;
        runTasks(in);
        if (runs && wasRing != LabMenu::Ring::closed) {
            struct Voice { Console& console; void sound(int number) { console.sound(1, unsigned(number)); } } voice{console};
            menu->update(menuInput(in, wasRing), voice);
            if (menu->described().has_value() != described)
                describe(described ? 0 : console.memory.word(kind.texts + 20 * uint32_t(wasPage) + 4 * uint32_t(*menu->described())));
        }
        const bool stays = runs && wasRing != LabMenu::Ring::closed;

        runMap(stays, wasPage, wasMarked);
        runPanel(stays, wasPage), pauseSprites();
        drawWall(in);
        const bool over = !runRing(stays, wasPage, wasMarked);
        if (leaves) leaves = false, write(1), tasks.back() = Task::save;
        if (fails) fails = false, write(errorText()), tasks.push_back(Task::failed);
        console.runSprites(sprites, spriteHost);
        world.send(0x50, {1});
        console.blank();
        if (over) finish();
        return !over;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? above : below; }
    bool mainBelow() const override { return true; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    const LabMenu& rules() const { return *menu; }

    // Where the player goes, once the scene is over (020D9E50)
    // The lists show the player's Spectrobes in one of three ways (Seq_SpeNameSel in overlay 7).
    enum class Way { field, incubator, team, awakening, lists, book, items, status, equipment, wireless };
    struct Choice { Way way; int argument; };
    Choice choice() const {
        const int entry = menu->chosen();
        if (entry == LabMenu::wayBack) return {Way::field, 0};
        if (!kind.stores) {  // 020DA088 and 020DA0B0
            if (menu->page()) return {entry == 1 ? Way::equipment : Way::wireless, 0};
            return {entry == 4 ? Way::status : Way::items, entry == 3};
        }
        if (menu->page() == 0) return {entry == 1 ? Way::incubator : entry == 2 ? Way::team : Way::awakening, 0};
        if (entry == 4) return {Way::book, 0};
        return {Way::lists, entry - 1};
    }

private:
    enum class Task { fadeOut, choose, fadeIn, wait, load, save, saved, failed };
    // What the map, the labels and the ring do before the menu begins
    enum class Step { none, load, second, ready, sprites, places, arrival, open, slides, stands, runs, gone };
    using Triple = title::Triple;
    static constexpr int resting = -36864, reach = 46080, speed = 4915;  // of the camera
    static constexpr int full = LabMenu::fullSize, fullBackdrop = 1187, turnedUp = 0x3FFC;

    struct Clip {
        std::vector<uint8_t> file;
        AnimationTrack track;
        void run(int by) { track.speed = by, track.playing = true; }
    };
    struct Part {
        std::unique_ptr<ModelWorld::Actor> model;
        Clip first, second;  // of the joints, and of the colors or the textures
        Triple scale{}, position{};
        uint16_t yaw = 0, roll = 0;
        bool shown = true;
    };

    Console& console;
    Storage& save;
    const Kind& kind;
    ModelWorld world;
    std::vector<sprites::Sprite> sprites;
    sprites::Host spriteHost;
    ScreenRegisters below, above;  // the main part and the second one
    std::optional<LabMenu> menu;
    std::vector<Task> tasks;
    Step map = Step::none, panel = Step::none, ring = Step::none;
    bool fromFar = false, leaves = false, fails = false, failed = false, saveFailed = false;
    int answer = 0;
    unsigned errorPage = 0;

    // The wall and the ring
    std::unique_ptr<ModelWorld::Actor> block;
    std::array<bool, 25> hidden{};
    std::array<Part, 5> covers, rims;
    std::array<Part, 2> sides;
    Part backdrop;
    std::unique_ptr<ModelWorld::Dress> rimColors;
    std::array<std::unique_ptr<ModelWorld::Dress>, 2> sideColors;
    bool coversFirst = false;  // in the list of the library
    int lastMarked = 0;

    // Pictures and texts
    uint32_t hints = 0, notices = 0, hintsSize = 0;
    Bytes names, places;  // the sheets with the names of the entries, for each screen
    std::vector<uint8_t> shapes[12];
    MenuBackdrop picture;
    LabMenuPictures::Arrows arrows;
    LabMenuPictures::Signs signs;
    int shownPage = 0;
    unsigned blinks = 0;
    bool blinked = false;
    std::array<sprites::Sprite*, 5> labels{}, bar{};
    sprites::Sprite *marker = nullptr, *cursor = nullptr, *back = nullptr, *name = nullptr, *nameFrame = nullptr, *left = nullptr, *right = nullptr,
                    *lowerSign = nullptr, *upperSign = nullptr, *title = nullptr;
    sprites::Sprite *heading = nullptr, *window = nullptr, *shade = nullptr, *caption = nullptr, *warning = nullptr;  // of the notices

    std::vector<uint8_t> common(unsigned file) const {  // 0201DB2C
        const auto data = Console::need(console.common, file);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    std::vector<uint8_t> raw(unsigned file) const {
        const auto data = Console::need(console.common, file);
        return {data.data, data.data + data.size};
    }
    sprites::Sprite* add(bool second, int x, int y, uint32_t sprite) {
        auto* s = sprites::addSprite(sprites, second ? 0x07000400 : 0x07000000, x, int16_t(y), sprite, 0, spriteHost);
        if (!s) throw std::runtime_error("The lab has too many sprites.");
        return s;
    }

    // --- What waits for its turn
    void runTasks(const Input& in) {
        using save_file::Job;
        switch (tasks.back()) {
            case Task::fadeOut:
                if (!fadeScreens(below.brightness, above.brightness, 31)) break;
                map = panel = ring = Step::gone;
                break;
            case Task::fadeIn:
                if (fadeScreens(below.brightness, above.brightness, 0)) tasks.pop_back();
                break;
            case Task::load:  // 020AC424
                answer = save.poll(Job::readBoxes);
                if (!answer) break;
                map = panel = Step::load;
                tasks.pop_back();
                if (answer == 1) ring = Step::load, takeTeam();
                else tasks.pop_back();
                break;
            case Task::save:  // 020AD1E4
                answer = save.poll(Job::saveAll);
                if (!answer) { showBar(); break; }
                save.session.boxes.clear();
                write(0);
                tasks.pop_back();
                if (answer == 1) tasks.push_back(Task::saved), console.sound(1, 8);
                else fails = failed = saveFailed = true;
                break;
            case Task::saved: tasks.pop_back(); break;
            case Task::failed:  // 020AD400. The game goes no further.
                if (!in.pressed && !(in.newKeys & Input::a)) break;
                if (errorPage + 1 < errorPages()) ++errorPage, write(errorText());
                break;
            default: break;
        }
    }
    unsigned errorPages() const { return answer == 3 ? 2 : 1; }                 // 020D9AB4
    unsigned errorText() const { return (answer == 3 ? 4 : saveFailed ? 6 : 2) + errorPage; }    // 020D9B08

    // 020AC4C4: the Spectrobes of the team have changed since they were stored.
    void takeTeam() {
        auto& boxes = save.session.boxes;
        unsigned next = 0;
        for (unsigned i = 0; i < 256; ++i) {
            const uint8_t place = boxes[64 * i + 0x13];
            if (place < 1 || place > 7) continue;
            while (next < 7 && !save.half(0x1124 + 64 * next)) ++next;
            if (next < 7) std::copy_n(&save.state[0x1124 + 64 * next], 64, &boxes[64 * i]);
            ++next;
        }
        std::array<SpectrobeRecord, 256> all;
        std::memcpy(all.data(), boxes.data(), sizeof all);
        storage_order::sortStorage(all, storage_order::Order::family);
        std::memcpy(boxes.data(), all.data(), sizeof all);
    }
    // 020AC9C0 and the end of 020AE540
    void storeTeam() {
        const SpectrobeRecord nobody;
        const auto& boxes = save.session.boxes;
        for (unsigned i = 0; i < 7; ++i) std::memcpy(&save.state[0x1124 + 64 * i], &nobody, 64);
        for (unsigned i = 0; i < 256; ++i)
            if (const uint8_t place = boxes[64 * i + 0x13]; place >= 1 && place <= 7)
                std::copy_n(&boxes[64 * i], 64, &save.state[0x1124 + 64 * (place - 1)]);
        save.session.beginSave(boxes.data(), 0x80, 1);
        leaves = true;
        for (auto** s : {&back, &nameFrame, &name, &left, &right, &marker, &cursor, &lowerSign, &upperSign})
            if (*s) (*s)->flags |= 2, *s = nullptr;
    }
    // The end of 020AC890
    void finish() {
        const int entry = menu->chosen();
        const uint16_t number = console.memory.half(kind.numbers + 10 * uint32_t(menu->page()) + 2 * uint32_t(lastMarked));
        save.setHalf(kind.last, number + (entry == LabMenu::wayBack ? 1000 : 0));
    }

    LabMenu::Input menuInput(const Input& in, LabMenu::Ring state) const {
        LabMenu::Input out;
        out.pen = {in.x, in.y}, out.pressed = in.pressed, out.released = in.released;
        out.confirm = in.newKeys & Input::a, out.cancel = in.newKeys & Input::b;
        out.left = in.keys & Input::left, out.right = in.keys & Input::right;
        if (in.pressed && state == LabMenu::Ring::ready)
            for (int i = 1; i <= kind.pages.pages[unsigned(menu->page())].count; ++i) {
                const auto& p = covers[unsigned(i)].position;
                if (title::hitsSlot(world.view, {p[0], p[1], p[2]}, {4096, 4096, 4096}, {in.x, in.y})) out.entries |= 1u << i;
            }
        return out;
    }

    // --- The texts (020AD578)
    void text(uint32_t buffer, unsigned slot, unsigned number, uint16_t x, uint16_t y, uint32_t at, uint32_t size) {
        std::memset(console.memory.at(buffer + at, size), 0, size);
        if (number) {
            screens::ScreenHost::Text t;
            t.columns = 32, t.rows = 6, t.x = x, t.y = y;
            console.write(buffer + at, console.message(console.memory.word(kind.messages + 4 * number)), t);
        }
        console.queue.push_back({buffer + at, console.slot(slot) + at, size});
    }
    void describe(unsigned number) { text(hints, 11, number, kind.textX, 4, kind.textAt, 6016); }
    void write(unsigned number) { text(notices, 7, number, 1, 1, 16384, 5888); }
    void showBar() {
        SaveProgress progress;
        progress.update(save.session.written, save.session.total, 136);
        for (unsigned i = 0; i < bar.size(); ++i) {
            const auto& piece = progress.pieces[i];
            bar[i]->x = piece.x << 16;
            if (piece.restart) bar[i]->script = console.memory.word(0x020D9CA0 + 4 * unsigned(piece.script)), bar[i]->wait = 1;
        }
    }

    // --- The map above and the pictures behind the ring (020B15CC)
    void runMap(bool menuRuns, int page, int marked) {
        auto& c = console;
        switch (map) {
            case Step::load: {  // 020B1EB4
                c.loadPacked(kind.mapColors, 0);
                if (!kind.stores) c.loadPacked(0x629, 7), c.loadPacked(kind.panelMap, 17);
                else {
                    const auto frame = Console::need(c.common, 0x611);
                    notices = c.memory.allocate(uint32_t(frame.size) + 2048);
                    c.put(frame, notices);
                    c.queue.push_back({notices, c.slot(7), uint32_t(frame.size)});
                }
                c.loadPacked(kind.hintColors, 2);
                const auto page = common(kind.hints);
                hintsSize = uint32_t(page.size());
                hints = c.memory.allocate(hintsSize + 2048);
                c.memory.write(hints, page.data(), hintsSize);
                describe(0);
                c.queue.push_back({hints, c.slot(11), hintsSize});
                c.text.ink = 4;
                if (kind.stores) c.loadPacked(0x627, 15), c.textPalette(0, 0, 0), c.textPalette(0, 2, 2);
                else c.loadPacked(kind.hintsMap, 21), c.textPalette(0, 2, 8);
                c.text.spacing[0] = 2;
                map = kind.stores ? Step::second : Step::none;
                break;
            }
            case Step::second:  // 020B1E2C
                c.loadPacked(kind.panelMap, 17), c.loadPacked(kind.hintsMap, 21);
                map = Step::none;
                break;
            case Step::arrival:
                if (ring == Step::stands) map = Step::open;
                break;
            case Step::open: {  // 020B1CB0
                below.control = 0x10B08, above.control = 0x11F10;
                c.put(Console::need(c.common, kind.mapTiles), c.slot(18));
                c.loadPacked(kind.mapA, 20), c.loadPacked(kind.mapB, 16);
                for (uint32_t i = 0; i < 12; ++i) shapes[i] = raw(c.memory.word(kind.shapes + 4 * i));
                scroll();
                c.memory.write(c.slot(19), shapes[0].data(), uint32_t(shapes[0].size()));
                map = Step::runs, panel = Step::sprites;
                break;
            }
            case Step::runs: {
                picture.update(kind.pages.pages[unsigned(page)].place[unsigned(marked)], menu->marks().way);
                if (menuRuns) scroll();
                drawShape();
                break;
            }
            default: break;
        }
    }
    void scroll() {
        const auto at = menu->scroll();
        above.offsets[4] = uint16_t(at.x), above.offsets[5] = uint16_t(at.y);
        below.offsets[4] = uint16_t(at.x), below.offsets[5] = uint16_t(at.y - 64);
    }
    void drawShape() {
        std::array<uint16_t, 1024> from{}, shown{};
        const auto& file = shapes[picture.picture()];
        std::memcpy(from.data(), file.data(), std::min(file.size(), sizeof from));
        picture.draw(from.data(), shown.data());
        console.memory.write(console.slot(19), reinterpret_cast<const uint8_t*>(shown.data()), sizeof shown);
    }

    // --- The labels, the marker and the buttons (020B0078)
    void cut(bool second, uint32_t look, const Bytes& sheet, unsigned offset) {
        uint8_t tiles[2048];
        LabMenuPictures::cut(sheet.data, offset, tiles);
        console.memory.write((second ? 0x06600000 : 0x06400000) + 32 * (console.memory.half(look + 6) & 0x3FF), tiles, sizeof tiles);
    }
    void labelMarked(int page, int entry) {
        cut(true, kind.nameLook, names, LabMenuPictures::placeOffset(kind.labels, page, entry, true));
        cut(false, kind.placeLook, places, LabMenuPictures::nameOffset(kind.labels, page, entry));
    }
    LabMenu::Point placeOf(int page, int entry) const { return LabMenu::placeOnMap(kind.pages.pages[unsigned(page)].place[unsigned(entry)]); }
    static void put(sprites::Sprite& s, LabMenu::Point p) { s.x = p.x * 65536, s.y = p.y * 65536; }
    static void hide(sprites::Sprite& s) { s.y = 256 << 16; }
    void labelPlaces(int page) {  // 020B1270
        for (uint32_t i = 0; i < 5; ++i) {
            if (kind.pages.pages[unsigned(page)].place[i] == MenuPage::nowhere) { hide(*labels[i]); continue; }
            cut(true, console.memory.word(kind.labelLooks + 4 * i), names, LabMenuPictures::placeOffset(kind.labels, page, int(i), false));
            put(*labels[i], placeOf(page, int(i)));
        }
    }

    // 020B00D8: what is not needed now stands still, unseen.
    void pauseSprites() {
        const bool saving = tasks.back() == Task::save;
        const auto pause = [](sprites::Sprite* s, bool shown) { if (s && !shown) s->flags |= 1; };
        pause(title, menu->described().has_value());
        for (auto* s : {window, caption, bar[0], bar[1], bar[2], bar[3], bar[4]}) pause(s, saving && !failed);
        for (auto* s : {shade, heading}) pause(s, saving || failed);
        pause(warning, failed);
    }

    void runPanel(bool menuRuns, int page) {
        const auto& looks = kind.looks;
        switch (panel) {
            case Step::load: {  // 020B0FDC
                auto& c = console;
                c.loadPacked(kind.labelColors, 3), c.put(Console::need(c.localized, kind.labelTiles), c.slot(13));
                names = Console::need(c.localized, kind.names);
                c.loadPacked(kind.nameColors, 1), c.put(Console::need(c.localized, kind.nameTiles), c.slot(12));
                places = Console::need(c.localized, kind.places);
                panel = Step::ready;
                if (!kind.stores) break;
                heading = add(false, 128, 96, save.word(0x1C60) >= 2 ? 0x020D9B68 : 0x020D9B50);
                window = add(false, 128, 96, 0x020D9B2C);
                shade = add(false, 128, 96, 0x020D9A84), shade->bytes27[4] = 129;
                for (auto*& s : bar) s = add(false, 512, 120, 0x020D9AC0);
                caption = add(false, 80, 120, 0x020D9B5C), warning = add(false, 128, 96, 0x020D9B44);
                break;
            }
            case Step::ready:  // 020B01E0
                if (tasks.back() != (kind.stores ? Task::choose : Task::fadeIn)) break;
                if (answer == 2 || answer == 3) below.control = (below.control & ~0x1F00u) | 0x1B00, fails = failed = true, panel = Step::none;
                else panel = Step::second;
                break;
            case Step::second:  // 020B0EA8
                if (fromFar)
                    for (int i = 0; i < 5; ++i) {
                        const auto at = placeOf(page, i);
                        labels[unsigned(i)] = add(true, at.x, at.y, looks.place);
                        if (kind.pages.pages[unsigned(page)].place[unsigned(i)] == MenuPage::nowhere) hide(*labels[unsigned(i)]);
                    }
                lowerSign = add(true, 256, LabMenuPictures::signY, looks.lowerSign), upperSign = add(false, 256, LabMenuPictures::signY, looks.upperSign);
                shownPage = page;
                panel = Step::places;
                break;
            case Step::places:  // 020B0B50
                if (fromFar) {
                    if (labels[0]->wait < 44) break;
                    for (auto* s : labels) s->flags |= 2;
                }
                for (uint32_t i = 0; i < 5; ++i) labels[i] = add(true, 0, 0, console.memory.word(kind.labelSprites + 4 * i));
                labelPlaces(page);
                panel = Step::none, map = Step::arrival;
                break;
            case Step::sprites: {  // 020B0C78
                below.control = 0x11F18;
                const auto middle = LabMenu::placeOnMap(0);
                title = add(true, looks.title.x, looks.title.y, looks.title.look);
                marker = add(true, middle.x, middle.y, looks.marker), cursor = add(true, middle.x, middle.y, looks.cursor);
                back = add(false, looks.panels[0].x, looks.panels[0].y, looks.panels[0].look);
                if (looks.panels[1].look) add(false, looks.panels[1].x, looks.panels[1].y, looks.panels[1].look);
                name = add(false, LabMenuPictures::nameX, LabMenuPictures::nameY, looks.name);
                nameFrame = add(false, LabMenuPictures::nameX, LabMenuPictures::nameY, looks.nameFrame);
                left = add(false, LabMenuPictures::Arrows::left, LabMenuPictures::Arrows::top, looks.leftArrow);
                right = add(false, LabMenuPictures::Arrows::right, LabMenuPictures::Arrows::top, looks.rightArrow);
                labelMarked(page, 0);
                panel = Step::runs;
                break;
            }
            case Step::runs:
                if (menuRuns) runLabels(page);
                break;
            default: break;
        }
        if (!kind.stores && lowerSign) {  // 020B61D8
            signs.update();
            lowerSign->x = upperSign->x = signs.x() * 65536;
        }
        if (!left) return;
        const auto& marks = menu->marks();
        arrows.update();  // 020B0734
        left->x = arrows.leftX() * 65536, right->x = arrows.rightX() * 65536;
        if ((menuRuns ? marks.turning : menu->turning()) || !menu->marked()) left->flags |= 1, right->flags |= 1;
        if (marks.blinks && (menuRuns || (back && !blinked))) {  // 020B02A4. The Mobile's goes on when the ring is gone.
            if (blinks > 10) back->script = console.memory.word(kind.waysBack), back->wait = 1, blinks = 0, blinked = !menuRuns;
            else if (back->wait == 1) back->script = console.memory.word(kind.waysBack + 4 * (blinks++ % 2));
        }
    }

    void runLabels(int page) {
        using Panel = LabMenu::Panel;
        const auto& marks = menu->marks();
        if (marks.chooses) {  // 020AD3A0
            marker->wait = name->wait = 4;
            marker->script = kind.chosenMarker, name->script = kind.chosenName;
        }
        const int marked = menu->marked();
        if (marks.panel == Panel::showing) {  // 020B04CC
            if (shownPage != page) {
                put(*marker, placeOf(page, marked));
                name->y = LabMenuPictures::nameY << 16;
                labelMarked(page, marked), labelPlaces(page);
                shownPage = page;
            }
            if (menu->panelStep() == Panel::starting) hide(*marker), hide(*name);
            if (marks.pressed) name->cell = console.memory.word(kind.chosenName + 12), name->wait = 2;
        } else if (marks.panel == Panel::moving) {  // 020B082C
            put(*cursor, menu->marker());
            if (menu->panelStep() == Panel::showing) {
                put(*marker, placeOf(page, marked));
                name->y = LabMenuPictures::nameY << 16;
                labelMarked(page, marked);
            }
        } else if (marks.closes) {  // 020B03FC
            marker->wait = name->wait = 4;
            marker->script = kind.closedMarker, name->script = kind.closedName;
            hide(*marker), hide(*name);
        }
    }

    // --- The wall of blocks (020966F8)
    static constexpr int columns = 5, rows = 5, blockWidth = 12288;
    int entryBlock(int page, int entry) const { return int(console.memory.word(kind.blocks + 20 * uint32_t(page) + 4 * uint32_t(entry))); }
    Vector3 wallEye = world.camera.eye;  // the wall was made for this place of the camera (02095EA0)
    Triple blockAt(int number) const {
        const auto& eye = wallEye;
        const int row = number / columns, column = number % columns;
        return {column * blockWidth - 24576 + eye.x, 18022 - int(row * 9011.2) + eye.y, eye.z - 38912};
    }
    static constexpr Triple blockSize{1116, 818, 1116};
    Triple lastBlock{};
    bool ringDrawn = true;
    void drawWall(const Input& in) {
        world.clear(), world.clearMatrices();
        // 020975F4: the block under the pen goes back.
        int pressed = -1;
        for (int i = 0; in.touching && pressed < 0 && i < columns * rows; ++i) {
            const auto at = blockAt(i);
            if (title::hitsSlot(world.view, {at[0], at[1], at[2]}, {6144, -4505, 0}, {in.x, in.y})) pressed = i;
        }
        world.send(0x32, {0x20080000}), world.send(0x33, {0x7FFF});
        if (ringDrawn) world.placeOrigin();
        else world.place(blockSize, ModelWorld::unit, lastBlock);  // The library still holds the block that was drawn last.
        ringDrawn = false;
        for (int i = 0; i < columns * rows; ++i) {
            if (hidden[unsigned(i)]) continue;
            const int row = i / columns, column = i % columns;
            int depth = -((5 - row) * 4096) / 40;
            depth = std::min(depth, -((7 - column) * 4096) / 40);
            auto at = blockAt(i);
            at[2] += depth + 512 - (i == pressed ? 4096 : 0);
            world.place(blockSize, ModelWorld::unit, lastBlock = at);
            world.draw(*block);
        }
    }

    // --- The ring (020ADAB4)
    bool valid(int page, int entry) const { return entryBlock(page, entry) >= 0; }
    int glowOf(int page, int entry) const { return int(console.memory.word(kind.glows + 20 * uint32_t(page) + 4 * uint32_t(entry))); }
    void attach(Part& part, bool second, std::vector<uint8_t> file, int by, bool loop, bool playing) {
        auto& clip = second ? part.second : part.first;
        clip.file = std::move(file);
        clip.track = {};
        clip.track.present = true, clip.track.playing = playing, clip.track.loop = loop, clip.track.speed = by;
        clip.track.start(ModelWorld::bind(*part.model, clip.file));
    }
    // 020AFEEC. A closed cover looks like a block of the wall.
    void cover(int page, int entry, bool open) {
        auto& p = covers[unsigned(entry)];
        p.model = world.actor(open ? common(kind.front) : common(kind.wall));
        attach(p, false, common(kind.frontMoves), 1024, false, false);
        attach(p, true, open ? common(kind.frontGlow) : common(kind.wallGlow), 1024, false, false);
        // The place of a missing entry comes from before the list of blocks. The original shows that cover, far away.
        p.position = valid(page, entry) ? blockAt(entryBlock(page, entry)) : entryBlock(page, entry) == -1 ? Triple{0, 0, 0x40400000} : Triple{-15, 0, 2};
        p.shown = true;
    }
    void loadRing(int page) {  // 020AF380
        backdrop.model = world.actor(common(kind.backdrop));
        attach(backdrop, true, common(kind.backdropMoves), -8192, false, true);
        backdrop.position = {0, 0, 12288};
        wallEye = {0, 0, 40960};
        for (int i = 0; i < 5; ++i) {
            covers[unsigned(i)].scale = {1116, 1116, 818};
            cover(page, i, false);
        }
        rimColors = world.textures(common(kind.rimColors));
        for (unsigned i = 0; i < 5; ++i) {
            auto& p = rims[i];
            p.model = world.actor(common(kind.rim)), ModelWorld::dress(*p.model, *rimColors);
            attach(p, false, common(kind.rimMoves), 2048, true, true), attach(p, true, common(kind.rimGlow), 0, false, false);
            p.scale = {1116, 1116, 818}, p.position = covers[i].position;
        }
        for (unsigned i = 0; i < 2; ++i) {
            auto& p = sides[i];
            p.model = world.actor(common(kind.side));
            sideColors[i] = world.textures(common(kind.sideColors)), ModelWorld::dress(*p.model, *sideColors[i]);
            attach(p, true, common(kind.sideMoves), 2048, true, true);
            p.scale = {0x7AE, 0x7AE, 0x7AE}, p.position = {i ? 20480 : -20480, -4096, 0x3199};
            p.yaw = i ? 0x7FF8 : 0, p.roll = uint16_t((10 - 20 * int(i)) * 182);
        }
        show(page, false, true);
        auto& camera = world.camera;
        camera.orbit = {0, 0, 0, 0x3000}, camera.eye = {0, 0, 40960}, camera.target = {0, 0, 0};
        world.aim();
        look(resting + (fromFar ? kind.far : 40960));
        ring = Step::slides;
    }
    void look(int y) { world.camera.eye.y = y, world.camera.target.y = y + reach; }
    // 020AE7EC: either the blocks of the wall or the entries that stand in for them
    void show(int page, bool entries, bool wall) {
        for (int i = 0; i < 5; ++i) {
            const bool there = valid(page, i);
            covers[unsigned(i)].shown = rims[unsigned(i)].shown = there && entries;
            if (there) hidden[unsigned(entryBlock(page, i))] = !wall;
        }
    }
    void layOut(int page) {  // 020AFCA0
        for (int i = 0; i < 5; ++i) {
            if (!valid(page, i)) continue;
            auto &a = covers[unsigned(i)], &b = rims[unsigned(i)];
            a.position = b.position = blockAt(entryBlock(page, i));
            a.position[2] = b.position[2] = 0;
            a.first.track.playing = false, a.first.track.frame = 0;
        }
    }
    void placeAround(Part& part, int entry) {
        const auto* pair = world.angles.sinCos + (menu->angle(entry) >> 4) * 2;
        part.position = {int(int64_t(0x3E66) * pair[1] >> 12), int(int64_t(0x3E66) * pair[0] >> 12), full - 2354 * menu->pushDepth(entry)};
    }

    // Returns false once everything is gone.
    bool runRing(bool menuRuns, int page, int marked) {
        using Ring = LabMenu::Ring;
        bool around = false;
        switch (ring) {
            case Step::load:
                loadRing(page);
                tasks.erase(std::remove(tasks.begin(), tasks.end(), Task::wait), tasks.end());
                break;
            case Step::slides: {  // 020AE1A0
                auto& eye = world.camera.eye;
                look(eye.y + (fromFar ? speed : -speed));
                if (fromFar ? eye.y >= resting : eye.y <= resting) {
                    look(resting), eye.x = 1;
                    show(page, true, false);
                    ring = Step::stands;
                }
                world.aim();
                break;
            }
            case Step::stands:
                if (menuRuns) around = moveRing(page, marked);
                break;
            case Step::gone: return false;
            default: return true;
        }
        auto& time = backdrop.second.track.frame;
        time = std::max(time, 8192);
        for (auto* set : {&covers, &rims})
            for (auto& p : *set) advance(p);
        for (auto& p : sides) advance(p);
        advance(backdrop);
        if (around) drawAround(menu->ring() == Ring::closed ? page : menu->page());
        else drawAll();
        ringDrawn = true;
        return true;
    }
    static void advance(Part& p) { p.first.track.advance(), p.second.track.advance(); }

    // One frame of the menu's ring. True while its entries stand in front of the wall.
    bool moveRing(int page, int marked) {
        using Ring = LabMenu::Ring;
        const auto& marks = menu->marks();
        if (marks.turns) backdrop.second.track.speed = -8192, lastMarked = marked;
        switch (marks.ring) {
            case Ring::growing: {  // 020AE798
                auto& size = backdrop.scale[0];
                size = std::min(size + 74, fullBackdrop), backdrop.scale.fill(size);
                for (int i = 0; i < 5; ++i) {
                    if (!valid(page, i)) continue;
                    auto &a = covers[unsigned(i)], &b = rims[unsigned(i)];
                    a.second.run(1024);
                    if (a.position[2] + full / 16 >= full) a.position[2] = b.position[2] = full;
                    else a.position[2] += full / 16, b.position[2] += full / 16;
                }
                if (menu->ring() != Ring::growing) backdrop.second.track.speed = 8192;
                return false;
            }
            case Ring::opening:  // 020AE874
                for (int i = 0; i < 5; ++i) cover(page, i, true), rims[unsigned(i)].second.track.frame = glowOf(page, i);
                coversFirst = true;
                layOut(page);
                for (int i = 0; i < 5; ++i)
                    if (valid(page, i)) placeAround(covers[unsigned(i)], i);
                return true;
            case Ring::spinning:
                if (menu->ring() == Ring::ready)
                    for (auto& a : covers) a.second.track.playing = true;
                return true;
            case Ring::ready:
                if (marks.settles && !marks.turns) backdrop.second.track.speed = 8192;
                glow(page);
                return true;
            case Ring::leaving: return goAway(page);
            default: return false;
        }
    }
    // 020AF074 and 020AEFD4
    void glow(int page) {
        const auto& marks = menu->marks();
        if (marks.glows < 5) {
            rims[unsigned(marks.glows)].second.track.frame = glowOf(page, marks.glows);
            covers[unsigned(marks.glows)].first.run(1024);
        }
        if (marks.fades < 5) {
            auto& clip = covers[unsigned(marks.fades)].first.track;
            clip.speed = menu->ring() == LabMenu::Ring::leaving ? -2048 : -1024, clip.frame = kind.lit;
        }
        if (marks.darkens < 5) covers[unsigned(marks.darkens)].first.track.playing = false;
    }

    // 020AE288
    bool goAway(int page) {
        auto& eye = world.camera.eye;
        const bool folded = !folds;
        if (folds) {
            backdrop.second.track.speed = -8192;
            glow(page);
            if (!menu->folding()) folds = false;
        }
        bool around = !folded && folds;
        if (shrinks) shrink(page);
        const int side = menu->way();
        look(eye.y + side * speed * (eye.y <= -98304 ? 2 : 1));
        if (eye.x && (side > 0 ? eye.y > 4096 : eye.y < -262144)) {
            folds = around = false;
            shrinks = true;
            if (!menu->decided()) {
                look(side > 0 ? -262144 : 4096), eye.x = 0;
                for (int i = 0; i < 5; ++i) {
                    cover(page, i, false);
                    covers[unsigned(i)].second.track.frame = kind.lit;
                    rims[unsigned(i)].second.track.frame = glowOf(page, i);
                }
                coversFirst = true;
            }
        } else if (!eye.x && (side > 0 ? eye.y >= resting : eye.y <= resting)) {
            look(resting), eye.x = 1;
            show(menu->page(), true, false);
            layOut(menu->page());
            folds = true, shrinks = false;
        }
        world.aim();
        return around;
    }
    bool folds = true, shrinks = false;
    // 020AE540: behind the edge of the screen the entries become blocks again.
    void shrink(int page) {
        auto& size = backdrop.scale[0];
        size = std::max(size - 1184, 0), backdrop.scale.fill(size);
        bool done = !size;
        for (int i = 0; i < 5; ++i) {
            if (!valid(page, i)) continue;
            auto &a = covers[unsigned(i)], &b = rims[unsigned(i)];
            a.second.run(-1024);
            if (a.position[2] - 0x4990 <= 0) a.position[2] = b.position[2] = 0;
            else a.position[2] -= 0x4990, b.position[2] -= 0x4990, done = false;
        }
        if (!done) return;
        show(page, false, true);
        shrinks = false;
        if (menu->ring() != LabMenu::Ring::closed) return;
        if (kind.stores && menu->chosen() == LabMenu::wayBack) storeTeam();
        else tasks.pop_back();
    }

    title::Rotation turned(const Part& p) const {
        using title::Rotation;
        const auto& a = world.angles;
        return Rotation::axis(a, 0, turnedUp).then(Rotation::axis(a, 1, p.yaw)).then(Rotation::axis(a, 2, p.roll));
    }
    void draw(Part& p) {
        auto& a = p.model->animation;
        a.jointTime = p.first.track.frame, a.colorTime = a.textureTime = p.second.track.frame;
        world.drawPosed(*p.model);
    }
    void drawUnder(Part& p) {
        if (!p.shown) return;
        world.placeUnderCamera(p.scale, turned(p), p.position);
        draw(p);
    }
    void drawAround(int page) {  // 020ADB6C
        for (int i = 0; i < 5; ++i) {
            if (!valid(page, i)) continue;
            for (auto* set : {&covers, &rims}) {
                auto& p = (*set)[unsigned(i)];
                placeAround(p, i);
                world.place(p.scale, turned(p), p.position);
                draw(p);
            }
        }
        drawUnder(backdrop), drawUnder(sides[0]), drawUnder(sides[1]);
        world.placeOrigin();
    }
    void drawAll() {  // 02019B7C. The library puts a new model before the others.
        const auto set = [&](auto& parts) { for (int i = 4; i >= 0; --i) drawUnder(parts[unsigned(i)]); };
        if (coversFirst) set(covers);
        drawUnder(sides[1]), drawUnder(sides[0]);
        set(rims);
        if (!coversFirst) set(covers);
        drawUnder(backdrop);
        world.placeOrigin();
    }
};

} // namespace app
