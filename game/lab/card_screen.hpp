// The reader of the cards that were sold with the game (Seq_Card, overlay 6, 020A4CA8 and 020A5A6C). The rules are in
// game/lab/card.hpp and game/lab/card_scene.hpp, the pictures and the files of the models in game/lab/card_pictures.hpp.
#pragma once

#include "../save/backup_display.hpp"
#include "../graphics/brightness.hpp"
#include "card_pictures.hpp"
#include "card_scene.hpp"
#include "cube_pictures.hpp"
#include "../graphics/model_world.hpp"
#include "../console/screen.hpp"
#include "../console/storage.hpp"

namespace app {

class CardScreen : public Screen {
public:
    CardScreen(Console& c, Storage& s) : console(c), save(s), world((c.begin(6), c), 0x20000, 0x5000), sprites(64), host(c.spriteHost()), codes(readCodes(c)), reader(codes) {
        // 020A58F0
        above.control = 0x11718 | 3u << 20, above.layers = {1, 0x2013, 0x2810, 0x3012};
        below.control = 0x11610 | 3u << 20, below.layers = {0, 0x2013, 0x2810, 0};
        above.brightness = below.brightness = 0x401F;
        c.placeLayers(above, below);
        // 020A528C and 020A5360
        c.text.names = {}, c.text.ink = c.text.previous = 2;
        c.loadPacked(0x5F2, 0), c.loadPacked(0x5F4, 2);
        c.textPalette(0, 0, 15), c.textPalette(0, 2, 15);
        c.text.spacing = {2, 0, 0, 0};
        for (unsigned slot : {2u, 0u}) c.memory.copy(0x020D9298, c.slot(slot), 2);
        c.loadPacked(0x5F3, 1), c.put(Console::need(c.localized, 0x692), c.slot(12));
        c.loadPacked(0x5F5, 3), c.put(Console::need(c.localized, 0x693), c.slot(13));
        const auto add = [&](bool lower, int x, int y, uint32_t look) {
            return sprites::addSprite(sprites, lower ? 0x07000400 : 0x07000000, x, int16_t(y), look, 0, host);
        };
        plate = {add(true, 128, 96, 0x020D9348), add(true, 128, 96, 0x020D9354), add(true, 128, 96, 0x020D9330)};
        cursor = add(false, 156, 170, 0x020D92DC);
        textBox = add(false, 128, 164, 0x020D9324), verdict = add(false, 128, 96, 0x020D92D0), hint = add(false, 96, 48, 0x020D92F4);
        saving = {add(false, 128, 96, 0x020D92C4), nullptr, nullptr};
        warning = add(false, 128, 96, 0x020D933C), saving[1] = add(false, 128, 96, 0x020D9360);
        for (auto& b : bar) b = add(false, 512, 124, 0x020D9300);
        saving[2] = add(false, 80, 124, 0x020D92E8), kind = add(false, 72, 14, 0x020D936C);

        world.display.control = 0x19, world.display.clearColor = 0x8000 | 63u << 24;  // 020AA13C
        world.camera = SceneCamera::defaults(world.angles);
        world.camera.eye = {0, 0, 0xC000}, world.camera.target = {0, 0, 0};
        world.aim();
        std::vector<int16_t> table(8192);
        c.memory.copyOut(0x0206F47C, table.data(), unsigned(2 * table.size()));
        sines = std::move(table);
        for (auto& m : marks) m.model = world.actor(file(0x601));

        panel.step = CardPanel::Step::off, backdrop.step = CardBackdrop::Step::off;
        save.session.beginLoad();
        tasks = {Task::fadeOut, Task::leave, Task::fadeIn, Task::load};
        c.sound(0, 4);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        runTask();
        if (loaded && !scene) begin();
        if (scene) step(in);
        runPanel(), runBackdrop();
        placeSprites();
        console.runSprites(sprites, host);
        drawModels();
        world.send(0x50, {1});
        console.blank();
        if (!tasks.empty()) return true;
        save.session.boxes.clear();
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? below : above; }
    Space space() const override { return {&world.engine, &world.display}; }
    ModelWorld* models3d() override { return &world; }
    const CardScene* rules() const { return scene ? &*scene : nullptr; }

