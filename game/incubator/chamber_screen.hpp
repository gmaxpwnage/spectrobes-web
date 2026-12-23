// Inside a chamber of the incubator (Seq_VR_comm, overlay 2, 0209F820 and 0209F4A4): two Spectrobes walk about, are stroked,
// looked at and fed. The rules are in game/incubator/{room,walker,feeding}.hpp, the pictures in room_pictures.hpp.
#pragma once

#include "../graphics/brightness.hpp"
#include "feeding.hpp"
#include "room.hpp"
#include "walker.hpp"
#include "incubator_screen.hpp"

namespace app {

class ChamberScreen : public IncubatorScreen {
public:
    enum class Way { chambers, minerals, moving, parts, lights, evolution };

    ChamberScreen(Console& c, Storage& s)
        : IncubatorScreen(c, s, 0x40000, 0x8000), front(12), above(28), host(c.spriteHost()) {
        for (unsigned i = 0; i < 5; ++i) tray[i] = s.state[trayAt + i];
        room.emplace(tray[0] != 0, tray, s.flag(317), s.flag(321));
        for (unsigned i = 0; i < 5; ++i)
            if (tray[i]) feeding.offer(i, tray[i]);
        table.rows = Console::need(c.localized, 0x7CE);

        // 0209EA34
        lower.control = overview, lower.layers = {3, 0x502, 0x601, 0x700};
        c.placeLayers(lower, {});
        const bool returns = s.state[0x1BE7] == PartnerView::chambers;
        panel.emplace(c, s, PartnerView::inside);
        if (returns) panel->catchUp();
        lower.brightness = panel->registers.brightness = 0x401F;
        names = c.memory.allocate(nameBytes);

        // 0209E7D4
        const int light = panel->chamber.light;
        for (const auto& [file, slot] : Pictures::backgrounds(int(panel->number))) c.put(Console::need(c.localized, unsigned(file)), c.slot(unsigned(slot)));
        for (const auto& [file, to] : Pictures::maps) c.put(Console::need(c.localized, unsigned(file)), uint32_t(to));

        loadModels(light);
        world.camera.lens.sine = world.angles.sinCos[682], world.camera.lens.cosine = world.angles.sinCos[683];  // 0209D690
        world.camera.lens.farZ = 0x800000;
        look();
        world.aim();

        for (unsigned i = 0; i < 2; ++i)
            if (panel->chamber.partners[i]) {
                walkers[i] = Walker::enter(uint8_t(i), uint8_t(panel->chamber.partners[i]->mood), {}, partners[i].breadth);
                partners[i].body.place = walkers[i]->position;
            }

        host.callback = [this](uint32_t callback, sprites::Sprite& s) { run(callback, s); };
        for (unsigned i = 0; i < 6; ++i) changeCells[i] = c.memory.allocate(20);
        for (const auto& p : Pictures::placed(s.flag(317), s.flag(321), {bool(walkers[0]), bool(walkers[1])}))
            add(p.lower, p.x, p.y, p.look, uint32_t(p.entry));
        c.sound(6, 148);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        sprites::runList(front, host), sprites::runList(above, host);
        const bool over = !runTask(in);
        placeButtons();
        moveClips();
        showFeelings();
        moveCamera();
        advanceClips();
        world.aim();
        panel->frame();
        walk();

        drawModels(3);

        console.drawSprites(front);
        uint32_t none = Console::shadowSprites;
        sprites::drawList(above, 0, 0, none, panel->after, [this](uint32_t at) { return console.memory.half(at); },
                          [this](uint32_t at, uint16_t v) { console.memory.writeHalf(at, v); });
        sprites::settle(front), sprites::settle(above);
        console.blank();
        if (over) {
            panel->leave(), console.sounds().stopEffect(0, 143);  // 0209F728
            for (unsigned i = 0; i < 5; ++i) save.state[trayAt + i] = tray[i];
        }
        return !over;
    }
    // 020B9178, once the scene is over
    Way way() const {
        if (evolves) return Way::evolution;
        if (room->view() == Room::View::feeding) return Way::minerals;
        switch (room->choice()) {
            case Room::Choice::minerals: return Way::minerals;
            case Room::Choice::moving: return Way::moving;
            case Room::Choice::parts: return Way::parts;
            case Room::Choice::lights: return Way::lights;
            default: return Way::chambers;
        }
    }

private:
    using Pictures = incubator::RoomPictures;
    using Room = incubator::Room;
    using Walker = incubator::Walker;
    enum class Task { fadeIn, open, fadeOut, over };
    static constexpr uint32_t overview = 0x11308, status = 0x11D08, trayAt = 0x1BE0, changeAt = 0x1BF8, nameBytes = 512;

