// What the script scene shows around its text (overlay 1): the sparks that fly to where the text goes on,
// and the list the scene opens with when it is given no event.
#pragma once

#include <array>
#include <cstdint>
#include <optional>

#include "../core/angles.hpp"
#include "../core/geometry.hpp"

namespace spectrobes::map {

// Five sprites that follow each other. The first one stays and blinks where the text goes on.
struct TextSparks {
    static constexpr unsigned image = 43;  // of the scene's pack: a palette for each picture

    struct Spark {
        int x = 0x80000, y = 0x78000;
        uint16_t frame = 0, wait = 0;
        uint8_t delay = 0;
        int speed = 0;
        bool shown = false;
        int screenX = 0, screenY = 0;
        uint8_t palette = 0;  // which of the image's goes to its slot
    };
    std::array<Spark, 5> sparks{};
    int x = 0, y = 0;
    uint16_t age = 0;
    bool active = false;

    // The palette slot is the scene's own plus this (020C76F0).
    static constexpr int slot(int index) { return (index + 1) / 2; }

    // 020C750C
    void show(bool on) {
        if (on) {
            active = true;
            for (auto& spark : sparks) appear(spark);
        } else if (active) {
            active = false;
            for (auto& spark : sparks) spark.shown = false;
        }
    }

    // 020C75E4. A new line sends them all from the first one's place, two frames apart.
    void send(int toX, int toY, bool together) {
        age = 0;
        x = toX * 4096, y = toY * 4096;
        show(true);
        for (unsigned i = 0; i < sparks.size(); ++i) {
            auto& spark = sparks[i];
            spark.frame = spark.wait = 0;
            if (together) {
                spark.x = sparks[0].x, spark.y = sparks[0].y;
                spark.delay = uint8_t(2 * i);
            }
        }
    }

    // 020C701C
    void update(const AngleTables& tables) {
        if (!active) return;
        for (unsigned i = 0; i < sparks.size(); ++i) {
            auto& spark = sparks[i];
            const auto direction = tables.direction(y - spark.y, x - spark.x);
            // 020C743C. One and a half times 6 to 10 and back to 7 pixels, two frames each
            constexpr uint8_t speeds[] = {6, 7, 8, 9, 10, 10, 9, 8, 7};
            if (age / 2 < 9) spark.speed = speeds[age / 2] * 6144;
            // 020C737C. The others have the palette of their place in the row.
            constexpr uint8_t palettes[] = {0, 0, 8, 9, 10, 10, 9, 8, 0, 0};
            spark.palette = i ? uint8_t(i) : palettes[spark.frame];
            step(i, direction, tables);
            if (spark.shown) spark.screenX = spark.x / 4096, spark.screenY = spark.y / 4096;
        }
        ++age;
    }

private:
    // The original passes the low half of the fixed-point place. The next update corrects it.
    static void appear(Spark& spark) {
        if (spark.shown) return;
        spark.shown = true;
        spark.screenX = int16_t(spark.x), spark.screenY = int16_t(spark.y);
    }

    // 020C7100
    void step(unsigned index, uint16_t direction, const AngleTables& tables) {
        auto& spark = sparks[index];
        if (spark.delay) {
            --spark.delay;
            return;
        }
        // Squares of whole pixels in 16 bits: from 256 pixels away they start again from 0.
        const auto square = [](int v) { return uint32_t(v / 4096) * uint32_t(v / 4096); };
        const auto away = uint16_t(square(x - spark.x) + square(y - spark.y));
        if (away > uint16_t(square(spark.speed))) {
            const int16_t* entry = tables.sinCos + 2 * (direction >> 4);
            spark.x += fixedProduct(entry[1], spark.speed);
            spark.y += fixedProduct(entry[0], spark.speed);
            spark.frame = spark.wait = 0;
            return;
        }
        if (spark.wait) --spark.wait;
        else {
            spark.frame = uint16_t((spark.frame + 1) % 10);
            spark.wait = 3;
        }
        if (spark.frame >= 8) {  // two of the ten pictures are empty
            for (auto& other : sparks) other.shown = false;
        } else if (index) {
            spark.shown = false;
        } else {
            appear(spark);
            spark.x = x, spark.y = y;
        }
    }
};

// 020BFE5C. Given event 0xFFFF, the scene shows its number in a list of all events. Nothing in the game does so.
struct EventPicker {
    static constexpr int count = 627;
    enum : uint16_t { a = 1, right = 16, left = 32, up = 64, down = 128, l = 512, x = 1024, y = 2048 };

    uint16_t event = 0;

    struct Result {
        bool toggle = false;  // the flag of this event
        bool run = false;
        bool leave = false;
    };
    Result press(uint16_t keys) {
        Result result;
        if (keys & down) event = uint16_t(event < 10 ? count - 1 : event - 10);
        if (keys & up) event = uint16_t(event + 10 >= count ? 0 : event + 10);
        if (keys & left) event = uint16_t(event ? event - 1 : count - 1);
        if (keys & right) event = uint16_t((event + 1) % count);
        if (keys & y) event = 0;
        result.toggle = keys & x;
        result.run = keys & a;
        result.leave = keys & l;
        return result;
    }
};

} // namespace spectrobes::map