    // --- What the scene asks for
    void sound(int number) { console.sound(1, unsigned(number)); }
    void stopSound(int number) { console.sounds().stopEffect(0, number); }
    bool playing(int song) { return console.sounds().playingSongs(song) > 0; }
    void playMusic(int song) { console.sounds().music(0, song); }
    void stopMusic() { console.sounds().stop(0); }
    bool hasRoom() {  // 020A70C4
        const auto all = save.collection();
        return std::any_of(all.stored.begin(), all.stored.end(), [](const auto& r) { return r.blank(); });
    }
    void fadeToWhite() { tasks.push_back(Task::fadeOut); }
    bool fading() const { return tasks.back() == Task::fadeOut; }
    void fadeFromWhite() { tasks.push_back(Task::fadeIn); }
    void showPrize() {  // 020A7AEC
        hideMarks(), loadPrize();
        backdrop.step = CardBackdrop::Step::show, panel.step = CardPanel::Step::prize;
    }
    void startSaving() {  // 020A9E88
        save.session.beginSave(save.session.boxes.data(), 128, withBoxes);
        tasks.push_back(Task::save), writing = true;
    }

private:
    enum class Task { fadeOut, leave, fadeIn, load, save };
    using State = CardScene::State;
    struct Clip {
        std::vector<uint8_t> file;
        int32_t ModelAnimation::*time = nullptr;
        AnimationTrack track;
    };
    struct Part {
        std::unique_ptr<ModelWorld::Actor> model;
        std::unique_ptr<ModelWorld::Dress> dress;
        std::vector<Clip> clips;
        title::Triple position{0, -12288, -16384};
        int32_t scale = 2048;
        uint16_t pitch = 0, yaw = 0;
        bool shown = true;
    };

    Console& console;
    Storage& save;
    ModelWorld world;
    std::vector<sprites::Sprite> sprites;
    sprites::Host host;
    ScreenRegisters above, below;
    std::vector<Task> tasks;
    int loaded = 0;  // the result of reading the save
    std::optional<CardScene> scene;
    CardCodes codes;
    CardReader reader;
    CardPanel panel;
    CardPanel::Prize prize;
    CardBackdrop backdrop;
    CardRibbons ribbons;
    bool tapped = false, scored = false, withBoxes = false, writing = false, spectrobe = false;  // `scored`: the card was looked at
    int shownText = CardScene::noText;

    std::array<sprites::Sprite*, 3> plate{}, saving{};
    std::array<sprites::Sprite*, 5> bar{};
    sprites::Sprite *cursor, *textBox, *verdict, *hint, *warning, *kind;

    static CardCodes readCodes(Console& c) {
        CardCodes codes;
        const auto read = [&](uint32_t at, uint8_t* to, unsigned bytes) { std::memcpy(to, c.memory.at(at, bytes), bytes); };
        read(0x020CE2A4, codes.sides[0].data(), 16), read(0x020D03C8, codes.holes[0].data(), 3 * cardCount), read(0x020CE91C, codes.side.data(), cardCount);
        return codes;
    }
    std::vector<uint8_t> file(unsigned number) const {  // 0201DB2C
        const auto data = Console::need(console.common, number);
        return data.data[0] == 'B' ? std::vector<uint8_t>(data.data, data.data + data.size) : Console::unpack(data);
    }
    std::vector<uint8_t> raw(const Pack& pack, unsigned number) const {
        const auto data = Console::need(pack, number);
        return {data.data, data.data + data.size};
    }
    static void play(sprites::Sprite& s, uint32_t script) { s.script = script, s.wait = 1; }

