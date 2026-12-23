#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

#include "../save/collection.hpp"
#include "mineral.hpp"

// The incubator of the ship (ASUE, ARM9 overlay 2). Each of its four chambers
// holds two Spectrobes, which keep aging while the game is switched off.
namespace spectrobes::incubator {

// What a species needs to grow, from its 80-byte row of the file 0x7D2 (02096B5C).
struct Rules {
    struct Growth {
        uint16_t base = 0, limit = 0;
        uint8_t step = 0, need = 0;
    };
    enum class Condition : uint8_t { none, level, health, attack, defense };

    std::array<Growth, traits> growth{};
    Condition condition = Condition::none;
    uint16_t threshold = 0, seconds = 0; // To evolve.
    uint8_t element = 0;                 // 0 to 2

    static Rules decode(Bytes row) {
        if (!row.contains(0, 80)) return {};
        auto trait = [&](unsigned at) {
            return Growth{row.half(at), row.half(at + 2), uint8_t(row.half(at + 4)), uint8_t(row.half(at + 6))};
        };
        return {{trait(26), trait(34), trait(42)}, Condition(uint8_t(row.half(50))), row.half(52), row.half(54),
                uint8_t((row.half(78) & 7) - 1)};
    }
};

// How a Spectrobe feels about the light of its chamber. It eats and ages
// accordingly.
enum class Mood : uint8_t { unhappy = 1, content, happy };

// 020B74C8. Light 0 suits everyone. Every other one is good for one element
// and bad for another.
inline Mood moodOf(uint8_t light, uint8_t element) {
    constexpr uint8_t moods[4][3] = {{2, 2, 2}, {3, 1, 2}, {2, 3, 1}, {1, 2, 3}};
    return light < 4 && element < 3 ? Mood(moods[light][element]) : Mood::content;
}

struct Partner {
    uint16_t place = 0; // In the storage.
    SpectrobeRecord record;
    Rules rules;
    Mood mood = Mood::content;
    std::array<int16_t, traits> digesting{}; // Points that are still to come, see feeding.hpp.
    uint32_t secondsLeft = 0;                // Until it can evolve.
    uint16_t ticks = 0;

    uint16_t& value(Trait t) { return t == health ? record.maxHp : t == attack ? record.attack : record.defense; }
    uint16_t& points(Trait t) {
        return t == health ? record.hpPoints : t == attack ? record.attackPoints : record.defensePoints;
    }

    // 02096840. An unhappy Spectrobe needs two seconds for one, a happy one two
    // thirds of a second. The signed comparison loses any time over 414 days.
    void age(uint32_t frames) {
        constexpr int32_t rates[] = {1, 120, 60, 40};
        const int32_t rate = rates[unsigned(mood)];
        const auto total = int32_t(frames + ticks);
        if (total <= rate) {
            ticks = uint16_t(total);
            return;
        }
        const uint32_t seconds = uint32_t(total / rate);
        if (seconds >= secondsLeft) {
            ticks = 0;
            secondsLeft = record.secondsLeft = 0;
        } else {
            ticks = uint16_t(total % rate);
            secondsLeft -= uint16_t(seconds);
        }
    }

    // 02097FC4. The time must be over, and some species also need a certain
    // level or trait.
    bool canEvolve() const {
        if (record.secondsLeft || record.species >= 200) return false;
        switch (rules.condition) {
        case Rules::Condition::level: return record.level >= rules.threshold;
        case Rules::Condition::health: return record.maxHp >= rules.threshold;
        case Rules::Condition::attack: return record.attack >= rules.threshold;
        case Rules::Condition::defense: return record.defense >= rules.threshold;
        default: return true;
        }
    }
};

struct Chamber {
    static constexpr unsigned count = 4;
    static constexpr uint8_t firstLocation = 8;
    static constexpr uint32_t framesToFriendship = 5 * 60 * 60 * 60;

    // The chamber's part of the save.
    struct Saved {
        uint8_t light = 0;                       // save+0x15C8, one byte each
        std::optional<int64_t> left;             // save+0x15CC, in seconds
        std::optional<uint32_t> untilFriendship; // save+0x15EC, in frames
    };

    std::array<std::optional<Partner>, 2> partners;
    uint8_t light = 0;
    std::optional<uint32_t> untilFriendship;

    // 02096130. Who lives in the chamber is only noted in the records.
    static std::array<std::optional<uint16_t>, 2> residents(const SpectrobeStorage& storage, unsigned chamber) {
        std::array<std::optional<uint16_t>, 2> places;
        for (std::size_t i = 0; i < storage.size(); ++i)
            if (storage[i].location == firstLocation + chamber) places[storage[i].flags >> 3 & 1] = uint16_t(i);
        return places;
    }

    // 02097400. `rules` returns the growth rules of a species.
    template<class RulesOf>
    void enter(const SpectrobeStorage& storage, unsigned chamber, const Saved& saved, RulesOf&& rules) {
        const auto places = residents(storage, chamber);
        light = saved.light;
        for (unsigned i = 0; i < 2; ++i) {
            partners[i].reset();
            if (!places[i]) continue;
            auto& partner = partners[i].emplace();
            partner.place = *places[i];
            partner.record = storage[*places[i]];
            partner.rules = rules(partner.record.species);
            partner.mood = moodOf(light, partner.rules.element);
            partner.secondsLeft = partner.record.secondsLeft;
            startNumbers[i] = partner.record.number;
        }
        untilFriendship = saved.untilFriendship;
        if (!untilFriendship && full() && !knowsOther(0) && !knowsOther(1))
            untilFriendship = framesToFriendship;
    }

