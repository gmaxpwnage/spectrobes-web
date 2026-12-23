// The scene after a won battle (Seq_BtlRslt, overlay 8, 020A1CA0 and 020A19C4): what it loads, its frame and its messages, on
// top of the counting in game/battle/result.hpp and the pictures in result_sprites.hpp. The partners grow, and the player gets
// money and sometimes an item.
#pragma once

#include "../game/battle/field_battle.hpp"
#include "../game/battle/lineup.hpp"
#include "../game/battle/result_sprites.hpp"
#include "../game/tile_list.hpp"
#include "picture_host.hpp"
#include "screen.hpp"
#include "storage.hpp"

namespace app {

// Both teams stay in the state of the game after a battle, 888 bytes for each side.
struct Aftermath {
    static constexpr uint32_t teams = 0x990, teamSize = 888, placeSize = 112;
    static constexpr uint32_t itemUsed = 0x312, lastDefeated = 0x358;  // here the place in the state, not its address

    static uint32_t place(unsigned side, unsigned at) { return teams + teamSize * side + placeSize * at; }
    // 0209C4DC and what the battle notes on the way. `side` is the player's own number, which has the first record.
    static void keep(Storage& save, const battle::Combat& combat, const battle::Records& records, unsigned local, const std::array<battle::Lineup, 2>& lineups) {
        for (unsigned i = 0; i < 2; ++i) {
            const unsigned side = i ? 1 - local : local;
            uint32_t fallen = 0;
            for (unsigned at = 0; at < 3; ++at) {
                const auto& member = lineups[side].members[at];
                const uint32_t to = place(side, at);
                save.setHalf(to + 36, member.affinity), save.setHalf(to + 44, member.kind), save.setHalf(to + 46, member.species);
                save.setHalf(to + 48, uint16_t(combat.teams[side].hp[at])), save.setHalf(to + 50, member.maxHp);
                if (member.kind && records.sides[side].defeatedUnit == member.identifier) fallen = to;
            }
            save.setHalf(teams + teamSize * side + itemUsed, records.sides[side].battleFlags);
            save.setWord(teams + teamSize * side + lastDefeated, fallen);
        }
        save.setHalf(0x10CC, local), save.setHalf(0x10CE, 1 - local);
    }
};

class ResultScreen : public Screen {
public:
    ResultScreen(Console& c, Storage& s)
        : console((c.begin(8), c)), save(s), sprites(40), tiles(30), windows(20) {
        // 020A2A9C
        upper.control = 0x11F00, upper.layers = {0x3000, 0x3101, 0x3202, 0x3303};
        lower.control = 0x11F00, lower.layers = {0x1000, 0x1101, 0x1202, 0x1303};
        upper.blend = 0x1E41, upper.blendAlpha = 0x0A06, lower.blend = 0x1E41, lower.blendAlpha = 0x0A03;
        upper.brightness = lower.brightness = 0x401F;
        c.placeLayers(upper, lower);
        begin();
        c.text.spacing = {}, c.text.names = {}, c.text.ink = c.text.previous = 2;
        c.textPalette(0, 2, 0), c.textPalette(0, 0, 1);
        load();
        connect();
        for (const auto& p : battle::result::placements) add(p);
        std::memset(c.memory.at(c.slot(8) + 32 * noteRow, 4096), 0, 4096);
        c.sound(0, 24);
        c.blank();
    }