    // --- What waits for its turn
    void runTask() {
        using save_file::Job;
        switch (tasks.back()) {
            case Task::fadeOut:
                if (fadeScreens(above.brightness, below.brightness, 31)) tasks.pop_back();
                break;
            case Task::fadeIn:
                if (fadeScreens(above.brightness, below.brightness, 0)) tasks.pop_back();
                break;
            case Task::load: {  // 020A5970
                const int result = save.poll(Job::readBoxes);
                if (!result) break;
                tasks.pop_back();
                answer = result;
                panel.step = CardPanel::Step::load, backdrop.step = CardBackdrop::Step::load;
                break;
            }
            case Task::leave:  // 020A6090
                if (!scene) break;
                scene->handleLeaving();
                if (scene->current() == State::leaving) release();
                break;
            case Task::save: {  // 020A60EC
                const int result = save.poll(withBoxes ? Job::saveAll : Job::save);
                if (!result) { showBar(); break; }
                tasks.pop_back();
                scene->handleSaving(CardScene::SaveResult(std::min(result, 3)), *this);
                if (scene->current() == State::leaving) release();
                else writing = false;
                break;
            }
        }
    }
    int answer = 0;
    void release() { panel.step = CardPanel::Step::release, backdrop.step = CardBackdrop::Step::off; }
    void showBar() {
        SaveProgress progress;
        progress.update(save.session.written, save.session.total, 136);
        for (unsigned i = 0; i < bar.size(); ++i) {
            const auto& piece = progress.pieces[i];
            bar[i]->x = piece.x << 16;
            if (piece.restart) play(*bar[i], console.memory.word(0x020D93F0 + 4 * unsigned(piece.script)));
        }
    }
    void begin() {  // 020A5CEC
        console.put(Console::need(console.localized, 0x694), console.slot(5));
        console.put(Console::need(console.common, 0x5F1), console.slot(9));
        console.put(Console::need(console.common, 0x5FD), console.slot(17));
        console.put(Console::need(console.common, 0x600), console.slot(19));
        scene.emplace(CardScene::SaveResult(std::min(loaded, 3)));
        if (loaded == 1) shownText = scene->text(), reset();
    }

    // --- The reader and the texts
    void step(const Input& in) {
        const auto was = scene->current();
        const bool asked = scene->answersVisible(), listens = was == State::reading && reader.current() != CardReader::State::checkingCorners && reader.current() != CardReader::State::checkingHoles;
        const bool back = in.newKeys & Input::b;
        if (was == State::revealing || was == State::whitening || was == State::noPrize || was == State::explained) drawRibbons();
        if (was == State::whitening) markSize += 512;
        if (was == State::showing) turnPrize();
        CardScene::Input to;
        to.pressed = in.pressed, to.accept = in.newKeys & Input::a, to.back = back && listens;
        to.anyButton = in.newKeys & 0xF0F, to.side = in.newKeys & (Input::left | Input::right);
        scene->update(to, *this);
        const auto now = scene->current();
        if (was == State::reading) {
            if (to.back) panel.visible = true;
            else read(in);
        } else if (now == State::reading && was != State::checkingStorage) restart();
        if (was == State::refused && scene->timeLeft() < 0x686) spread();
        if (was == State::revealing && now == State::whitening) scored = false;
        if (scene->text() != shownText) say(scene->text());
        if (scene->answersVisible() && (!asked || to.side)) cursor->x = (scene->yes() ? 52 : 156) << 16;
    }
    void say(int id) {
        shownText = id;
        panel.step = CardPanel::Step::texts;
        panel.texts[0].set(0, uint8_t(id), id == CardScene::noText ? 0 : 16);
        panel.visible = id != CardScene::noText;
        if (!scene->answersVisible()) return;
        const auto half = [&](unsigned text) { return int(console.text.measure(message(text).data(), 0) / 2); };
        panel.texts[0].set(1, 11, 52 - half(11), 28), panel.texts[0].set(2, 12, 156 - half(12), 28);
    }
    std::vector<uint16_t> message(unsigned id) const { return console.message(console.memory.word(0x020D96E4 + 4 * id)); }