    struct Partner {
        Pictures::Partner look;
        Figure body, shadow;
        std::array<Figure, 4> parts;
        uint32_t row = 0, motions = 0;  // its measures, and which clips belong to which motion
        int32_t breadth = 0;
        uint8_t motion = 0;   // +0xC48: the clips to take next
        bool chooses = false;
    };

    std::vector<sprites::Sprite> front, above;
    sprites::Host host;
    std::optional<Room> room;
    incubator::Feeding feeding;
    incubator::MineralTable table;
    std::array<uint8_t, 5> tray{};
    Task task = Task::fadeIn;
    bool evolves = false, settled = false;

    std::array<Partner, 2> partners;
    std::array<std::optional<Walker>, 2> walkers;
    std::array<std::array<Figure, 7>, 2> feelings;
    std::array<uint8_t, 2> feelingShown{255, 255};
    std::array<Figure, 5> minerals, mineralShadows;
    std::array<incubator::Plate, 5> plates{};
    Figure pen;
    std::array<Figure, 2> ground;
    Pictures::View view;
    std::array<Pictures::Voices, 2> voices;

    uint32_t names = 0;
    std::array<uint32_t, 6> changeCells{};
    std::array<int8_t, 6> changes{}, signs{};  // for each value: by how much it has changed, and the signs still to come
    std::array<sprites::Sprite*, 2> labels{};

    // --- The models
    void loadModels(int light) {
        auto& m = console.memory;
        const auto half = [&](uint32_t at) { return m.half(at); };
        const auto word = [&](uint32_t at) { return m.word(at); };
        for (auto& side : feelings)  // 0209DCD8
            for (unsigned i = 0; i < 7; ++i) {
                side[i].shown = false;
                if (Pictures::feelings[i].model == none) continue;
                load(side[i], Pictures::feelings[i]);
                for (auto& t : side[i].tracks) t.playing = false;
            }
        for (unsigned i = 0; i < 2; ++i) {  // 0209E36C
            if (!panel->chamber.partners[i]) continue;
            const auto& r = panel->record(i);
            auto& p = partners[i];
            const unsigned at = speciesTableRow(r.species & 255);
            p.look = Pictures::partner(r.species, r.color, r.flags >> 1 & 3, 0, half, word);
            p.row = word(0x020B8E84 + 4 * at), p.breadth = int32_t(word(p.row + 0x3C));
            p.motions = 0x020B8F98 + (word(0x020837F4 + 4 * at) ? 4 * at : 0);
            load(p.body, p.look.body.model);
            p.body.size = Pictures::larger(4096), p.body.axis = 1;
            for (unsigned k = 0; k < 4; ++k) {
                if (!p.look.parts[k].row) continue;
                load(p.parts[k], p.look.parts[k].model);
                p.parts[k].size = p.body.size, p.parts[k].axis = 1;
            }
            takeClips(p, m.at(p.motions, 1)[0]);
            load(p.shadow, Pictures::shadow);
            p.shadow.size = p.look.shadowSize;
        }
        bool any = false;
        for (int i = 0; i < 5; ++i) {  // 0209D6FC
            if (!tray[unsigned(i)]) continue;
            any = true;
            auto &f = minerals[unsigned(i)], &s = mineralShadows[unsigned(i)];
            load(f, Pictures::mineral(tray[unsigned(i)]));
            f.tracks[0].loop = false, f.tracks[1].speed = Pictures::clipSpeed;
            f.place = Pictures::mineralPlace(i), f.size = Pictures::mineralSize, f.angle = Pictures::tilt;
            load(s, Pictures::shadow);
            s.place = f.place, --s.place.y, s.size = f.size, s.angle = f.angle;
            plates[unsigned(i)].radius = 8192;
        }
        pen.place = Pictures::penPlace(any), pen.size = Pictures::penSize, pen.angle = Pictures::tilt;
        if (any) load(pen, Pictures::pen);
        const auto parts = Pictures::room(light);
        for (unsigned i = 0; i < 2; ++i) load(ground[i], parts[i]);
    }
    // 0209E2FC and 0209E0E8 with 02019DE8
    void takeClips(Partner& p, unsigned set) {
        const auto take = [&](Figure& f, const Pictures::Look& look) {
            for (unsigned i = 0; i < 4; ++i) {
                auto& t = f.tracks[i];
                if (!t.present) continue;
                const auto number = int16_t(console.memory.half(look.row + 24 + 8 * set + 2 * i));
                if (number < 0) unbind(f, i), t.start(1);
                else if (number < clipCount(f.files[i])) t.start(ModelWorld::bind(*f.actor, f.files[i], unsigned(number)));
                t.speed = Pictures::partnerClipSpeed;
            }
        };
        take(p.body, p.look.body);
        for (unsigned k = 0; k < 4; ++k)
            if (p.look.parts[k].row) take(p.parts[k], p.look.parts[k]);
    }
    static int clipCount(const std::vector<uint8_t>& file) {  // the entries of the first block's dictionary
        const Bytes b{file.data(), file.size()};
        return b.data[b.word(16) + 9];
    }
    int32_t measure(const Partner& p, uint32_t at) const { return int32_t(console.memory.word(p.row + at)); }
    Pictures::Body bodyOf(unsigned i) const {
        const auto& p = partners[i];
        return {p.body.place, p.body.size, measure(p, 0x48), measure(p, 0x54), int16_t(p.body.actor->model->whole().half(0x34))};
    }

