// Another custom part for a grown Spectrobe (Seq_VR_custom, overlay 2, 020A9C54 and 020A9118): the parts that the player has
// go around it.
#pragma once

#include "ring_screen.hpp"

namespace app {

class PartsScreen : public RingScreen {
public:
    PartsScreen(Console& c, Storage& s) : RingScreen(c, s, 0x80000, 0x10000, 0), windows(32) {
        // 020AAD1C and 020AAB24
        lower.layers = {0x902, 0xA00, 0xB01, 0xC03}, lower.blend = 0xE41, lower.blendAlpha = 0x40D;
        begin(PartnerView::parts, Pictures::partFiles, 0x020AAAB0);

        // 020AA0D4 with 020AA3DC and 020AA258
        if (panel->side) {
            const auto& r = panel->record(panel->side - 1);
            wearer.species = uint8_t(r.species), wearer.color = uint8_t(r.color % 3), wearer.element = r.part();
        }
        wearer.find();
        auto known = s.collection();
        owned = known.partsToWear(wearer.species);
        for (const auto part : owned) counts.push_back(known.partCounts[wearer.numbers[part] - 1u]);
        loadModels();
        for (unsigned i = 0; i < 5; ++i) text[i] = c.memory.allocate(24);
        keep(text[0], Console::textOf(Console::need(c.localized, 0x7D2, 80 * speciesTableRow(wearer.species), 80), 2));
        keep(text[1], partName(wearer.element));
        for (unsigned i = 0; i < 3; ++i) keep(text[2 + i], i < owned.size() ? partName(owned[i]) : std::vector<uint16_t>{0, 0xFFFF});
        ring = Ring(uint8_t(owned.size()), turnFrames);

        connect();
        state.second = wearer.element;
        add(Pictures::partSprites());
        for (const auto& p : Pictures::partWindows(!owned.empty()))
            if (!sprites::addWindow(windows, p.layer, 0, uint16_t(p.y), p.record, p.data, host)) throw std::runtime_error("The parts have too many windows.");
        if (owned.empty()) std::memset(c.memory.at(0x06005578, 6), 0, 6);
        c.sound(1, 148);
        c.blank();
    }

    bool frame(const Input& in) override {
        const bool on = run(in);
        placeRing();
        body.angle = uint16_t(body.angle + Pictures::turning);
        worn[wearer.element].angle = body.angle;
        advanceClips();
        drawModels(3);
        console.blank();
        if (!on) panel->leave();
        return on;
    }
    // Whether the evolution follows, in which the Spectrobe takes on the part
    bool changed() const { return accepted; }

private:
    static constexpr uint32_t changeAt = 0x1BF8;
    static constexpr int pause = 60;

    std::vector<sprites::Window> windows;
    Pictures::Wearer wearer;
    std::vector<uint8_t> owned, counts;  // the parts on the ring, and how many there are of each
    Figure body;
    std::array<Figure, 3> worn, offered;
    int32_t size = 0;
    std::array<uint32_t, 5> text{};
    std::vector<uint16_t> number;
    bool accepted = false;

    void keep(uint32_t to, const std::vector<uint16_t>& line) {
        for (unsigned i = 0; i < 11 && i < line.size(); ++i) console.memory.writeHalf(to + 2 * i, line[i]);
        console.memory.writeHalf(to + 22, 0xFFFF);
    }
    std::vector<uint16_t> partName(unsigned part) const {
        return Console::textOf(Console::need(console.localized, 0x7D0, 54 * (wearer.numbers[part] - 1u), 54), 4);
    }
    void loadModels() {
        const auto half = [this](uint32_t at) { return console.memory.half(at); };
        const auto word = [this](uint32_t at) { return console.memory.word(at); };
        const unsigned at = speciesTableRow(wearer.species);
        const uint32_t row = word(0x020837F4 + 4 * at);
        size = int32_t(word(0x0206F1DC + 4 * at)) / 6;
        stand(body, row, wearer.color);
        body.place = Pictures::wearer, body.size = size;
        const auto add = [&](Figure& f, int element, bool onRing) {
            const auto part = Pictures::partOf(row, element, wearer.color, onRing, half, word);
            if (!part) return;
            load(f, part.model);
            choose(f, 0, part.bone);
        };
        for (unsigned i = 0; i < 3; ++i) {  // 020AA7A8 and 020AA6EC
            auto& f = worn[i];
            add(f, int(i), false);
            f.tracks[0].speed = 2048, f.axis = 1;
            f.place = body.place, f.size = size, f.shown = i == wearer.element;
        }
        for (unsigned i = 0; i < owned.size(); ++i) add(offered[i], owned[i], true);  // 020AA57C
    }
    void placeRing() {
        for (unsigned i = 0; i < owned.size(); ++i) {
            const auto shown = Pictures::part(ring.position(i, Ring::parts, world.angles), ring.held() == uint8_t(i), size);
            offered[i].place = shown.place, offered[i].size = shown.size;
        }
    }

    std::optional<uint8_t> touched(int x, int y) const override { return Ring::partAt(uint8_t(owned.size()), x, y); }
    void step(const Input& in) override {  // 020A920C
        act(in);
        sprites::runWindows(windows, host), sprites::settleWindows(windows);
    }
    void act(const Input& in) {  // the table at 020B63A4
        switch (state.step) {
            case 0: state.step = Step::choose; break;
            case Step::choose: turn(in); break;
            case Step::ask: state.step = Step::accepted; break;  // the button asks
            case Step::back:
                if (++waited > pause) task = Task::fadeOut;
                break;
            case Step::confirmed:
                if (++waited > pause) {  // 020A9B38
                    const auto wanted = owned[ring.front()];
                    save.state[changeAt] = Pictures::Change::element, save.state[changeAt + 1] = wanted;
                    auto known = save.collection();
                    known.exchangePart(wearer.species, wearer.element, wanted);
                    save.keep(known);
                    accepted = true, task = Task::fadeOut;
                }
                break;
            default: break;
        }
    }

    void connect() {
        auto& m = console.memory;
        auto& h = pictures.screen;
        h.buffer = [&m](unsigned bytes, uint32_t) { return m.allocate(bytes); };
        h.insertNumber = [this](const uint16_t* digits, unsigned count) { number.assign(digits, digits + count); };
        h.text = [this, &m](uint32_t to, uint32_t from, const screens::ScreenHost::Text& t) {
            console.write(to, from ? Console::line([&](unsigned i) { return m.half(from + 2 * i); }) : number, t);
        };
        pictures.erase = pictures.blank = [&m](uint32_t at, unsigned bytes) { std::memset(m.at(at, bytes), 0, bytes); };
        pictures.show = pictures.move = [&m](uint32_t from, uint32_t to, unsigned bytes) { m.copy(from, to, bytes); };

        host.windowCallback = [this](uint32_t callback, sprites::Window& w) {
            if (callback == 0x0201CAB0) return;
            const unsigned front = ring.front();
            const uint32_t from = w.data == 0x1324 ? text[0] : w.data == 0x133C ? text[1] : text[2 + front];
            if (!incubator::runPanelWindow(callback, w, from, front < counts.size() ? counts[front] : 0, pictures))
                throw std::runtime_error("The parts have a window with an unknown callback: " + std::to_string(callback));
        };
    }
};

} // namespace app