    void read(const Input& in) {  // 020A64B0, 020A674C, 020A62A4 and 020A6888
        const int before = reader.tapCount();
        reader.update({in.x, in.y, in.pressed, false}, *this);
        if (reader.tapCount() != before) {
            if (!tapped) tapped = true, scene->firstTap(), hinted = false;
            const auto at = placeOf(reader.place(before));
            auto& m = marks[size_t(before)];
            const auto ray = world.view.unproject({at[0], at[1]});
            const auto way = normalizedVector({ray.farPoint.x - ray.nearPoint.x, ray.farPoint.y - ray.nearPoint.y, ray.farPoint.z - ray.nearPoint.z});
            m.at = moved(ray.nearPoint, way, 0xC000), m.shown = true;
        }
        if (reader.current() == CardReader::State::refused) {
            judge(false);
            for (auto& m : marks) m.way = normalizedVector(m.at);
            scene->refusedCard();
        } else if (reader.current() == CardReader::State::found) {
            judge(true);
            const auto result = redeemCard();
            for (unsigned i = 0; i < 2; ++i) {
                const Vector3 a = marks[4 + i].at, b = marks[5 + i].at;
                lines[i] = {a, normalizedVector({b.x - a.x, b.y - a.y, b.z - a.z}), vectorDistance(b, a)};
            }
            scene->foundCard(result);
        }
    }
    static std::array<int, 2> placeOf(int place) {  // 020D9758
        constexpr std::array<std::array<int, 2>, 4> corners{{{10, 10}, {246, 10}, {246, 182}, {10, 182}}};
        if (place < 4) return corners[size_t(place)];
        return {53 + (place - 4) % 4 * 50, 46 + (place - 4) / 4 * 50};
    }
    void judge(bool good) { play(*verdict, good ? 0x020CEBD4 : 0x020CEC0C), scored = true; }

    void reset() {  // 020A57F4
        reader.reset(), tapped = false, panel.visible = true, hinted = true, scored = false, spectrobe = false;
        ribbons.speed = CardRibbons::again;
        play(*hint, 0x020D05A0);
    }
    bool hinted = false;
    void restart() {  // 020A5F24
        hideMarks(), clearPrize(), reset();
        console.put(Console::need(console.common, 0x5F6), console.slot(16));
        console.put(Console::need(console.common, 0x5FE), console.slot(15));
        above.control = (above.control & ~0x1F00u) | 0x1700;
        above.layers[0] = 1, above.layers[1] = above.layers[1] | 3, above.layers[3] = uint16_t((above.layers[3] & 0xFFFC) | 2);
        above.blend = above.blendAlpha = 0;
    }

    // --- The prize
    static CardPanel::Name name(Bytes row, uint32_t at, unsigned most) {
        CardPanel::Name out{};
        for (unsigned i = 0; i < most && row.contains(at + 2 * i, 2); ++i) out[i] = row.half(at + 2 * i);
        return out;
    }
    Bytes speciesRow(unsigned id) const { return Console::need(console.localized, 0x7D2, 80 * speciesTableRow(uint16_t(id)), 80); }
    Bytes partRow(unsigned item) const { return Console::need(console.localized, 0x7D0, 54 * (item - 1u), 54); }

    CardResult redeemCard() {  // 020A6CB0
        const unsigned card = unsigned(reader.card());
        auto& p = prize.card;
        std::memcpy(&p, Console::need(console.localized, 0x6A6, 48 * card, 48).data, 48);
        Bytes row;
        CardTables tables;
        const auto wears = [&](unsigned item) {
            const auto part = partRow(item);
            tables.partSpecies = part.half(2), tables.partFlags = part.half(52);
            prize.partNumber = tables.partFlags >> 1 & 3;
            prize.part = name(part, 4, 11), prize.speciesPart = name(part, 26, 14);
        };
        switch (p.kind) {
            case CardPrize::spectrobe: row = speciesRow(p.item), prize.species = name(row, 2, 12), tables.secondsLeft = row.half(54); break;
            case CardPrize::ultimate: row = Console::need(console.localized, 0x7CB, 80 * (p.item - 1u), 80); break;
            case CardPrize::customPart: wears(p.item); break;
            default: row = Console::need(console.localized, 0x7CE, 80 * (p.item - 1u), 80), prize.mineral = name(row, 2, 11), prize.mineralItem = row.half(0); break;
        }
        if (p.kind == CardPrize::ultimate) prize.ultimate = name(row, 2, 11), prize.ultimateFor = name(row, 24, 18);
        if (p.kind == CardPrize::spectrobe) {
            prize.partNumber = 0;
            if (p.partItem) wears(p.partItem);
        }
        auto all = save.collection();
        auto* state = save.state.data();
        const CardOwner owner{all, *reinterpret_cast<std::array<uint8_t, 35>*>(state + 0x1554), *reinterpret_cast<std::array<uint8_t, 72>*>(state + 0x1504),
                              state[0x1578], *reinterpret_cast<std::array<uint8_t, cardCount>*>(state + 0x1598)};
        const auto result = redeem(p, card, tables, save.flag(622), save.timer(), owner);
        if (result == CardResult::given) {
            save.keep(all);
            backdrop.step = CardBackdrop::Step::start;
            if (p.kind == CardPrize::spectrobe) {
                withBoxes = true;
                kind->script = console.memory.word(0x020D92AC + 4 * ((row.half(78) & 7u) - 1));
            }
            if (p.kind == CardPrize::ultimate) prize.species = name(speciesRow(0x12Du + p.item - 55), 2, 12);
            return result;
        }
        // What the text names
        switch (p.kind) {
            case CardPrize::spectrobe: use(prize.species, 12); break;
            case CardPrize::ultimate: use(prize.ultimateFor, 18); break;
            case CardPrize::customPart: use(prize.part, 11); break;
            default: prize.mineralItem >= 41 && prize.mineralItem <= 60 ? use(name(row, 24, 18), 18) : use(prize.mineral, 11);
        }
        return result;
    }
    void use(const CardPanel::Name& from, unsigned count) { std::copy_n(from.begin(), count, panel.first.begin()); }