    bool frame(const Input& in) override {
        console.clearSprites();
        using Step = battle::BattleResult::Step;
        battle::BattleResult::Input keys;
        keys.pressed = in.newKeys & Input::a, keys.held = in.keys & Input::a;
        keys.left = in.newKeys & Input::left, keys.right = in.newKeys & Input::right;
        keys.tapped = in.pressed, keys.x = in.x, keys.y = in.y;
        rules.advance(keys, *this);
        // The pictures count on what they show themselves.
        view.partners = rules.partners, view.moneyReached = int32_t(rules.totalMoney), view.choice = int16_t(rules.choice);
        for (unsigned i = 0; i < rules.announced.size(); ++i)
            if (std::exchange(rules.announced[i], false)) view.flags |= int16_t(1 << i);
        if (std::exchange(rules.moneyAtOnce, false)) view.flags |= 16;
        upper.brightness = lower.brightness = uint16_t(0x4000 | rules.brightness);

        console.runSprites(sprites, spriteHost);
        sprites::runTiles(tiles, tileHost);
        sprites::runWindows(windows, spriteHost);
        sprites::drawTiles(tiles, tileHost, [this](uint32_t at, unsigned) { return console.memory.half(at); },
                           [this](uint32_t at, unsigned, uint16_t value) { console.memory.writeHalf(at, value); });
        sprites::settleTiles(tiles), sprites::settleWindows(windows);
        rules.partners = view.partners, rules.shownMoney = uint32_t(view.money);
        console.blank();
        sprites::drawWindows(windows, [this](uint32_t, uint32_t from, uint32_t to, uint32_t bytes) { console.memory.copy(from, to, bytes); });
        if (rules.step != Step::done) return true;
        finish();
        return false;
    }
    const ScreenRegisters& registers(bool second) const override { return second ? lower : upper; }
    battle::BattleResult::Exit exit() const { return rules.exit; }

    // --- What the counting asks for

    void show(battle::BattleResult::Message message) {
        using Message = battle::BattleResult::Message;
        const bool question = message == Message::askToContinue;
        if (question) view.flags |= 32, view.choice = 0;
        sprites::addWindow(windows, 8, 0, question ? questionRow : noteRow,
                           message == Message::experience ? 0x020B25FC : message == Message::money ? 0x020B256C : question ? 0x020B2578 : 0x020B25F0,
                           1, spriteHost);
    }
    void levelUp(unsigned partner, unsigned trait) {
        view.placing = trait;
        addSprite(battle::result::lower, partner ? 256 : -64, 40, 0x020B2614);
    }
    void sound(unsigned number) { console.sound(1, number); }

private:
    using Sprite = sprites::Sprite;
    using Window = sprites::Window;
    using Text = screens::ScreenHost::Text;
    using Member = battle::ResultScreen::Member;
    static constexpr uint16_t noteRow = 864, questionRow = 832;

    Console& console;
    Storage& save;
    battle::BattleResult rules;
    battle::ResultScreen view;
    battle::ResultHost host;
    std::vector<Sprite> sprites;
    std::vector<sprites::TileRect> tiles;
    std::vector<Window> windows;
    sprites::Host spriteHost;
    sprites::TileHost tileHost;
    std::array<sprites::TileLayer, 8> maps{};
    ScreenRegisters upper, lower;
    std::vector<uint16_t> name;  // that a message puts in

    uint32_t keep(Bytes from) {
        const uint32_t to = console.memory.allocate(uint32_t(from.size));
        return console.put(from, to), to;
    }
    std::array<SpectrobeRecord, 2> records() const {
        std::array<SpectrobeRecord, 2> all;
        std::memcpy(static_cast<void*>(all.data()), &save.state[0x1164], sizeof all);
        return all;
    }
    Party party() const { return *Party::decode({save.state.data(), 0x1600}); }
    uint32_t team(bool other) const { return Aftermath::place(save.half(other ? 0x10CE : 0x10CC), 0); }

