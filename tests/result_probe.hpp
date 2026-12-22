#pragma once

#include <cassert>
#include <cstring>
#include <vector>

#include "../game/battle/result.hpp"

namespace result_test {

using namespace spectrobes;
using namespace spectrobes::battle;
using Step = BattleResult::Step;

// Every event as a kind, up to two indices and a value.
struct Host {
    std::vector<int> events;
    void sound(int id) { events.insert(events.end(), {0, id, 0, 0}); }
    void show(BattleResult::Message message) { events.insert(events.end(), {1, int(message), 0, 0}); }
    void levelUp(unsigned partner, BattleResult::Trait trait) { events.insert(events.end(), {2, int(partner), int(trait), 0}); }
    void showGain(unsigned partner, BattleResult::Trait trait, int points) {
        events.insert(events.end(), {3, int(partner), int(trait), points});
    }
};

// One partner earns 25 points with 10 needed for a level, and no more than one
// point of attack fits below the limit.
inline void testResult() {
    std::array<uint8_t, 80> row{};
    row[0] = 1;
    row[28] = 200, row[30] = 5, row[32] = 10; // Health: limit, growth, need.
    row[36] = 51, row[38] = 3, row[40] = 10;
    row[44] = 200, row[46] = 2, row[48] = 10;
    SpectrobeRecord record;
    record.species = 1, record.attack = 50, record.defense = 60, record.level = 7;
    BattleResult result;
    result.join(0, record, {row.data(), row.size()}, 30, 100);
    result.earn({BattleResult::Reward{25, 40, 48, 100}}, 0, [](unsigned) { return 99u; });
    result.begin(1000);
    Host host;
    BattleResult::Input input;
    for (int i = 0; i < 2000 && result.step != Step::done; ++i) {
        input.pressed = result.step >= Step::raiseDefense && i % 100 == 0;
        result.tick(input, host);
    }
    assert(result.step == Step::done && result.exit == BattleResult::Exit::map);
    std::array<SpectrobeRecord, 2> records{record};
    Party party;
    uint32_t money = 0;
    result.save(records, party, 80, money, false);
    assert(records[0].maxHp == 110 && records[0].hpPoints == 5);
    assert(records[0].attack == 51 && records[0].attackPoints == 0);
    assert(records[0].defense == 64 && records[0].defensePoints == 5);
    assert(records[0].level == 12 && money == 1040 && party.inventory[1] == 1);
}

#ifdef REFERENCE_TEST
struct State {
    BattleResult result;
    std::array<SpectrobeRecord, 2> records{};
    Party party;
    uint32_t money = 0;
};
// p: money, layers active, course, cleared, last defeated or -1, roll, then for
// each partner hp and maximum, then whether each opponent takes part.
extern "C" State* resultCreate(const int* p, const uint8_t* records, const uint8_t* species, const uint8_t* opponents) {
    auto* s = new State;
    std::memcpy(s->records.data(), records, sizeof s->records);
    auto& result = s->result;
    for (unsigned i = 0; i < 2; ++i)
        result.join(i, s->records[i], {species + 80 * i, 80}, uint16_t(p[6 + 2 * i]), uint16_t(p[7 + 2 * i]));
    std::array<std::optional<BattleResult::Reward>, 3> rewards;
    for (unsigned i = 0; i < 3; ++i)
        if (p[10 + i]) rewards[i] = BattleResult::Reward::decode({opponents + 64 * i, 64});
    result.earn(rewards, p[4] < 0 ? std::nullopt : std::optional<unsigned>(p[4]), [&](unsigned limit) {
        assert(limit == 100);
        return unsigned(p[5]);
    });
    result.begin(uint32_t(p[0]));
    result.layers = {bool(p[1]), uint8_t(p[2]), uint8_t(p[3])};
    return s;
}
extern "C" void resultDestroy(State* s) { delete s; }
// in: pressed, held, left, right, tapped, x, y, busy. Returns the number of values in `events`.
extern "C" int resultTick(State* s, const int* in, int* events) {
    Host host;
    s->result.tick({bool(in[0]), bool(in[1]), bool(in[2]), bool(in[3]), bool(in[4]), in[5], in[6], bool(in[7])}, host);
    std::copy(host.events.begin(), host.events.end(), events);
    return int(host.events.size());
}
extern "C" int resultRead(const State* s, int* out) {
    const auto& r = s->result;
    int* at = out;
    for (int value : {int(r.step), int(r.exit), r.choice, int(r.brightness), int(r.shownMoney), int(r.totalMoney)}) *at++ = value;
    for (const auto& partner : r.partners) {
        *at++ = partner.level;
        for (const auto& g : partner.growth)
            for (int value : {g.shown, g.reached, g.points, g.target}) *at++ = value;
    }
    return int(at - out);
}
// Writes the records back, then the leader's health, money, selected item and inventory.
extern "C" void resultSave(State* s, int leaderHp, int itemUsed, int selected, uint8_t* inventory, uint8_t* records, int* out) {
    s->party.selectedItem = uint8_t(selected);
    std::memcpy(s->party.inventory.data(), inventory, s->party.inventory.size());
    s->result.save(s->records, s->party, uint16_t(leaderHp), s->money, itemUsed);
    std::memcpy(inventory, s->party.inventory.data(), s->party.inventory.size());
    std::memcpy(records, s->records.data(), sizeof s->records);
    out[0] = s->party.hp, out[1] = int(s->money), out[2] = s->party.selectedItem;
}
#endif

} // namespace result_test