    // --- The panel and the backdrop
    std::vector<uint8_t> upperTiles, lowerTiles, prizeMap;
    void runPanel() {
        using Step = CardPanel::Step;
        if (panel.step == Step::release) {  // 020A8C74
            panel.step = Step::off, tasks.pop_back();
            return;
        }
        if (panel.step == Step::load) {  // 020A8EDC
            upperTiles = raw(console.localized, 0x694), lowerTiles = raw(console.common, 0x5F1), prizeMap = raw(console.common, 0x5F7);
            console.put(Console::need(console.common, 0x5F6), console.slot(16));
            console.put(Console::need(console.common, 0x5FF), console.slot(20));
            console.text.names[0] = panel.first.data(), console.text.names[1] = panel.second.data();
            panel.first[0] = panel.second[0] = 0xFFFF;
            panel.open(int(console.text.measure(message(1).data(), 0)), unsigned(answer));
            loaded = answer;
            return;
        }
        panel.frame(prize, pictures());
    }
    CardPanel::Host pictures() {
        CardPanel::Host h;
        h.clear = [this](bool lower, unsigned area, unsigned bytes) { std::memset(tiles(lower) + area, 0, bytes); };
        h.show = [this](bool lower, unsigned area, unsigned bytes) { console.send(tiles(lower) + area, console.slot(lower ? 9 : 5) + area, bytes); };
        h.text = [this](bool lower, unsigned id, int x, int y) {
            console.text.ink = 4;
            console.text.draw({tiles(lower) + (lower ? CardPanel::lowerTexts : CardPanel::upperTexts), 26, 5, 208, 40}, message(id).data(), 0, uint16_t(x), uint16_t(y));
        };
        h.name = [this](unsigned area, const uint16_t* text, unsigned columns) {
            console.text.ink = 2;
            console.text.draw({tiles(false) + area, columns, 1, 8 * columns, 8}, text, 2, 0, 0);
        };
        h.cell = [this](unsigned cell) { return uint16_t(prizeMap[2 * cell] | prizeMap[2 * cell + 1] << 8); };
        h.setCell = [this](unsigned cell, uint16_t v) { prizeMap[2 * cell] = uint8_t(v), prizeMap[2 * cell + 1] = uint8_t(v >> 8); };
        h.showMap = [this](CardPrize::Kind k) {
            const uint32_t to = console.slot(16);
            if (k == CardPrize::spectrobe) console.memory.write(to, prizeMap.data(), uint32_t(prizeMap.size()));
            else console.put(Console::need(console.common, k == CardPrize::ultimate ? 0x5F8 : 0x5F9), to);
        };
        h.waiting = [] { return false; };
        return h;
    }
    uint8_t* tiles(bool lower) { return (lower ? lowerTiles : upperTiles).data(); }

