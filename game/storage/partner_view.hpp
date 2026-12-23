// The upper screen of every scene in the incubator (overlay 2, 02098388 and 02098208): the two Spectrobes of a chamber with
// their names, bars and friendship. The rules are in game/incubator/chamber.hpp, the pictures in partner_panel.hpp.
#pragma once

#include <cstring>

#include "../incubator/chamber.hpp"
#include "../incubator/panel_pictures.hpp"
#include "../incubator/partner_panel.hpp"
#include "../console/console.hpp"
#include "../console/storage.hpp"

namespace app {

class PartnerView {
public:
    using Panel = incubator::PartnerPanel;
    // Which scene shows the panel (+0x28)
    enum Scene : int { inside = 1, lights = 2, minerals = 3, evolution = 4, parts = 5, moving = 6, chambers = 7 };

    ScreenRegisters registers;
    incubator::Chamber chamber;
    unsigned number = 0;  // of the chamber
    uint32_t after = 0;   // where the sprites of the scene follow in the shadow
    uint32_t side = 0;    // 0 for both partners, or the one that the scene is about

    PartnerView(Console& c, Storage& s, int kind) : console(c), save(s), kind(kind) {
        auto& boxes = s.session.boxes;
        boxes.resize(sizeof(SpectrobeStorage));
        std::memcpy(stored.data(), boxes.data(), boxes.size());
        const bool fresh = kind == chambers && s.state[lastScene] == chambers;  // 020983CC
        number = fresh ? 0 : s.state[lastChamber];
        side = fresh || kind == 1 ? 0 : s.state[lastSide];

        for (unsigned i = 0; i < 4; ++i) {  // 02096130
            const auto places = incubator::Chamber::residents(stored, i);
            for (unsigned k = 0; k < 2; ++k) s.setHalf(0x1BE8 + 4 * i + 2 * k, places[k].value_or(0xFFFF));
        }
        // 02097698, 020972B4
        registers.control = 0x11C10, registers.layers = {0x106, 0x504, 0x705, 0x107};
        registers.blend = 0x1C42, registers.blendAlpha = 0x508;
        for (const auto& f : Panel::files) c.put(Console::need(c.localized, unsigned(f.number)), f.to < 32 ? c.slot(f.to) : f.to);
        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 2;
        names = c.memory.allocate(Panel::bufferBytes);
        host = c.spriteHost();
        host.callback = [this](uint32_t callback, sprites::Sprite& s) { run(callback, s); };
        pictures.half = [&c](uint32_t at) { return c.memory.half(at); };
        pictures.word = [&c](uint32_t at) { return c.memory.word(at); };
        show(side), enter(number);

        for (unsigned i = 0; i < 2; ++i) {  // 02096C7C
            placed = 0;
            for (const auto& p : Panel::sprites(int(i), record(i).level)) {
                add(halves[i], p, uint16_t(p.look == icons[i] ? i + 4 : 0));
                if (p.look == friendLook) ++placed;
            }
        }
        placed = 0;
        for (const auto& p : Panel::lights()) add(lamps, p, 0), ++placed;
    }