    // --- Each frame
    struct RoomHost {
        ChamberScreen& s;
        uint8_t why;
        void sound(int number) { s.console.sound(1, unsigned(number)); }
        void stop(int number) { s.console.sounds().stopEffect(0, number); }
        void voice(int partner) { s.voices[unsigned(partner)].ask(140); }
        void express(int partner, int feeling) {
            if (auto& w = s.walkers[unsigned(partner)]) w->express(uint8_t(feeling), Walker::Priority(why));
        }
        void showChange(int partner, incubator::Trait t) { s.add(true, 256, 192, 0x020B913C, 3 * unsigned(partner) + t); }
        void levelUp(int partner, incubator::Trait t) { s.levelUp(3 * unsigned(partner) + t); }
    };
    bool runTask(const Input& in) {
        switch (task) {
            case Task::fadeIn:
                if (std::exchange(settled, true)) moveButtons();  // a new sprite starts in the next frame
                if (fade(-1)) task = Task::open;
                return true;
            case Task::open: live(in); return true;
            case Task::fadeOut: moveButtons(); return !fade(1);
            case Task::over: return false;
        }
        return false;
    }
    void moveButtons() {
        for (auto& b : room->buttons)
            if (b) b->update(room->view());
    }
    void live(const Input& in) {
        const auto before = room->view();
        const bool open = room->phase() == Room::Phase::open;
        if (before == Room::View::status && open) lower.control ^= 0xC00;
        Room::Input now;
        now.pressed = in.pressed, now.down = in.touching, now.x = in.x, now.y = in.y, now.back = in.newKeys & Input::b;
        now.partner = partnerAt(in), now.mineral = mineralAt(in);
        if (before == Room::View::feeding && in.touching) now.nearPoint = nearPoint(in);
        std::array<uint8_t, 2> faces{7, 7};
        for (unsigned i = 0; i < 2; ++i)
            if (walkers[i]) faces[i] = walkers[i]->feeling;
        RoomHost touch{*this, Walker::touched};
        room->update(now, panel->chamber, faces, touch);

        if (before == Room::View::feeding && open) feed();
        else if (open) {
            for (unsigned i = 0; i < 2; ++i)
                if (walkers[i] && room->strokes(uint8_t(i))) panel->chamber.partners[i]->age(1);
            if (before == Room::View::overview && pen.place.y >= 0x3C000 && pen.place.y < 0x50000) pen.place.y += 2048;
        }
        if (open && room->phase() == Room::Phase::evolving && !evolves) {
            evolves = true;
            if (!feeding.change) save.state[changeAt] = save.state[changeAt + 1] = 0;
        }
        const uint32_t side = room->partner() ? *room->partner() + 1u : 0u;
        if (side != panel->side) panel->show(side);
        if (before != room->view()) {
            if (room->view() == Room::View::status) openStatus();
            else closeStatus();
        }
        if (room->phase() == Room::Phase::closed) task = Task::fadeOut;
    }
    // The lower half of 0209B2AC
    void feed() {
        for (unsigned i = 0; i < 5; ++i) {
            auto& f = minerals[i];
            if (!f.actor) continue;
            const auto& m = room->minerals[i];
            f.place = m.position;
            const bool free = m.onGround && m.state != Room::Mineral::State::onTray;
            f.size = free ? 4096 : Pictures::mineralSize, f.angle = free ? 0 : Pictures::tilt;
            auto& s = mineralShadows[i];
            s.place = f.place, s.size = f.size, s.angle = f.angle;
            s.place.y = free ? 2048 : f.place.y - 1;
        }
        const auto species = [&](unsigned i) { return walkers[i] ? &*panel->chamber.partners[i] : nullptr; };
        for (unsigned i = 0; i < 2; ++i)
            if (const auto* p = species(i)) before[i] = {p->record.maxHp, p->record.attack, p->record.defense};
        const auto states = feeding.meals;
        RoomHost food{*this, Walker::food};
        feeding.update(panel->chamber, table, tray, food);
        for (unsigned i = 0; i < 5; ++i) {
            using State = incubator::Feeding::Meal::State;
            const auto now = feeding.meals[i].state;
            if (states[i].state == State::reached && now != State::reached) {  // eaten
                remove(minerals[i]), remove(mineralShadows[i]);
                voices[states[i].eater].ask(137);
            }
            if (now == State::empty) room->minerals[i].state = Room::Mineral::State::gone;
        }
        panel->refresh();
        if (feeding.change && !evolves && room->phase() == Room::Phase::open) {
            const auto& change = *feeding.change;
            save.state[changeAt] = uint8_t(change.kind), save.state[changeAt + 1] = change.color;
            RoomHost touch{*this, Walker::touched};
            room->evolve(change.partner, touch);
        }
    }
    std::array<std::array<uint16_t, 3>, 2> before{};
    void levelUp(unsigned value) {  // 0209AD8C
        const auto& r = panel->record(value / 3);
        const uint16_t now[]{r.maxHp, r.attack, r.defense};
        auto& last = before[value / 3][value % 3];
        changes[value] = int8_t(now[value % 3] - last), last = now[value % 3];
        if (signs[value] > 0) ++signs[value];
        else add(true, 256, 192, 0x020B9154, value), signs[value] = 1;
    }