    void runBackdrop() {
        if (backdrop.step == CardBackdrop::Step::load) {  // 020A9A68
            console.put(Console::need(console.common, 0x5FE), console.slot(15));
            below.offsets[5] = 4;
            backdrop.step = CardBackdrop::Step::off;
            return;
        }
        CardBackdrop::Display d;
        d.control = above.control, d.blend = above.blend, d.weights = above.blendAlpha, d.light = above.blendLight;
        std::copy_n(above.layers.begin(), 4, d.layers.begin());
        backdrop.frame(d, [this] {
            const auto k = prize.card.kind;
            console.put(Console::need(console.common, k == CardPrize::spectrobe ? 0x5FA : k == CardPrize::ultimate ? 0x5FB : 0x5FC), console.slot(15));
        });
        above.control = d.control, above.blend = d.blend, above.blendAlpha = d.weights, above.blendLight = d.light;
        std::copy_n(d.layers.begin(), 4, above.layers.begin());
    }

    void placeSprites() {  // 020A5B38
        const bool failed = scene && scene->current() == State::failed;
        const auto show = [](sprites::Sprite* s, bool on) { if (!on) s->flags |= 1; };
        show(textBox, panel.visible), show(verdict, scored), show(hint, hinted && !writing && !failed);
        show(kind, spectrobe), show(cursor, scene && scene->answersVisible()), show(warning, failed);
        for (auto* s : saving) show(s, writing);
        for (auto* s : plate) show(s, scene && loaded == 1);
    }

    // --- Models
    struct Mark {
        std::unique_ptr<ModelWorld::Actor> model;
        Vector3 at{}, way{};
        uint16_t pitch = 0, yaw = 0;
        bool shown = false;
    };
    std::array<Mark, 7> marks;
    int32_t markSize = 4096;
    std::array<CardRibbons::Line, 2> lines{};
    std::vector<int16_t> sines;
    std::array<Part, 3> bodies;
    Part first, second;

    static Vector3 moved(Vector3 at, Vector3 way, int32_t by) {
        const auto part = [&](int32_t v) { return int32_t(int64_t(by) * v >> 12); };
        return {at.x + part(way.x), at.y + part(way.y), at.z + part(way.z)};
    }
    void hideMarks() {  // 020A5194
        markSize = 4096;
        for (auto& m : marks) m.shown = false;
    }
    void spread() {  // 020A7590
        for (auto& m : marks) m.at = moved(m.at, m.way, 4096);
    }
    void drawRibbons() {  // 020A8764 and 02018C54
        ribbons.frame(lines, sines, [this](Vector3 a, Vector3 b) {
            const auto corner = [this](Vector3 v) { world.send(0x23, {uint32_t(uint16_t(v.x)) | uint32_t(uint16_t(v.y)) << 16, uint32_t(uint16_t(v.z))}); };
            world.placeOrigin();
            world.send(0x29, {192}), world.send(0x2A, {0}), world.send(0x11, {}), world.send(0x40, {0}), world.send(0x20, {0x7FFF});
            corner(a), corner(b), corner(a);
            world.send(0x41, {}), world.send(0x12, {1});
        });
    }

