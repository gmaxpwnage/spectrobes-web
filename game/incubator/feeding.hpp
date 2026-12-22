#pragma once

#include "chamber.hpp"

// Five minerals lie in the chamber at most. Each Spectrobe walks up to them and
// eats (ARM9 overlay 2, 0209B2AC).
namespace spectrobes::incubator {

struct Feeding {
    static constexpr uint8_t maximumLevel = 128;
    static constexpr unsigned places = 5;
    static constexpr int eating = 138;

    struct Meal {
        enum class State { empty, offered, reached, digested };
        State state = State::empty;
        uint8_t mineral = 0;
        uint8_t eater = 0;
        int taste = 0; // 1 for good, -1 for bad.
    };
    // Some minerals change the one who eats them in a scene of its own.
    struct Change {
        enum class Kind : uint8_t { evolve, color };
        uint8_t partner = 0;
        Kind kind = Kind::evolve;
        uint8_t color = 0;
    };

    std::array<Meal, places> meals{};
    std::optional<Change> change;

    void offer(unsigned place, uint8_t mineral) { meals[place] = {Meal::State::offered, mineral, 0, 0}; }

    // A Spectrobe has reached the mineral (0209A56C).
    void reach(unsigned place, uint8_t partner) {
        if (meals[place].state != Meal::State::offered) return;
        meals[place].state = Meal::State::reached;
        meals[place].eater = partner;
    }

    // Once per frame. `tray` is the part of the save with the minerals that the
    // player has brought along. Several meals at once are digested faster.
    template<class Host>
    void update(Chamber& chamber, const MineralTable& minerals, std::array<uint8_t, places>& tray, Host& host) {
        std::optional<bool> busy;
        for (unsigned place = 0; place < places; ++place) {
            auto& meal = meals[place];
            if (meal.state == Meal::State::reached) {
                if (meal.mineral && meal.mineral <= Mineral::kinds) eat(meal, chamber, minerals, host);
            }
            if (meal.state == Meal::State::digested) {
                auto& partner = *chamber.partners[meal.eater];
                busy = digest(partner, meal.eater, host);
                if (*busy) host.express(meal.eater, uint8_t(int(partner.mood) + meal.taste));
                else meal = {};
            }
            if (meal.state == Meal::State::empty) tray[place] = 0;
        }
        if (busy && !*busy) host.stop(eating);
    }

private:
    template<class Host>
    void eat(Meal& meal, Chamber& chamber, const MineralTable& minerals, Host& host) {
        auto& partner = *chamber.partners[meal.eater];
        auto points = minerals[meal.mineral].points;
        // The mood changes the good effects only.
        const int factor = partner.mood == Mood::unhappy ? 8 : partner.mood == Mood::happy ? 15 : 10;
        for (auto& each : points)
            if (each > 0) each = int8_t(each * factor / 10);
        auto fill = [&](Trait t) { points[t] = int8_t(partner.rules.growth[t].need - partner.points(t)); };
        switch (meal.mineral) {
        case Mineral::uranium: fill(attack); break;
        case Mineral::titanium: fill(defense); break;
        case Mineral::chrome: fill(health); break;
        case Mineral::evolve:
            if (partner.record.species < 200) change = Change{meal.eater, Change::Kind::evolve, 0};
            break;
        case Mineral::chroma:
        case Mineral::chroma + 1:
        case Mineral::chroma + 2:
            change = Change{meal.eater, Change::Kind::color, uint8_t(meal.mineral - Mineral::chroma)};
            break;
        }
        // 0209B0B0
        if (partner.record.level < maximumLevel)
            for (unsigned t = 0; t < traits; ++t)
                if (partner.value(Trait(t)) < partner.rules.growth[t].limit)
                    partner.digesting[t] = int16_t(partner.digesting[t] + points[t]);

        const int sum = partner.digesting[health] + partner.digesting[attack] + partner.digesting[defense];
        if (sum) {
            meal.taste = sum > 0 ? 1 : -1;
            host.sound(eating);
        }
        for (unsigned t = 0; t < traits; ++t)
            if (partner.digesting[t]) host.showChange(meal.eater, Trait(t));
        meal.state = Meal::State::digested;
    }

    // 0209AD8C. Takes one point of every trait. Returns whether there was any.
    template<class Host>
    static bool digest(Partner& partner, unsigned index, Host& host) {
        bool any = false;
        for (unsigned t = 0; t < traits; ++t) {
            auto& coming = partner.digesting[t];
            auto& points = partner.points(Trait(t));
            if (!coming) continue;
            any = true;
            if (coming < 0) {
                if (points) --points, ++coming;
                else coming = 0;
                continue;
            }
            ++points, --coming;
            const auto& rule = partner.rules.growth[t];
            if (points < rule.need) continue;

            points = uint16_t(points % rule.need);
            auto& value = partner.value(Trait(t));
            if (value + rule.step < rule.limit) {
                value = uint16_t(value + rule.step);
            } else {
                value = rule.limit;
                points = 0;
                coming = 0;
            }
            host.levelUp(index, Trait(t));
            if (++partner.record.level < maximumLevel) continue;
            for (unsigned each = 0; each < traits; ++each) partner.points(Trait(each)) = 0;
            partner.digesting = {};
        }
        return any;
    }
};

} // namespace spectrobes::incubator