    // 02097AA8. Makes up for the time since the player left the chamber.
    void catchUp(const Saved& saved, int64_t now) {
        if (!saved.left || now <= *saved.left) return;
        pass(uint32_t(now - *saved.left) * 60);
    }

    // 020969DC, every frame.
    void tick() { pass(1); }

    // 02097B90, 02097FA4 and 02097F84. Eating heals as well.
    void leave(SpectrobeStorage& storage, Saved& saved, int64_t now) {
        saved.left = now;
        saved.untilFriendship.reset();
        auto number = [&](unsigned i) { return partners[i] ? partners[i]->record.number : startNumbers[i]; };
        if (samePair(number(0), number(1))) {
            if (untilFriendship && *untilFriendship) saved.untilFriendship = untilFriendship;
        } else if (full() && !recognized(partners[0]->record, partners[1]->record)) {
            saved.untilFriendship = framesToFriendship;
        }
        for (auto& partner : partners) {
            if (!partner) continue;
            if (partner->record.hp) partner->record.hp = partner->record.maxHp;
            storage[partner->place] = partner->record;
            storage[partner->place].secondsLeft = partner->secondsLeft;
        }
    }

    // 020982A8 with 02097B90 and 02097DD4, after the player has moved partners.
    // The time on that screen still counts for those who lived here before.
    void leaveAfterMoving(SpectrobeStorage& storage, unsigned chamber, Saved& saved, int64_t now) const {
        std::array<SpectrobeRecord, 2> residing{};
        const auto places = residents(storage, chamber);
        for (unsigned i = 0; i < 2; ++i)
            if (places[i]) residing[i] = storage[*places[i]];
        const auto& [a, b] = residing;
        saved.left = now;
        saved.untilFriendship.reset();
        if (samePair(a.number, b.number)) {
            if (untilFriendship && *untilFriendship) saved.untilFriendship = untilFriendship;
        } else if (a.species && b.species && !recognized(a, b)) {
            saved.untilFriendship = framesToFriendship;
        }
        for (const auto& partner : partners) {
            if (!partner) continue;
            storage[partner->place].secondsLeft = partner->secondsLeft;
            storage[partner->place].friendNumber = partner->record.friendNumber;
        }
    }

    // 020976F8. Every grown form has the number of the one before plus 100. It
    // inherits an eighth of the health and a tenth of attack and defense.
    template<class RulesOf>
    void evolve(unsigned index, Collection& collection, RulesOf&& rulesOf) {
        if (!partners[index]) return;
        auto& partner = *partners[index];
        auto& record = partner.record;
        record.species = uint16_t(record.species + 100);
        if (!collection.knows(record.species)) collection.addSpecies(record.species);
        collection.addColor(record.species, record.color);
        collection.addKnownPart(record.species, 0);
        partner.rules = rulesOf(record.species);
        for (unsigned t = 0; t < traits; ++t) {
            auto& value = partner.value(Trait(t));
            value = uint16_t(partner.rules.growth[t].base + (value * 10 / (t == health ? 8 : 10) + 5) / 10);
            partner.points(Trait(t)) = 0;
        }
        record.hp = record.maxHp;
        record.flags = uint8_t((record.flags & ~6) | 1);
        record.secondsLeft = partner.secondsLeft = partner.rules.seconds;
        partner.ticks = 0;
        startNumbers[index] = record.number;
    }
    void changeColor(unsigned index, uint8_t color, Collection& collection) {
        if (!partners[index]) return;
        partners[index]->record.color = color;
        collection.addColor(partners[index]->record.species, color);
    }
    void changePart(unsigned index, uint8_t part, Collection& collection) {
        if (!partners[index]) return;
        auto& record = partners[index]->record;
        record.flags = uint8_t((record.flags & ~6) | (part & 3) << 1 | 1);
        collection.addKnownPart(record.species, record.part());
    }

private:
    std::array<uint16_t, 2> startNumbers{};

    bool full() const { return partners[0] && partners[1]; }

    void pass(uint32_t frames) {
        // 0209699C
        if (full() && untilFriendship && *untilFriendship) {
            const bool reached = *untilFriendship <= frames;
            *untilFriendship = reached ? 0 : *untilFriendship - frames;
            if (reached) {
                partners[0]->record.friendNumber = partners[1]->record.number;
                partners[1]->record.friendNumber = partners[0]->record.number;
            }
        }
        for (auto& partner : partners)
            if (partner) partner->age(frames);
    }

    bool knowsOther(unsigned i) const { return partners[i]->record.friendNumber == partners[1 - i]->record.number; }
    bool samePair(uint16_t a, uint16_t b) const {
        return std::minmax(a, b) == std::minmax(startNumbers[0], startNumbers[1]);
    }
    // The order matters by mistake: friends in the other order start over.
    static bool recognized(const SpectrobeRecord& a, const SpectrobeRecord& b) {
        return a.friendNumber == std::max(a.number, b.number) && b.friendNumber == std::min(a.number, b.number);
    }
};

} // namespace spectrobes::incubator