    // 0209EB98 and 0209EE24: only one partner stays solid
    void solid(unsigned i, unsigned value) {
        auto& p = partners[i];
        if (!walkers[i]) return;
        ModelWorld::solid(*p.body.actor, value);
        if (panel->record(i).species == 202) ModelWorld::solid(*p.body.actor, value == 31 ? 15 : 8, 2);
        if (p.parts[0].actor) ModelWorld::solid(*p.parts[0].actor, value);
    }
    void openStatus() {
        lower.control = status;
        const unsigned who = *room->partner();
        solid(1 - who, 15);
        const auto& r = panel->record(who);
        std::memset(console.memory.at(names, nameBytes), 0, nameBytes);
        std::vector<uint16_t> own(r.name.begin(), r.name.end());
        own.push_back(0xFFFF);
        console.write(names, own, {2, 16, 1, 0, 0});
        const auto attack = attackName(r.species, r.part());
        console.write(names + 256, attack, {2, 32, 3, 0, 0});
        console.memory.copy(names, 0x06002000, nameBytes);
        labels = {add(false, 14, 152, 0x020B90B8, 0), add(false, 25, 172, 0x020B90C4, 0)};
    }
    void closeStatus() {
        lower.control = overview;
        solid(0, 31), solid(1, 31);
        for (auto*& s : labels)
            if (s) s->flags |= 3, s = nullptr;
    }

