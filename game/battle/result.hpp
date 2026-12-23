#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

#include "../save/collection.hpp"
#include "../save/party.hpp"
#include "../core/resources.hpp"

// The scene after a won battle, "Seq_BtlRslt" in the game (ASUE, ARM9 overlay
// 8). Both partners that fought grow, and the player gets money and sometimes
// an item.
namespace spectrobes::battle {

struct BattleResult {
    static constexpr unsigned maximumLevel = 128;
    static constexpr uint32_t maximumMoney = 0x1000000;
    static constexpr uint8_t maximumItems = 99;
    static constexpr uint16_t firstItem = 47; // Of the battle items, see map/inventory.hpp.

    enum Trait : unsigned { health, attack, defense, traits };

    // One trait of one partner. It grows by `growth` for every `need` points.
    struct Growth {
        uint16_t shown = 0;   // The value on the screen, and the one that is saved.
        uint16_t limit = 0;   // Of the species.
        uint16_t reached = 0; // The value on the screen counts up to this.
        uint16_t points = 0, need = 0;
        uint16_t target = 0;  // The points count up to this.
        uint16_t growth = 0;
    };
    struct Partner {
        bool present = false;
        uint16_t hp = 0; // At the end of the battle. Nobody grows while knocked out.
        uint16_t level = 0;
        std::array<Growth, traits> growth{};

        bool mayGrow(Trait trait) const {
            return present && hp && level < maximumLevel && growth[trait].shown != growth[trait].limit;
        }
        // 020A2D08
        bool finished() const {
            return !present || !hp || level == maximumLevel ||
                   std::all_of(growth.begin(), growth.end(), [](const Growth& g) { return g.shown == g.limit; });
        }
    };

    // An opponent's 64-byte row of the localized pack's file 0x7C5.
    struct Reward {
        uint8_t points = 0; // For each trait of each partner.
        uint16_t money = 0, item = 0;
        uint8_t itemChance = 0; // In percent.

        static Reward decode(Bytes row) {
            if (!row.contains(0, 64)) return {};
            return {row.data[57], row.half(58), row.half(60), row.data[62]};
        }
    };

    enum class Step {
        fadeIn, begin, awardHealth, raiseHealth, raiseAttack, raiseDefense, rewards, money, item, proceed, askToContinue,
        leave, fadeOut, done
    };
    enum class Message { experience, money, item, askToContinue };
    enum class Exit : uint16_t { map, nextLayer, score };

    struct Input {
        bool pressed = false, held = false; // A
        bool left = false, right = false, tapped = false;
        int x = 0, y = 0;
        bool busy = false; // Bit 0 of 02089BA0 delays the start. Its meaning is not known.
    };

    // The battles that follow each other layer by layer ask whether to go on.
    struct Layers {
        bool active = false;
        uint8_t course = 0, cleared = 0; // save+0x1B7C and save+0x1B71
        bool complete() const {
            constexpr uint8_t lengths[] = {30, 50, 55, 60, 65, 70, 70};
            return cleared == lengths[course < 7 ? course : 0];
        }
    };

    Step step = Step::fadeIn;
    std::array<Partner, 2> partners{};
    uint16_t earnedPoints = 0;
    uint32_t earnedMoney = 0, shownMoney = 0, totalMoney = 0;
    std::optional<uint16_t> foundItem;
    Layers layers;
    Exit exit = Exit::map;
    int choice = 0; // 0 continues with the next layer, 1 stops.
    uint16_t brightness = 31;

    // 020A3040. `record` is the partner in the party, `row` its species' 80-byte
    // row of the file 0x7D2, and `hp` and `maxHp` come from the battle.
    void join(unsigned place, const SpectrobeRecord& record, Bytes row, uint16_t hp, uint16_t maxHp) {
        auto& partner = partners[place];
        partner = {};
        if (!record.species || !row.data) return;
        partner.present = true;
        partner.hp = hp;
        partner.level = record.level;
        auto trait = [&](unsigned offset, uint16_t value, uint16_t points) {
            return Growth{value, row.half(offset), value, points, row.half(offset + 4), points, row.half(offset + 2)};
        };
        partner.growth = {trait(28, maxHp, record.hpPoints), trait(36, record.attack, record.attackPoints),
                          trait(44, record.defense, record.defensePoints)};
    }

