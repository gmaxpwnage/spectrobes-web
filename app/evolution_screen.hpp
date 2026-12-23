// A Spectrobe grows up, or takes on the color or the part of a mineral (Seq_VR_muta, overlay 2, 020A7588 and 020A5E04). The
// rules are in game/incubator/evolution.hpp, the pictures in ring_pictures.hpp.
#pragma once

#include "../game/incubator/evolution.hpp"
#include "../game/incubator/ring_pictures.hpp"
#include "incubator_screen.hpp"

namespace app {

class EvolutionScreen : public IncubatorScreen {
public:
    EvolutionScreen(Console& c, Storage& s) : IncubatorScreen(c, s, 0x20000, 0x5000), sprites(16), host(c.spriteHost()) {
        // 020A8644 and 020A83F8
        lower.control = 0x11F08, lower.layers = {2, 0x3411, 0x3600, 0x3003}, lower.brightness = 0x401F;
        lower.blend = 0x2D42, lower.blendAlpha = 0x1F03;
        c.placeLayers(lower, {});
        for (unsigned i = 0; i < Pictures::slots.size(); ++i)
            if (Pictures::changeFiles[i] != none) c.put(Console::need(c.localized, unsigned(Pictures::changeFiles[i])), c.slot(unsigned(Pictures::slots[i])));
        panel.emplace(c, s, PartnerView::evolution);
        panel->registers.brightness = 0x401F;
        world.camera = *sceneCamera(2, 0x020A8384, world.angles);
        world.aim();
        c.text.names = {}, c.text.ink = c.text.previous = 2, c.text.spacing[2] = c.text.spacing[0] = 2;

        // 020A7814
        who = panel->side ? int(panel->side) - 1 : -1;
        std::optional<Change::Form> form;
        if (who >= 0) {
            const auto& r = panel->record(unsigned(who));
            form = Change::Form{uint8_t(r.species), uint8_t(r.color % 3), r.part()};
        }
        changed = Change::of(Change::Kind(s.state[changeAt]), form, int8_t(s.state[changeAt + 1]));
        auto known = s.collection();
        if (changed.kind == Change::grows) known.takePart(changed.before.species, changed.before.element);
        if (changed.kind == Change::color) known.addColor(changed.before.species, changed.after.color);
        if (changed.kind == Change::element) known.addKnownPart(changed.before.species, changed.after.element);
        s.keep(known);
        load(shell, changed.shell());
        shell.tracks[0].speed = Change::shellSpeed;
        shell.place = Change::shellPlace, shell.size = Change::shellSize, shell.angle = Change::shellTilt;
        for (auto& f : sparks) {  // 020A7DFC
            load(f, Change::spark);
            for (auto& t : f.tracks) t.loop = false;
            f.size = Change::sparkSize, f.shown = false;
        }

        // 020A7D98: a map of its own for the picture that the pen uncovers
        std::memset(c.memory.at(c.slot(5), pictureBytes), 0, pictureBytes);
        for (unsigned i = 0; i < 768; ++i) c.memory.writeHalf(c.slot(15) + 2 * i, uint16_t((c.memory.half(c.slot(17) + 2 * i) & 0xF000) | i));

        connect();
        for (const auto& p : changed.sprites())
            if (!sprites::addSprite(sprites, p.layer, p.x, p.y, p.record, p.data, host)) throw std::runtime_error("The evolution has too many sprites.");
        // 020A7AC4
        write(64, speciesName(changed.before.species));
        if (changed.kind != Change::grows) write(72, attackName(changed.before.species, changed.before.element));
        rules.emplace(*this);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        using Rules = incubator::Evolution;
        const auto step = rules->step();
        Rules::Input now;
        if (in.touching) pens = {incubator::Dot{in.x, in.y}, pens[0]};  // the last two places, also once it is lifted
        now.down = in.touching, now.wasDown = std::exchange(touched, in.touching);
        now.pen = pens[0], now.before = pens[1];
        now.confirm = in.pressed || in.newKeys & Input::a, now.any = in.pressed || in.newKeys;
        rules->update(now, *this);
        if (step == Rules::Step::rubbing) {
            shell.roll = uint16_t(256 * rules->tremble()), lower.offsets[2] = uint16_t(2 * rules->tremble());
            for (auto& f : sparks)  // 020A66A4
                if (f.tracks[0].finished) f.shown = false;
        }
        if (step == Rules::Step::turning || step == Rules::Step::telling) body.angle = parts[0].angle = rules->angle();
        for (auto* v : {&lower.brightness, &panel->registers.brightness}) *v = uint16_t((*v & 0xC000) | rules->cover());
        showHint();

        console.runSprites(sprites, host);
        panel->frame();
        advanceClips();
        world.aim();
        drawModels(3);
        console.blank();
        const bool over = rules->step() == Rules::Step::closed;
        if (over) panel->leave();
        return !over;
    }