    // 0209C01C
    void moveClips() {
        for (unsigned i = 0; i < 2; ++i) {
            if (!walkers[i]) continue;
            auto& p = partners[i];
            auto& w = *walkers[i];
            if (p.body.tracks[0].finished) {
                w.animationEnded(), p.chooses = true;
            } else {
                switch (w.motion()) {
                    case Walker::Motion::eat: p.motion = 3; break;
                    case Walker::Motion::turn: p.motion = 2; break;
                    case Walker::Motion::stand: p.motion = 0; break;
                    case Walker::Motion::walk: {
                        const auto* loop = console.memory.at(0x020B8DF8 + 2 * speciesTableRow(panel->record(i).species), 2);
                        const int from = int8_t(loop[0]) << 12, to = int8_t(loop[1]) << 12;
                        if (p.motion & 1 && to && p.body.tracks[0].frame > to) {
                            p.body.tracks[0].frame = from;
                            for (auto& part : p.parts)
                                if (part.tracks[0].present) part.tracks[0].frame = from;
                        }
                        p.motion = 1;
                    }
                }
                if (p.chooses) takeClips(p, console.memory.at(p.motions + p.motion, 1)[0]), p.motion = 0, p.chooses = false;
                w.animationRuns();
            }
            for (auto& part : p.parts) part.place = p.body.place, part.size = p.body.size, part.angle = p.body.angle;
            p.shadow.place = p.body.place, p.shadow.place.y = 2048;
        }
    }
    void showFeelings() {  // 0209BB0C
        for (unsigned i = 0; i < 2; ++i) {
            if (!walkers[i]) continue;
            const uint8_t now = walkers[i]->feeling;
            if (now != feelingShown[i]) {
                const auto change = Pictures::feelingChange(feelingShown[i], now, walkers[i]->mood);
                feelingShown[i] = now;
                if (change.hidden != none) {
                    auto& f = feelings[i][unsigned(change.hidden)];
                    f.shown = false;
                    for (auto& t : f.tracks) t.playing = false;
                }
                if (change.shown != none) {
                    auto& f = feelings[i][unsigned(change.shown)];
                    f.shown = true;
                    for (auto& t : f.tracks)
                        if (t.present) {
                            t.playing = true;
                            if (now == Walker::chosen) t.speed = Pictures::clipSpeed;
                        }
                    if (now == Walker::chosen) f.angle = 0xEAAB, f.size = 12288;
                }
                if (change.sound != none) voices[i].ask(change.sound);
            }
            if (now < 7 && feelings[i][now].actor) {
                const auto body = bodyOf(i);
                feelings[i][now].place = now == Walker::chosen ? Pictures::ringPlace(body, world.camera.eye) : Pictures::signPlace(body);
            }
        }
        for (auto& v : voices) v.update([this](int number) { console.sound(1, unsigned(number)); });
        if (Pictures::Voices::stop(voices, {bool(walkers[0]), bool(walkers[1])}, {feelingShown[0], feelingShown[1]})) console.sounds().stopEffect(0, 143);
    }
    void look() { world.camera.eye = view.eye, world.camera.target = view.at; }
    void moveCamera() {  // 0209D1E8
        if (room->view() == Room::View::overview) view.home();
        if (room->view() == Room::View::status) {
            const unsigned who = room->partner().value_or(0);
            view.to(bodyOf(who), panel->record(who).species, partners[who].breadth);
        }
        look();
    }
    void walk() {
        using State = incubator::Feeding::Meal::State;
        for (unsigned i = 0; i < 5; ++i) {
            auto& p = plates[i];
            const auto& meal = feeding.meals[i];
            p.position = room->minerals[i].position;
            p.present = meal.state != State::empty && p.position.y == 0;
            p.eater.reset();
            if (meal.state == State::reached || meal.state == State::digested) p.eater = meal.eater;
        }
        spectrobes::Random random{console.memory.half(0x02075070), console.memory.half(0x02075074)};
        for (unsigned i = 0; i < 2; ++i) {
            if (!walkers[i]) continue;
            auto& w = *walkers[i];
            w.update(walkers[1 - i] ? &*walkers[1 - i] : nullptr, plates, panel->chamber.partners[i]->canEvolve(),
                     panel->record(i).species < 100 || save.flag(318), random, world.angles);
            for (unsigned k = 0; k < 5; ++k)
                if (plates[k].eater) feeding.reach(k, *plates[k].eater);
            partners[i].body.place = w.position, partners[i].body.angle = w.heading;
        }
        console.memory.writeHalf(0x02075070, random.seed), console.memory.writeHalf(0x02075074, random.mix);
    }