    // 020A2F24. Only the opponent that fell last can leave an item.
    template<class Random>
    void earn(const std::array<std::optional<Reward>, 3>& opponents, std::optional<unsigned> lastDefeated,
              Random&& random) {
        for (const auto& opponent : opponents) {
            if (!opponent) continue;
            earnedPoints = uint16_t(earnedPoints + opponent->points);
            earnedMoney += opponent->money;
        }
        if (!lastDefeated || !opponents[*lastDefeated]) return;
        const auto& last = *opponents[*lastDefeated];
        if (random(100) < last.itemChance) foundItem = last.item;
    }

    void begin(uint32_t money) { shownMoney = totalMoney = money; }

    // One frame: the current step, then the values on the screen.
    template<class Host>
    void tick(const Input& input, Host& host) {
        run(input, host);
        show(host);
    }
    // The step alone, for a screen whose sprites and windows count up what they show (result_sprites.hpp).
    template<class Host>
    void advance(const Input& input, Host& host) { run(input, host); }
    std::array<bool, traits> announced{};  // the points of this trait begin to run
    bool moneyAtOnce = false;

    // 020A2D78. Leaving writes the values on the screen, also to empty places.
    void save(std::array<SpectrobeRecord, 2>& records, Party& party, uint16_t leaderHp, uint32_t& money,
              bool itemUsed) const {
        party.hp = leaderHp;
        for (unsigned i = 0; i < 2; ++i) {
            const auto& partner = partners[i];
            auto& record = records[i];
            record.hp = partner.hp;
            record.maxHp = partner.growth[health].shown;
            record.hpPoints = partner.growth[health].points;
            record.attack = partner.growth[attack].shown;
            record.attackPoints = partner.growth[attack].points;
            record.defense = partner.growth[defense].shown;
            record.defensePoints = partner.growth[defense].points;
            record.level = uint8_t(partner.level);
        }
        money = shownMoney;
        auto count = [&](unsigned item) -> uint8_t* {
            const unsigned index = item - firstItem;
            return index < party.inventory.size() ? &party.inventory[index] : nullptr;
        };
        if (itemUsed) {
            if (auto* used = count(party.selectedItem); used && *used) --*used;
            party.selectedItem = 0;
        }
        if (!foundItem) return;
        if (auto* found = count(*foundItem); found && *found < maximumItems) ++*found;
    }

private:
    int16_t ticks = 0, held = 0;
    bool skipping = false;

    template<class Host>
    void run(const Input& input, Host& host) {
        const bool confirmed = input.pressed || input.tapped;
        switch (step) {
        case Step::fadeIn: // 020A1928
            if (!brightness) step = Step::begin;
            else --brightness;
            break;
        case Step::begin: // 020A1874
            if (input.busy) break;
            ticks = 60;
            step = Step::rewards;
            if (partners[0].finished() && partners[1].finished()) break;
            host.show(Message::experience);
            step = Step::awardHealth;
            break;
        case Step::awardHealth: // 020A1778
            if (waiting(confirmed)) break;
            award(health);
            step = Step::raiseHealth;
            break;
        case Step::raiseHealth: // 020A1390
            checkSkip(health, input.held);
            raise(health, host);
            if (ticks-- > 0) break;
            award(attack);
            step = Step::raiseAttack;
            break;
        case Step::raiseAttack: // 020A1114
            checkSkip(attack, input.held);
            raise(attack, host);
            if (ticks-- > 0) break;
            award(defense);
            step = Step::raiseDefense;
            break;
        case Step::raiseDefense: // 020A0E50
            checkSkip(defense, input.held);
            raise(defense, host);
            if (ticks > 0) --ticks;
            else if (confirmed) showMoney(host);
            break;
        case Step::rewards: // 020A1644
            if (!waiting(confirmed)) showMoney(host);
            break;
        case Step::money: // 020A0D8C
            if (!confirmed) break;
            moneyAtOnce = true;
            showItem(host);
            break;
        case Step::item: // 020A0D3C
            if (confirmed) step = Step::proceed;
            break;
        case Step::proceed: // 020A0C38
            if (layers.active && !layers.complete()) {
                choice = 0;
                host.show(Message::askToContinue);
                step = Step::askToContinue;
            } else {
                leave(layers.active ? Exit::score : Exit::map);
            }
            break;
        case Step::askToContinue: ask(input, host); break;
        case Step::leave: // 020A0968
            if (!waiting(confirmed)) step = Step::fadeOut;
            break;
        case Step::fadeOut: // 020A08C8
            if (brightness < 31) ++brightness;
            else step = Step::done;
            break;
        case Step::done: break;
        }
    }