    // 020981E0 with 02096604: another chamber
    void enter(unsigned which) {
        number = which;
        registers.layers[3] = uint16_t((which + 1) << 8 | 7);
        const auto word = [this](uint32_t at) { return save.word(at); };
        incubator::Chamber::Saved saved;
        saved.light = save.state[0x15C8 + which];
        const auto left = int64_t(uint64_t(word(0x15D0 + 8 * which)) << 32 | word(0x15CC + 8 * which));
        if (left != -1) saved.left = left;
        if (const uint32_t until = word(0x15EC + 4 * which); until != ~0u) saved.untilFriendship = until;
        chamber.enter(stored, which, saved, [this](uint16_t species) { return incubator::Rules::decode(row(species)); });
        refresh();
        look();
    }
    // 020980F8: two others from the storage, while time goes on for those who live here
    void show(const std::array<std::optional<uint16_t>, 2>& places) {
        auto& all = others.emplace();
        for (unsigned i = 0; i < 2; ++i) {
            if (!places[i]) continue;
            auto& p = all[i].emplace();
            p.record = stored[*places[i]], p.rules = incubator::Rules::decode(row(p.record.species));
        }
        refresh(), look();
    }
    // 020976F8: somebody grows up, or takes on another color or part. `use` gets the chamber and the rules of a species.
    template <class Use>
    void change(Use&& use) {
        use(chamber, [this](uint16_t species) { return incubator::Rules::decode(row(species)); });
        refresh(), delay = Panel::nameDelay;
    }
    // Which bars are full now
    void refresh() {
        for (unsigned i = 0; i < 2; ++i) {
            const auto& r = record(i);
            const uint16_t values[]{r.maxHp, r.attack, r.defense};
            for (unsigned k = 0; k < 3; ++k) full[i][k] = Panel::full(values[k], rules(i).growth[k].limit, r.level);
        }
    }
    // 020980BC: 0 for both, else the partner in front
    void show(uint32_t which) {
        side = which;
        registers.layers[1] = uint16_t((which + 4) << 8 | 4);
        registers.control = which ? registers.control | 0x200 : registers.control & ~0x200u;
    }

    // 02098208. The scene has cleared the sprites already.
    void frame() {
        if (kind != chambers) {
            const auto before = chamber.untilFriendship;
            chamber.tick();
            if (before && *before && chamber.untilFriendship && !*chamber.untilFriendship) judge(), delay = Panel::nameDelay;
        }
        updateIcons();
        if (delay && !--delay) writeNames();
        uint32_t upper = Console::shadowSprites, &lower = after;  // all three lists fill the same screen
        after = upper + 0x400;
        const auto draw = [&](const std::vector<sprites::Sprite>& list) {
            sprites::drawList(list, 0, 0, upper, lower, [this](uint32_t at) { return console.memory.half(at); },
                              [this](uint32_t at, uint16_t v) { console.memory.writeHalf(at, v); });
        };
        for (auto& list : halves) sprites::runList(list, host);
        for (unsigned i = 0; i < 2; ++i)
            if (!(hidden & (i ? 1 : 2))) draw(halves[i]);
        for (auto& list : halves) sprites::settle(list);
        sprites::runList(lamps, host), draw(lamps), sprites::settle(lamps);
    }

    // 020982A8: what the next scene finds
    void leave() {
        save.state[lastScene] = uint8_t(kind), save.state[lastChamber] = uint8_t(number), save.state[lastSide] = uint8_t(side);
        if (kind == chambers) return;
        incubator::Chamber::Saved saved;
        const auto now = int64_t(save.chip.clock());
        if (kind == inside || kind == evolution) chamber.leave(stored, saved, now);
        else chamber.leaveAfterMoving(stored, number, saved, now);
        std::memcpy(save.session.boxes.data(), stored.data(), sizeof stored);
        const auto left = uint64_t(saved.left.value_or(-1));
        save.setWord(0x15CC + 8 * number, uint32_t(left)), save.setWord(0x15D0 + 8 * number, uint32_t(left >> 32));
        save.setWord(0x15EC + 4 * number, saved.untilFriendship.value_or(~0u));
    }
    // 02097AA8: the time that has passed since the player was here
    void catchUp() {
        const auto at = [&](uint32_t place) { return uint64_t(save.word(place)); };
        incubator::Chamber::Saved saved;
        if (const auto left = int64_t(at(0x15D0 + 8 * number) << 32 | at(0x15CC + 8 * number)); left != -1) saved.left = left;
        chamber.catchUp(saved, int64_t(save.chip.clock()));
    }