    // 020A2B68: 020A324C, 020A3040 and 020A2F24
    void begin() {
        const auto member = [this](uint32_t at) {
            return Member{save.half(at + 44), save.half(at + 46), save.half(at + 48), save.half(at + 50), save.half(at + 36)};
        };
        std::array<std::optional<battle::BattleResult::Reward>, 3> rewards;
        for (unsigned i = 0; i < 3; ++i) {
            view.team[i] = member(team(false) + Aftermath::placeSize * i), view.foes[i] = member(team(true) + Aftermath::placeSize * i);
            if (view.foes[i].kind != Member::krawl) continue;
            const auto row = Console::need(console.localized, 0x7C5, 64 * krawlRow(view.foes[i].number), 64);
            rewards[i] = battle::BattleResult::Reward::decode(row), view.opponents[i] = keep(row);
        }
        const auto own = records();
        for (unsigned i = 0; i < 2; ++i) {
            view.records[i] = keep({&save.state[0x1164 + 64 * i], 64});
            if (!own[i].species) continue;
            const auto row = Console::need(console.localized, 0x7D2, 80 * speciesTableRow(own[i].species), 80);
            view.species[i] = keep(row), view.category[i] = row.half(78) & 7;
            rules.join(i, own[i], row, view.team[i + 1].health, view.team[i + 1].limit);
        }
        const uint32_t last = save.word(team(true) + Aftermath::lastDefeated);
        const auto fallen = last ? std::optional<unsigned>((last - team(true)) / Aftermath::placeSize) : std::nullopt;
        rules.earn(rewards, fallen && *fallen < 3 ? fallen : std::nullopt, [this](unsigned limit) { return console.random(limit); });
        rules.begin(save.word(0x12E4));
        rules.layers = {save.half(0x10AA) == 1, save.state[0x1B7C], save.state[0x1B71]};
        view.partners = rules.partners;
        view.money = view.moneyReached = int32_t(rules.totalMoney), view.reward = int32_t(rules.earnedMoney);
        view.item = rules.foundItem ? *rules.foundItem : -1;
        view.gained.fill(rules.earnedPoints);
        view.encounter = save.half(0x10AA), view.encounterGroup = save.half(0x10B2), view.layers = save.state[0x1B71];
    }
    static unsigned krawlRow(uint16_t number) {
        const auto row = speciesRow(3, number);
        if (!row) throw std::runtime_error("The battle had an enemy that is not known.");
        return *row;
    }
    // 020A2D78. The empty places get zeros as well.
    void finish() {
        auto own = records();
        auto all = party();
        uint32_t money = 0;
        rules.save(own, all, view.team[0].health, money, save.half(team(false) + Aftermath::itemUsed) & 1);
        std::memcpy(&save.state[0x1164], own.data(), sizeof own);
        save.setHalf(0x15FC, all.hp), save.setWord(0x12E4, money);
        std::copy(all.inventory.begin(), all.inventory.end(), &save.state[0x1554]);
        save.state[0x1579] = all.selectedItem;
    }

    void load() {  // 020A27B0
        constexpr unsigned all[][2]{{0x746, 0}, {0x742, 4}, {0x74C, 14}, {0x74B, 15}, {0x74A, 16}, {0x749, 17}, {0x745, 1}, {0x741, 12},
                                    {0x748, 2}, {0x744, 8}, {0x750, 18}, {0x74F, 19}, {0x74E, 20}, {0x74D, 21}, {0x747, 3}, {0x743, 13}};
        for (const auto& [file, slot] : all) console.put(Console::need(console.localized, file), console.slot(slot));
        console.put(Console::need(console.common, 0x7A4, 0, 4 * 32), console.slot(1) + 32 * 9);
        console.put(Console::need(console.common, 0x7A4, 0, 4 * 32), console.slot(3) + 32 * 12);
    }
    void addSprite(uint32_t screen, int x, int y, uint32_t record) {
        if (!sprites::addSprite(sprites, screen, x, int16_t(y), record, 1, spriteHost)) throw std::runtime_error("The result has too many sprites.");
    }
    void add(const screens::Placement& p) {
        view.placing = p.placing;
        if (p.kind == screens::Placement::sprite) addSprite(p.layer, p.x, p.y, p.record);
        else if (p.kind == screens::Placement::tiles) sprites::addTiles(tiles, p.layer, uint16_t(p.x), uint16_t(p.y), p.record, tileHost, 1);
        else sprites::addWindow(windows, p.layer, uint32_t(p.x), uint16_t(p.y), p.record, 1, spriteHost);
    }

