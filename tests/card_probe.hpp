#pragma once

#include <cassert>
#include <vector>

#include "../game/card.hpp"
#include "collection_probe.hpp"

namespace card_test {

using namespace spectrobes;

struct CardHost {
    std::vector<int> sounds;
    void sound(int id) { sounds.push_back(id); }
};

inline void testCards() {
    using State = CardReader::State;
    CardCodes codes;
    codes.sides = {{{0, 1, 2, 3}, {1, 0, 3, 2}, {3, 2, 0, 1}, {2, 0, 1, 3}}};
    codes.holes[7] = {4, 5, 15};
    codes.side[7] = 1;
    CardHost host;
    CardReader reader(codes);
    auto tap = [&](int x, int y) { reader.update({x, y, true}, host); };
    auto corners = [&] { tap(246, 10), tap(5, 5), tap(5, 5), tap(0, 191), tap(255, 182), reader.update({}, host); };

    // The same corner twice counts once. The last hole is wrong at first.
    corners();
    assert(reader.current() == State::holes && reader.tapCount() == 4 && reader.place(2) == 3);
    tap(53, 46), tap(103, 46), tap(153, 46), reader.update({}, host);
    assert(reader.current() == State::refused);
    for (int i = 0; i < 120; ++i) reader.update({}, host);
    assert(reader.current() == State::waiting);
    tap(0, 0);
    assert(reader.current() == State::corners && !reader.tapCount());
    corners();
    tap(53, 46), tap(103, 46), tap(203, 146), reader.update({}, host);
    assert(reader.current() == State::found && reader.card() == 7 && host.sounds.back() == 153);

    Collection collection;
    std::array<uint8_t, 35> items{};
    std::array<uint8_t, 72> minerals{};
    std::array<uint8_t, cardCount> uses{};
    uint8_t chosen = 0;
    const CardOwner owner{collection, items, minerals, chosen, uses};
    CardPrize prize;
    prize.kind = CardPrize::ultimate, prize.item = 57, prize.limit = 255;
    assert(redeem(prize, 7, {}, false, 0, owner) == CardResult::tooEarly && !uses[7]);
    assert(redeem(prize, 7, {}, true, 0, owner) == CardResult::given && items[10] == 1 && chosen == 57);
    assert(redeem(prize, 7, {}, true, 0, owner) == CardResult::used);
    assert(redeem(prize, 8, {}, true, 0, owner) == CardResult::owned);
    prize.kind = CardPrize::spectrobe, prize.item = 101, prize.partItem = 3;
    assert(redeem(prize, 9, {0, 4, 60}, true, 0, owner) == CardResult::given);
    assert(collection.stored[0].species == 101 && collection.stored[0].part() == 2 && collection.stored[0].secondsLeft == 60);
}

} // namespace card_test

struct CardScene {
    card_test::CardHost host;
    spectrobes::CardCodes codes;
    spectrobes::CardReader reader{codes};
};

extern "C" {

__declspec(dllexport) CardScene* cardCreate(const uint8_t* sides, const uint8_t* holes, const uint8_t* side) {
    auto* scene = new CardScene;
    for (auto& order : scene->codes.sides) for (auto& place : order) place = *sides++;
    for (auto& card : scene->codes.holes) for (auto& place : card) place = *holes++;
    for (auto& value : scene->codes.side) value = *side++;
    return scene;
}
__declspec(dllexport) void cardDestroy(CardScene* self) { delete self; }

__declspec(dllexport) int cardUpdate(CardScene* self, int x, int y, int pressed, int accept, int* sounds, int* state) {
    self->host.sounds.clear();
    self->reader.update({x, y, pressed != 0, accept != 0}, self->host);
    std::copy(self->host.sounds.begin(), self->host.sounds.end(), sounds);
    *state++ = int(self->reader.current()), *state++ = self->reader.card(), *state++ = self->reader.tapCount();
    for (int i = 0; i < self->reader.tapCount(); ++i) *state++ = self->reader.place(i);
    return int(self->host.sounds.size());
}

#ifdef REFERENCE_TEST
// `owned`: 35 battle items, 72 minerals, 45 uses and the chosen Ultimate form.
__declspec(dllexport) int cardRedeem(collection_test::Raw* raw, const spectrobes::CardPrize* prize, int card, int species, int flags,
                                     int secondsLeft, int known, int timer, uint8_t* owned) {
    auto collection = collection_test::load(*raw);
    auto& items = *reinterpret_cast<std::array<uint8_t, 35>*>(owned);
    auto& minerals = *reinterpret_cast<std::array<uint8_t, 72>*>(owned + 35);
    auto& uses = *reinterpret_cast<std::array<uint8_t, 45>*>(owned + 107);
    const auto result = spectrobes::redeem(*prize, unsigned(card), {uint16_t(species), uint16_t(flags), uint16_t(secondsLeft)}, known != 0,
                                           uint16_t(timer), {collection, items, minerals, owned[152], uses});
    collection_test::keep(collection, *raw);
    return int(result);
}
#endif

}