    const SpectrobeRecord& record(unsigned i) const {
        static const SpectrobeRecord nobody = [] { SpectrobeRecord r; r.name = {}; return r; }();
        return shown(i) ? shown(i)->record : nobody;
    }
    uint32_t placeOf(unsigned i) const { return chamber.partners[i] ? chamber.partners[i]->place : 0; }
    SpectrobeStorage stored{};

private:
    static constexpr uint32_t lastChamber = 0x1BE5, lastSide = 0x1BE6, lastScene = 0x1BE7;
    static constexpr uint32_t icons[2]{0x020B74A4, 0x020B74D4}, friendLook = 0x020B746C;

    Console& console;
    Storage& save;
    int kind;
    std::optional<std::array<std::optional<incubator::Partner>, 2>> others;
    std::array<std::vector<sprites::Sprite>, 2> halves{std::vector<sprites::Sprite>(20), std::vector<sprites::Sprite>(20)};
    std::vector<sprites::Sprite> lamps = std::vector<sprites::Sprite>(8);
    sprites::Host host;
    screens::ScreenHost pictures;
    Panel::Icons icon;
    std::array<Panel::Friend, 2> friends{};
    std::array<std::array<bool, 3>, 2> full{};
    int hidden = 3, delay = 0;
    uint32_t names = 0;
    unsigned placed = 0;  // which one of its kind a new sprite is

    const std::optional<incubator::Partner>& shown(unsigned i) const { return others ? (*others)[i] : chamber.partners[i]; }
    void look() {
        hidden = Panel::hidden(bool(shown(0)), bool(shown(1)));
        delay = Panel::nameDelay;
        judge();
    }
    Bytes row(uint16_t species) const { return Console::need(console.localized, 0x7D2, 80 * speciesTableRow(species), 80); }
    const incubator::Rules& rules(unsigned i) const {
        static const incubator::Rules none;
        return shown(i) ? shown(i)->rules : none;
    }
    const SpectrobeRecord* known(uint16_t person) const {  // 020121E8
        if (person)
            for (const auto& r : stored)
                if (r.number == person) return &r;
        return nullptr;
    }
    void judge() {  // 0209675C
        for (unsigned i = 0; i < 2; ++i) {
            const auto &one = record(i), &other = record(1 - i);
            friends[i] = Panel::friendOf(bool(shown(i)), known(one.friendNumber), bool(shown(1 - i)), one.friendNumber == other.number);
        }
    }
    void updateIcons() {  // 020966A4
        for (unsigned i = 0; i < 2; ++i) {
            const auto species = icon.update(i, record(i).species);
            if (!species) continue;
            console.put(Console::need(console.common, 0x79E, 512 * speciesTableRow(*species), 512), console.slot(13) + 32 * Panel::Icons::places[i]);
            console.put(Console::need(console.common, 0x7A4, 32 * rules(i).element, 32), console.slot(3) + 32 * (14 + i));
        }
    }
    void writeNames() {  // 020961F0
        std::memset(console.memory.at(names, Panel::bufferBytes), 0, Panel::bufferBytes);
        for (unsigned i = 0; i < 2; ++i) {
            if (!shown(i)) continue;
            const auto& r = record(i);
            const auto put = [&](unsigned line, std::vector<uint16_t> text, size_t most) {
                if (text.size() > most) text.resize(most);
                text.push_back(0xFFFF);
                console.write(names + 32 * uint32_t(Panel::lines[i][line]), text, {2, 32, 3, 0, 0});
            };
            put(0, {r.name.begin(), r.name.end()}, 15);
            put(1, Console::textOf(row(r.species), 2), 12);
            put(2, Console::textOf(Console::need(console.localized, 0x7D0, 54 * (Panel::attack(r.species, r.part()) - 1u), 54), 26), 11);
            if (const auto* other = known(r.friendNumber)) put(3, {other->name.begin(), other->name.end()}, 15);
        }
        console.memory.copy(names, Panel::buffer, Panel::bufferBytes);
    }