    void clearPrize() {  // 020A4EE4
        for (auto* p : {&first, &second, &bodies[0], &bodies[1], &bodies[2]}) {
            if (p->dress) world.release(*p->dress);
            *p = {};
        }
    }
    void addClip(Part& p, unsigned number, int bone) {
        auto& clip = p.clips.emplace_back();
        clip.file = file(number), clip.time = ModelWorld::timeOf(clip.file);
        clip.track.present = clip.track.playing = clip.track.loop = true, clip.track.speed = 2048;
        clip.track.start(ModelWorld::bind(*p.model, clip.file, unsigned(bone)));
    }
    void loadPrize() {
        clearPrize();
        const auto& card = prize.card;
        const auto record = [this](unsigned species) { return Bytes{console.memory.at(console.memory.word(0x020837F4 + 4 * speciesTableRow(uint16_t(species))), 200), 200}; };
        unsigned species = card.item;
        if (card.kind == CardPrize::customPart) species = partRow(card.item).half(2);
        const bool living = card.kind == CardPrize::spectrobe || card.kind == CardPrize::customPart;
        CardModels::Row whole, part;
        int32_t size = 0;
        if (living) {
            const auto r = record(species);
            whole = [r](unsigned at) { return r.half(at); };
            if (const uint32_t at = r.word(0x98 + 16u * prize.partNumber)) {
                const Bytes other{console.memory.at(at, 200), 200};
                part = [other](unsigned offset) { return other.half(offset); };
            }
            size = int32_t(console.memory.word(0x0206F1DC + 4 * speciesTableRow(uint16_t(species))));
        }
        const auto files = CardModels::of(card, prize.mineralItem, card.item, whole, part, size);
        if (files.form >= 0) {  // 020A9B50
            const auto& form = CardModels::forms[size_t(files.form)];
            for (unsigned i = 0; i < 3; ++i) {
                if (!form.bodies[i]) continue;
                auto& p = bodies[i];
                auto data = file(form.bodies[i]);
                if (TextureSet::open({data.data(), data.size()})) p.dress = world.textures(data);
                p.model = world.actor(std::move(data));
                if (p.dress) ModelWorld::dress(*p.model, *p.dress);
                p.scale = form.scale, p.position = {0, form.y, form.z};
                p.clips.reserve(4);
                for (auto clip : form.clips[i])
                    if (clip) addClip(p, clip, 0);
            }
        }
        const auto load = [&](Part& p, const CardModels::Model& m) {
            if (!m.file) return;
            auto data = file(m.file);
            if (card.kind == CardPrize::mineral) CubePictures::center(data, 0);
            p.model = world.actor(std::move(data));
            if (m.texture) p.dress = world.textures(file(m.texture)), ModelWorld::dress(*p.model, *p.dress);
            p.clips.reserve(4);
            for (const auto& clip : m.clips)
                if (clip.file) addClip(p, clip.file, clip.bone);
            p.scale = m.scale, p.position = {0, m.y, m.z};
        };
        load(first, files.main), load(second, files.second);
        spectrobe = card.kind == CardPrize::spectrobe;
        stopMusic(), playMusic(spectrobe ? CardScene::otherMusic : CardScene::prizeMusic);
        if (files.form >= 0) {
            const auto ray = world.view.unproject({225, 25});
            const auto way = normalizedVector({ray.farPoint.x - ray.nearPoint.x, ray.farPoint.y - ray.nearPoint.y, ray.farPoint.z - ray.nearPoint.z});
            const auto at = moved(ray.nearPoint, way, 0x18000);
            second.position = {at.x, at.y, at.z};
        }
    }
    void turnPrize() {  // 020A771C
        if (prize.card.kind == CardPrize::ultimate) for (auto& p : bodies) p.yaw = uint16_t(p.yaw - 100);
        else first.yaw = uint16_t(first.yaw - 100);
        if (prize.card.kind == CardPrize::spectrobe) second.yaw = uint16_t(second.yaw - 100);
    }
    void drawModels() {  // 020A5E10
        world.clear(), world.clearMatrices();
        const auto turned = [&](uint16_t pitch, uint16_t yaw) { return title::Rotation::axis(world.angles, 0, pitch).then(title::Rotation::axis(world.angles, 1, yaw)).then(title::Rotation::axis(world.angles, 2, 0)); };
        for (auto* p : {&second, &first, &bodies[2], &bodies[1], &bodies[0]}) {
            if (!p->model) continue;
            for (auto& clip : p->clips) clip.track.advance(), p->model->animation.*clip.time = clip.track.frame;
            world.placeUnderCamera({p->scale, p->scale, p->scale}, turned(p->pitch, p->yaw), p->position), world.drawPosed(*p->model);
        }
        for (auto m = marks.rbegin(); m != marks.rend(); ++m) {
            if (!m->shown) continue;
            m->pitch = uint16_t(m->pitch + 180), m->yaw = uint16_t(m->yaw + 120);
            world.placeUnderCamera({markSize, markSize, markSize}, turned(m->pitch, m->yaw), {m->at.x, m->at.y, m->at.z}), world.drawPosed(*m->model);
        }
        world.placeOrigin();
    }
};

} // namespace app