    // --- What the rules ask for
    void sound(int number) { console.sound(1, unsigned(number)); }
    void music(int song) { console.sounds().stop(2), console.sounds().music(2, song); }
    void spark(int i, incubator::Dot at) {  // 020A66E4
        auto& f = sparks[unsigned(i)];
        f.place = world.near({at.x, at.y}), f.place.z -= 128;
        for (auto& t : f.tracks) t.frame = 0;
        f.shown = true;
    }
    void dab(incubator::Dot center) {
        auto& m = console.memory;
        const uint32_t tiles[]{console.slot(5), console.slot(7)}, maps[]{console.slot(15), console.slot(17)};
        incubator::glow::dab(center, [&](incubator::Dot at) {
            incubator::glow::reveal(at, [&](int layer, unsigned cell) { return m.half(maps[layer == 17] + 2 * cell); },
                                    [&](int layer, unsigned byte) { return *m.at(tiles[layer == 7] + byte, 1); },
                                    [&](unsigned byte, uint8_t value) { *m.at(tiles[0] + byte, 1) = value; });
        });
    }
    void change() {  // 020A6030: out of the white comes the new look
        remove(shell);
        for (auto& f : sparks) remove(f);
        std::memset(console.memory.at(console.slot(5), pictureBytes), 0, pictureBytes);
        become();
        if (who >= 0) {
            auto known = save.collection();
            panel->change([&](incubator::Chamber& chamber, auto&& rulesOf) {
                const auto i = unsigned(who);
                if (changed.kind == Change::grows) chamber.evolve(i, known, rulesOf);
                if (changed.kind == Change::color) chamber.changeColor(i, changed.after.color, known);
                if (changed.kind == Change::element) chamber.changePart(i, changed.after.element, known);
            });
            save.keep(known);
        }
        if (changed.kind == Change::grows) {  // 020A743C
            grown = true;
            std::memset(console.memory.at(console.slot(4) + 32 * 64, 256), 0, 256);
            write(72, speciesName(changed.after.species));
        }
        if (changed.kind == Change::element) write(72, attackName(changed.after.species, changed.after.element));
    }
    void tell() {  // 020A7344 and 020A87DC
        const auto& r = panel->stored[panel->placeOf(unsigned(std::max(who, 0)))];
        names[0].assign(r.name.begin(), r.name.end()), names[0].push_back(0xFFFF);
        const bool up = changed.kind == Change::grows;
        names[1] = speciesName(up ? changed.after.species : changed.before.species);
        const auto& other = changed.kind == Change::element ? changed.after : changed.before;
        if (!up) names[2] = attackName(other.species, other.element);
        for (unsigned i = 0; i < 3; ++i) console.text.names[i] = names[i].empty() ? nullptr : names[i].data();
        say(up ? 0x4C2 : 0x4C0);
        told = true;
    }

private:
    using Pictures = incubator::RingPictures;
    using Change = Pictures::Change;
    static constexpr uint32_t changeAt = 0x1BF8, pictureBytes = 0x6000, messageRow = 0x342, messageBytes = 4480;

    std::vector<sprites::Sprite> sprites;
    sprites::Host host;
    std::optional<incubator::Evolution> rules;
    Change changed;
    int who = -1;
    Figure shell, body;
    std::array<Figure, 4> sparks, parts;
    std::array<std::vector<uint16_t>, 3> names;
    std::array<incubator::Dot, 2> pens{};
    bool touched = false, told = false, hinted = false, grown = false;

    std::vector<uint16_t> speciesName(uint8_t species) const {
        return Console::textOf(Console::need(console.localized, 0x7D2, 80 * speciesTableRow(species), 80), 2);
    }
    void write(uint32_t row, const std::vector<uint16_t>& line) {  // 020A8E20
        const uint32_t buffer = console.memory.allocate(256);
        console.write(buffer, line, {2, 8, 1, 0, 0});
        console.memory.copy(buffer, console.slot(4) + 32 * row, 256);
    }
    void say(unsigned number) {  // 020A8B18, 020A8C24 and 020A8D44
        const uint32_t buffer = console.memory.allocate(32 * 30 * 6);
        console.write(buffer, console.message(number), {0, 30, 6, 0, 0});
        console.memory.copy(buffer, console.slot(4) + 32 * messageRow, messageBytes);
    }
    void showHint() {
        if (rules->hintVisible() == hinted) return;
        hinted = !hinted;
        if (hinted) say(0x4C1);
        else std::memset(console.memory.at(console.slot(4) + 32 * messageRow, messageBytes), 0, messageBytes);
    }
    void become() {  // 020A67FC
        const auto word = [this](uint32_t at) { return console.memory.word(at); };
        const auto& now = changed.after;
        const unsigned at = speciesTableRow(now.species);
        const uint32_t row = word(0x020837F4 + 4 * at);
        stand(body, row, now.color);
        body.size = int32_t(word(0x0206F1DC + 4 * at)) / 5;
        body.place = {0, int8_t(*console.memory.at(0x020B6164 + at, 1)) * 4096, 0};
        for (unsigned i = 0; i < 4; ++i)
            if (const uint32_t part = word(row + 152 + 16 * now.element + 4 * i)) stand(parts[i], part, now.color), parts[i].size = body.size, parts[i].place = body.place;
    }
    void connect() {
        host.callback = [this](uint32_t callback, sprites::Sprite& s) {
            const auto sign = [&](bool shown, uint32_t cell) {
                if (!shown) s.cell = 0, s.wait = s.words[0] = 0;
                else if (!s.words[0]) s.cell = cell, s.wait = s.words[0] = 1;
            };
            switch (callback) {
                case 0x0201D2F4: case 0x0201D2F8: case 0x020A88C0: return;
                case 0x020A88C4: s.cell = 0x020B61BC; return;
                case 0x020A8920: case 0x020A8994: s.cell = 0, s.words[0] = 0; return;
                case 0x020A88D4: sign(grown, 0x020B620C); return;
                case 0x020A8948: sign(!grown, 0x020B62FC); return;
                case 0x020A8930: s.wait = 1, s.script = 0x020B6294; return;
                case 0x020A8A7C: s.cell = 0, s.words[2] = 0; return;
                case 0x020A89A4: s.cell = hinted || told ? 0x020B6348 : 0; return;
                default: throw std::runtime_error("The evolution has a sprite with an unknown callback: " + std::to_string(callback));
            }
        };
    }
};

} // namespace app