    void connect() {
        auto& m = console.memory;
        host.screen = pictureHost(console, name);
        host.screen.text = [usual = host.screen.text](uint32_t to, uint32_t from, const Text& t) { usual(to, from ? from : 0x020B0740, t); };  // 0: the title of the player's side
        const auto picture = [this](unsigned file, unsigned row, unsigned layer, uint16_t tile) {
            console.put(Console::need(console.common, file, 512 * row, 512), console.slot(layer) + 32 * tile);
        };
        host.icon = [picture](uint16_t number, unsigned layer, uint16_t tile) { picture(0x79E, speciesTableRow(number), layer, tile); };
        host.krawlIcon = [this, picture](uint16_t number, uint16_t tile, uint16_t palette) {
            const unsigned row = krawlRow(number), colors = console.memory.half(0x0206EFF8 + 2 * row);
            picture(0x79B, row, 12, tile);
            console.put(Console::need(console.common, 0x7A1, 32 * colors, 32), console.slot(1) + 32 * palette);
        };
        host.clearIcon = [this](uint16_t tile) { std::memset(console.memory.at(console.slot(12) + 32 * tile, 512), 0, 512); };
        host.palette = [&m](uint32_t buffer, uint16_t palette) {
            for (unsigned i = 1; i <= 4; ++i) m.writeHalf(buffer + 6 * i, uint16_t(palette << 12 | (m.half(buffer + 6 * i) & 0xFFF)));
        };

        spriteHost = console.spriteHost();
        spriteHost.callback = [this, usual = spriteHost.callback](uint32_t callback, Sprite& s) {
            if (!battle::runResultSprite(callback, s, view, host)) usual(callback, s);
        };
        spriteHost.windowCallback = [this](uint32_t callback, Window& w) { runWindow(callback, w); };
        for (unsigned slot = 14; slot < 22; ++slot) maps[slot - 14] = {console.slot(slot < 18 ? 4 : 8), 2, console.slot(slot), 2048, 0, 0, 32, 32};
        tileHost.layer = [this](uint32_t slot) -> const sprites::TileLayer& { return maps.at(slot - 14); };
        tileHost.read = spriteHost.read;
        tileHost.callback = [this](uint32_t callback, sprites::TileRect& t) {  // the callbacks see it as a window
            static_assert(sizeof(Window) == sizeof t);
            Window w;
            std::memcpy(static_cast<void*>(&w), &t, sizeof w);
            runWindow(callback, w);
            std::memcpy(static_cast<void*>(&t), &w, sizeof w);
        };
        const auto command = [](uint32_t command) {  // these give back the memory of a text
            if (command != 0x020A3620 && command != 0x020A35F4) throw std::runtime_error("The result has pictures with an unknown command: " + std::to_string(command));
            return true;
        };
        tileHost.command = [command](uint32_t at, sprites::TileRect&) { return command(at); };
        spriteHost.command = [this, command](uint32_t at, Sprite& s) {
            const auto next = [&] { return console.memory.word(std::exchange(s.script, s.script + 4)); };
            // The scripts place these a distance from where they began, and wait.
            if (at == 0x020A35AC) {
                s.y = int32_t((s.words[0] + next()) << 16), s.wait = uint16_t(next() & 255);
                return false;
            }
            if (at == 0x020A3528) {
                s.wait = uint16_t(next() & 255), s.cell = next();
                s.x = int32_t((s.words[0] + next()) << 16), s.y = int32_t((s.words[1] + next()) << 16);
                return false;
            }
            return command(at);
        };
        spriteHost.windowCommand = [command](uint32_t at, Window&) { return command(at); };
        tileHost.error = [] { throw std::runtime_error("The result has a number beside its layer."); };
    }
    void runWindow(uint32_t callback, Window& w) {
        if (callback != battle::result::idle && !battle::runResultWindow(callback, w, view, host)) throw std::runtime_error("The result has a window with an unknown callback: " + std::to_string(callback));
    }
};

} // namespace app