    // --- The sprites. `data` is the offset of what they follow in the original's data.
    void add(std::vector<sprites::Sprite>& list, const Panel::Sprite& p, uint16_t palette) {
        auto* s = sprites::addSprite(list, screens::lower, p.x, p.y, p.look, uint32_t(p.value), host, palette ? 2 : 0, palette);
        if (!s) throw std::runtime_error("The incubator has too many sprites.");
    }
    uint32_t value(uint32_t at) const {
        if (at == 337) return chamber.light;
        if (at >= 356) {
            const uint32_t k = (at - 356) / 160, i = (at - 356) / 80 % 2;
            if ((at - 356) % 80) return rules(i).growth[k].need;
            const auto& r = record(i);
            return uint8_t(k == 0 ? r.hpPoints : k == 1 ? r.attackPoints : r.defensePoints);
        }
        if (at >= 348) return uint32_t(friends[(at - 348) / 4]);
        if (at == 214 || at == 272) return rules((at - 214) / 58).element;
        const auto& r = record((at - 60) / 64);
        switch ((at - 60) % 64) {
            case 4: return r.maxHp;
            case 8: return r.attack;
            case 12: return r.defense;
            case 17: return r.level;
            default: throw std::runtime_error("A sprite of the incubator follows an unknown value.");
        }
    }
    void put(sprites::Sprite& s, const Panel::Picture& picture) {
        if (!s.buffer) s.buffer = console.memory.allocate(2 + 6 * Panel::most);
        uint32_t at = s.buffer;
        console.memory.writeHalf(at, uint16_t(picture.size()));
        for (const auto& t : picture)
            for (uint16_t half : {t.y, t.x, t.number}) console.memory.writeHalf(at += 2, half);
        s.cell = s.buffer;
    }
    void run(uint32_t callback, sprites::Sprite& s) {
        const uint32_t now = s.data ? value(s.data) : 0;
        const uint32_t k = s.data >= 356 ? (s.data - 356) / 160 : 0, i = s.data >= 356 ? (s.data - 356) / 80 % 2 : 0;
        const auto changed = [&] { return std::exchange(s.field38, now) != now; };
        switch (callback) {
            case 0x0201D2F4: case 0x0201D2F8: return;
            case 0x0209581C: s.field38 = now, put(s, Panel::frame(uint8_t(now), i)); return;
            case 0x020957E0: if (changed()) put(s, Panel::frame(uint8_t(now), i)); return;
            case 0x02095898: s.field38 = now, s.bytes48[0] = full[i][k], put(s, Panel::bar(uint8_t(now), i, full[i][k])); return;
            case 0x02095844:
                if (const bool other = s.bytes48[0] != uint8_t(full[i][k]); changed() || other)
                    s.bytes48[0] = full[i][k], put(s, Panel::bar(uint8_t(now), i, full[i][k]));
                return;
            case 0x02095904: s.field38 = now, put(s, Panel::background(uint8_t(now), i)); return;
            case 0x020958C8: if (changed()) put(s, Panel::background(uint8_t(now), i)); return;
            case 0x02095D7C: case 0x02095DF4: s.field38 = now, put(s, Panel::number(int(now), callback == 0x02095D7C)); return;
            case 0x02095D38: case 0x02095DB0: if (changed()) put(s, Panel::number(int(now), callback == 0x02095D38)); return;
            case 0x02096030:  // the sign of a friend who is here, then the one for somebody away
                s.script = console.memory.word(0x020B7484 + 4 * (2 * ((s.data - 348) / 4) + placed)), s.bytes48[0] = uint8_t(placed + 1);
                return;
            case 0x02096010: if (s.bytes48[0] != now) s.flags |= 1; return;
            case 0x02095FA0: incubator::runDigit(callback, s, uint8_t(3 * now + placed), pictures); return;
            default:
                if (!incubator::runDigit(callback, s, uint8_t(now), pictures)) throw std::runtime_error("The incubator has a sprite with an unknown callback: " + std::to_string(callback));
        }
    }
};

} // namespace app