    // --- What the pen is on
    static int32_t times(int32_t a, int32_t b) {
        const auto v = int32_t(uint32_t(a) * uint32_t(b));
        return int32_t(uint32_t(v) + (uint32_t(v >> 11) >> 20)) >> 12;
    }
    std::optional<uint8_t> partnerAt(const Input& in) const {  // 0209C95C
        std::optional<uint8_t> hit;
        if (!in.touching) return hit;
        for (unsigned i = 0; i < 2; ++i) {
            if (!walkers[i] || (room->view() == Room::View::status && room->partner() != uint8_t(i))) continue;
            const auto& p = partners[i];
            const auto& w = *walkers[i];
            const int s = world.angles.sinCos[(w.heading >> 4) * 2], c = world.angles.sinCos[(w.heading >> 4) * 2 + 1];
            const unsigned quarter = w.heading >> 14;
            const int32_t x0 = measure(p, 0x44), x1 = x0 + measure(p, 0x50), z0 = measure(p, 0x4C), z1 = z0 + measure(p, 0x58);
            const int32_t y0 = measure(p, 0x48), y1 = y0 + measure(p, 0x54);
            // Two corners of the box, as they stand after the turn
            const bool farX = quarter == 1 || quarter == 2, farZ = quarter < 2;
            const int sign = quarter & 1 ? -1 : 1;
            const auto corner = [&](bool x, bool z, int32_t y) {
                const int32_t a = x ? x1 : x0, b = z ? z1 : z0;
                const Vector3 at{times(a, c) + times(b, s), y, sign * (times(a, s) + times(b, c))};
                const int32_t size = p.body.size;
                return world.project({w.position.x + times(at.x, size), w.position.y + times(at.y, size), w.position.z + times(at.z, size)}).pixel;
            };
            const auto one = corner(farX, farZ, y1), two = corner(!farX, !farZ, y0);
            const int wide = std::abs(int(two.x - one.x)), high = std::abs(int(two.y - one.y));
            if (std::abs(in.x - (one.x + wide / 2)) < wide && std::abs(in.y - (one.y + high / 2)) < high) hit = uint8_t(i);
        }
        return hit;
    }
    std::optional<uint8_t> mineralAt(const Input& in) const {  // 0209C800
        std::optional<uint8_t> hit;
        if (!in.pressed || room->view() != Room::View::feeding) return hit;
        for (unsigned i = 0; i < 5; ++i) {
            if (!tray[i]) continue;
            const auto& f = minerals[i];
            const auto at = f.actor ? f.place : room->minerals[i].position;
            const auto top = world.project({at.x, at.y + 4 * f.size, at.z}).pixel, foot = world.project(at).pixel;
            const int high = foot.y - top.y, sum = foot.y + top.y;
            const int dx = in.x - top.x, dy = in.y - ((sum + (sum < 0)) >> 1);
            if (dx * dx + dy * dy <= 4 * high * high) hit = uint8_t(i);
        }
        return hit;
    }
    Vector3 nearPoint(const Input& in) const {  // the first half of 0209AA8C
        auto camera = world.camera;
        camera.lens.nearZ = vectorDistance(camera.eye, camera.target);
        camera.lens.farZ = camera.lens.nearZ + 0x30000;
        camera.eye.y -= 0x20000, camera.target.y -= 0x20000;
        CameraBuilder builder = world.builder;
        Camera seen{};
        camera.apply(builder, world.angles);
        builder.build({0, 0, 255, 191}, seen);
        return seen.unproject({in.x, in.y}).nearPoint;
    }