    // A or a tap cuts a wait short.
    bool waiting(bool confirmed) {
        if (confirmed) ticks = 1;
        return ticks-- > 0;
    }

    void award(Trait trait) {
        ticks = 1;
        if (!earnedPoints) return;
        for (auto& partner : partners) {
            if (!partner.mayGrow(trait)) continue;
            partner.growth[trait].target = uint16_t(partner.growth[trait].target + earnedPoints);
            announced[trait] = true;
        }
        ticks = 60;
        if (trait != health) held = 0;
    }

    // Holding A for ten ticks skips the counting of this trait and the next ones.
    void checkSkip(Trait trait, bool holding) {
        if (!skipping) {
            held = int16_t(holding ? held + 1 : 0);
            if (held < 10) return;
        }
        // 020A1600. The last point still counts as usual, but there is at most one
        // more level this way. All further points wait for the next battle.
        ticks = 0;
        skipping = true;
        for (auto& partner : partners) {
            auto& growth = partner.growth[trait];
            if (growth.points < growth.target) growth.points = uint16_t(growth.target - 1);
        }
    }

    // One point per tick. Health grows at the needed number of points, attack and
    // defense only above it.
    template<class Host>
    void raise(Trait trait, Host& host) {
        for (unsigned i = 0; i < 2; ++i) {
            auto& partner = partners[i];
            auto& growth = partner.growth[trait];
            if (partner.level >= maximumLevel || growth.points >= growth.target) continue;
            ++growth.points;
            if (growth.points < growth.need + (trait != health)) continue;
            host.levelUp(i, trait); // 020A4514
            ++partner.level;
            growth.reached = uint16_t(growth.reached + growth.growth);
            if (partner.level >= maximumLevel) {
                for (auto& each : partner.growth) each.points = each.target = 0;
            } else if (growth.reached >= growth.limit) {
                growth.points = growth.target = 0;
            } else {
                growth.points = uint16_t(growth.points - growth.need);
                growth.target = uint16_t(growth.target - growth.need);
            }
        }
    }

    template<class Host>
    void showMoney(Host& host) {
        if (!earnedMoney) return showItem(host);
        host.show(Message::money);
        totalMoney += earnedMoney;
        step = Step::money;
    }
    template<class Host>
    void showItem(Host& host) {
        if (foundItem) host.show(Message::item);
        step = foundItem ? Step::item : Step::proceed;
    }

    // 020A09E0. Two buttons of 40 by 20 pixels. Touching one selects it, and
    // touching the selected one confirms it.
    template<class Host>
    void ask(const Input& input, Host& host) {
        auto choose = [&](int next) {
            host.sound(1);
            choice = next;
        };
        auto confirm = [&] {
            host.sound(choice ? 3 : 2);
            leave(choice ? Exit::score : Exit::nextLayer);
        };
        if (input.tapped) {
            auto touches = [&](int left) {
                return input.x >= left && input.x <= left + 40 && input.y >= 178 && input.y <= 198;
            };
            const int touched = touches(75) ? 0 : touches(155) ? 1 : -1;
            if (touched < 0) return;
            // The left button always sounds like a confirmation first.
            if (touched == 0) host.sound(2);
            if (touched == choice) confirm();
            else choose(touched);
            return;
        }
        if (input.left && choice == 1) choose(0);
        else if (!input.left && input.right && choice == 0) choose(1);
        if (input.pressed) confirm();
    }

    void leave(Exit next) {
        exit = next;
        ticks = 30;
        step = Step::leave;
    }

    // The sprites and labels. Values count up by one per frame and stop at the
    // limit of the species, even if a level went beyond it.
    template<class Host>
    void show(Host& host) {
        for (unsigned trait = 0; trait < traits; ++trait) { // 020A41EC
            if (!announced[trait]) continue;
            announced[trait] = false;
            for (unsigned i = 0; i < 2; ++i) {
                const auto& growth = partners[i].growth[trait];
                if (growth.target > growth.points) host.showGain(i, Trait(trait), uint8_t(earnedPoints));
            }
        }
        for (auto& partner : partners) { // 020A522C, 020A5104 and 020A4FDC
            if (!partner.present) continue;
            for (auto& growth : partner.growth)
                if (growth.shown != growth.reached && growth.shown < growth.limit) ++growth.shown;
        }
        if (shownMoney == totalMoney || shownMoney >= maximumMoney) return; // 020A4C68
        if (moneyAtOnce) {
            shownMoney = totalMoney;
        } else {
            host.sound(10);
            ++shownMoney;
        }
    }
};

} // namespace spectrobes::battle