    // --- The sprites
    sprites::Sprite* add(bool second, int x, int y, uint32_t look, uint32_t data) {
        auto* s = sprites::addSprite(second ? above : front, second ? 0x07000400 : 0x07000000, int16_t(x), int16_t(y), look, data, host);
        if (!s) throw std::runtime_error("The chamber has too many sprites.");
        return s;
    }
    void placeButtons() {
        for (auto& s : front)
            if (s.active == Pictures::entryLook && s.data < 6)
                if (const auto& b = room->buttons[s.data - 1]) s.x = b->x, s.y = b->y;
    }
    int16_t waiting(uint32_t value) const {
        const auto& p = panel->chamber.partners[value / 3];
        return p ? p->digesting[value % 3] : int16_t(0);
    }
    void run(uint32_t callback, sprites::Sprite& s) {
        const auto side = s.data;
        switch (callback) {
            case 0x0201D2F4: case 0x0201D2F8: return;
            case 0x02098E68: Pictures::startChange(s); return;
            case 0x02098C3C: {
                std::array<uint16_t, 20> tiles;
                for (unsigned i = 0; i < 20; ++i) tiles[i] = console.memory.half(0x020B43B0 + 2 * i);
                const uint32_t which = s.buffer, at = changeCells[which];
                Pictures::change(s, changes[which], at - 0x34, tiles);
                if (s.cell == at) {
                    console.memory.writeWord(at, s.data), console.memory.writeWord(at + 4, s.field38), console.memory.writeWord(at + 8, s.field3C);
                    for (unsigned i = 0; i < 4; ++i) console.memory.writeHalf(at + 12 + 2 * i, s.words[i]);
                }
                return;
            }
            case 0x02098FB0: Pictures::startTrend(s, waiting(s.data)); return;
            case 0x02098E88: Pictures::trend(s, waiting(s.data)); return;
            case 0x020988B4:
                s.bytes48[0] = uint8_t(s.data), s.bytes48[1] = 255, s.wait = 1, s.words[0] = s.words[1] = 0;
                s.script = console.memory.word(0x020B90F4 + 4 * (s.data - 1));
                return;
            case 0x020986C8:
                if (room->step() == Room::Step::chosen && unsigned(room->choice()) == s.data && !s.words[0]) {
                    s.script = console.memory.word(0x020B90DC + 4 * (s.data - 1)), s.wait = s.words[0] = 1, s.words[1] = 0;
                } else if (s.words[0] == 1 && ++s.words[1] > 30) {
                    s.script = console.memory.word(0x020B90F4 + 4 * (s.data - 1)), s.wait = 1, s.words[0] = 0;
                }
                return;
            case 0x020986A8: s.bytes48[0] = uint8_t(s.data), s.field38 = 0, s.words[0] = 0; return;
            case 0x02098528: {
                const auto body = bodyOf(side);
                const auto foot = world.project(body.place).pixel;
                const auto head = world.project({body.place.x, body.place.y + Pictures::arrowHeight(body), body.place.z}).pixel;
                const bool asks = room->phase() == Room::Phase::open && room->step() == Room::Step::asking;
                Pictures::overPartner(s, {asks ? 3u : 0u, uint16_t(asks ? room->candidates() : 0xFFFF)}, foot.x, head.y);
                return;
            }
            case 0x02098AD0: Pictures::startFace(s, uint8_t(side)); return;
            case 0x02098A10: Pictures::face(s, walkers[side]->feeling, walkers[side]->urgency()); return;
            case 0x02098B70: Pictures::startFlash(s, s.data); return;
            case 0x02098B40: if (!Pictures::flash(s)) s.flags |= 2; return;
            case 0x02099218: Pictures::startSign(s, int8_t(s.data)); return;
            case 0x02099098: {
                const uint32_t which = s.data;
                if (Pictures::sign(s, signs[which])) return;
                if (signs[which] > 0) Pictures::startSign(s, int8_t(which));
                else s.flags |= 2;
                return;
            }
            default: throw std::runtime_error("The chamber has a sprite with an unknown callback: " + std::to_string(callback));
        }
    }
};

} // namespace app
