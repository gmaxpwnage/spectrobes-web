#pragma once

#include "excavation.hpp"
#include "meters.hpp"
#include <cmath>

// The nine excavation tools, dispatched by 02097FD8 (ASUE, ARM9 overlay 5).
// Sounds is any type with play(track, sound) and stop(track).
namespace spectrobes::excavation {

struct ToolTouch {
    bool held = false, tapped = false;
    Point at{}, previous{};

    // Brushes also work on the column just right of the field.
    bool onField() const { return at.x < int(width); }
    bool onBrushField() const { return at.x <= int(width); }
};

// State shared by the tools. After a dialog, a tool waits for a new tap.
struct ToolUse {
    bool armed = false, sounding = false;

    bool ready(const ToolTouch& touch) {
        armed |= touch.tapped;
        return armed;
    }
};

constexpr int toolTrack = 1, scrapeTrack = 3, alarmTrack = PressureGauge::alarmTrack;

// 02099538. Tools 0 to 2 differ in their brush table, sounds and pressure.
struct Brush {
    // Returns true while the brush is in use.
    template<class Sounds, class Emit>
    static bool update(ToolUse& use, const ToolTouch& touch, unsigned index, Tool tool, Surface field,
                Uploads& uploads, uint16_t& shaded, int16_t& pressure, Sounds& sounds, Emit emit) {
        static constexpr int toolSounds[3] = {122, 121, 120}, scrapeSounds[3] = {134, 134, 133};
        if (!use.ready(touch)) return false;
        if (!touch.held || !touch.onBrushField()) {
            if (use.sounding) {
                sounds.stop(toolTrack);
                sounds.stop(scrapeTrack);
                sounds.stop(alarmTrack);
            }
            use.sounding = false;
            pressure = 0;
            return false;
        }
        if (!use.sounding) {
            sounds.play(toolTrack, toolSounds[index]);
            sounds.play(scrapeTrack, scrapeSounds[index]);
            use.sounding = true;
        }
        const Point from = touch.tapped ? touch.at : touch.previous;
        const bool scraped = stroke(field, tool, from, touch.at, uploads, shaded, emit);
        pressure = scraped ? int16_t(pressure + tool.contactValue) : 0;
        return true;
    }
};

// 02098370. Tools 3 and 5 can expose the whole find or destroy it. Cleaning
// first improves the odds of tool 3 (020AFB90).
inline bool extractionSucceeds(unsigned percent, Random& random) {
    const int chance = percent < 41 ? 5 : percent < 71 ? 10 : percent < 86 ? 30 : 100;
    return random.below(100) < chance;
}

// 02098080. The model's animation moves a line across the field and reports
// its column. The rock disappears behind it.
struct Sweeper {
    enum class Phase : uint16_t { waiting, sweeping, finished };
    Phase phase = Phase::waiting;
    int16_t column = 0, cleared = 0;
    bool halfway = false, success = false;

    // Returns true when the sweep starts. The host then loads the animation.
    template<class Sounds>
    bool start(const ToolTouch& touch, Sounds& sounds) {
        if (phase != Phase::waiting || !touch.tapped || !touch.onField()) return false;
        phase = Phase::sweeping;
        column = cleared = 0;
        halfway = false;
        sounds.play(toolTrack, 129);
        return true;
    }

    // `certain` is set for sturdy finds and for minerals collected before.
    // Returns true when a failure must replace the find by a broken one.
    bool sweep(bool animationDone, bool certain, unsigned percent, const Surface& field,
               Uploads& uploads, Random& random) {
        for (int x = cleared; column > 0 && x < column && x < int(width); ++x) {
            for (unsigned y = 0; y < height; ++y)
                uploads.entries[uploads.count++] = clearPixel(field.handle, textureOffset(x, y));
            if (x == int(width) / 2) halfway = true;
        }
        cleared = column;
        if (animationDone) phase = Phase::finished;
        if (!halfway) return false;
        halfway = false;
        success = certain || extractionSucceeds(percent, random);
        return !success;
    }

    void finish(DamageGauge& damage, uint16_t& percent) const {
        percent = success ? 100 : 0;
        if (!success) damage.damage = brokenDamage;
    }
};

// 02098468. Liquid spreads from the stylus and eats into the rock below it.
// Each cell holds up to three drops.
struct Solvent {
    static constexpr int reach = 120;
    std::array<uint8_t, width * height> drops{};
    uint16_t wet = 0;
    int16_t timeLeft = -1;

    // 02098A0C pours a column 4 pixels wide and 16 high.
    void pour(Point at) {
        for (int x = at.x - 2; x < at.x + 2; ++x)
            for (int y = at.y - 8; y < at.y + 8; ++y)
                if (unsigned(x) < width && unsigned(y) < height) drops[y * width + x] = 3;
    }

    // 02098778. Each wet cell has one chance in eleven to use up a drop.
    // `bubble` receives the cell. Uploads stop when the queue is full, but the
    // drops are still spent.
    template<class Bubble>
    void dissolve(Surface field, Uploads& uploads, Random& random, int16_t& pressure, Bubble bubble) {
        wet = 0;
        uint16_t scraped = 0;
        for (unsigned y = 0; y < height; ++y) {
            for (unsigned x = 0; x < width; ++x) {
                auto& drop = drops[y * width + x];
                if (!drop) continue;
                ++wet;
                if (random.below(11)) continue;
                bubble(Point{int(x), int(y)});
                --drop;
                auto& depth = field.soil[y * width + x];
                const unsigned floor = maskAt(field.mask, x, y);
                if (depth <= floor) {
                    scraped += depth != 0;
                    continue;
                }
                if (uploads.count >= stampLimit) continue;
                // The result can pass the find's surface, or wrap below zero.
                depth -= 4;
                const auto offset = textureOffset(x, y);
                uploads.entries[uploads.count++] = depth <= floor
                    ? clearPixel(field.handle, offset)
                    : shadePixel(field.handle, offset, field.texture[offset / 2], depth, field.mode);
            }
        }
        pressure = scraped ? int16_t(pressure + 64) : 0;
    }

    // Returns true while the stylus is down. Drops left two seconds after the
    // last touch dry up.
    template<class Sounds, class Bubble>
    bool update(ToolUse& use, const ToolTouch& touch, Surface field, Uploads& uploads,
                Random& random, int16_t& pressure, Sounds& sounds, Bubble bubble) {
        if (!use.ready(touch)) return false;
        dissolve(field, uploads, random, pressure, bubble);
        if (!wet && use.sounding) {
            sounds.stop(toolTrack);
            use.sounding = false;
        }
        if (!touch.held) {
            if (timeLeft != -1 && --timeLeft == 0) {
                drops.fill(0);
                wet = 0;
                sounds.stop(toolTrack);
                use.sounding = false;
            }
            return false;
        }
        timeLeft = reach;
        if (!wet && touch.onField()) {
            sounds.play(toolTrack, 128);
            use.sounding = true;
        }
        if (touch.tapped) pour(touch.at);
        else rasterize(touch.previous, touch.at, [&](Point cell) { pour(cell); });
        return true;
    }
};

// 02098950. Bubbles rise from every 128th dissolved cell, with room for 20.
struct Bubbles {
    struct Bubble {
        uint16_t frame;
        int32_t x, y;
    };
    uint16_t cells = 0, next = 0;
    std::array<Bubble, 20> pool{};

    template<class Unproject>
    void emit(Point cell, Unproject unproject) {
        if (++cells < 128) return;
        cells = 0;
        const Vector3 position = unproject(cell);
        pool[next] = {1, position.x, position.y};
        next = uint16_t((next + 1) % pool.size());
    }
};

// 02098AB4. The charge spins for 31 ticks, the screen turns white and the
// rock is gone when it clears.
struct Charge {
    enum class Phase : uint16_t { waiting, spinning, whitening, blast, clearing, settling, finished };
    struct Fragment {
        uint16_t frame; // 0 when gone
        int32_t x, y, speed;
    };
    Phase phase = Phase::waiting;
    uint32_t ticks = 0, angle = 0;
    unsigned brightness = 0;
    bool success = false, rockVisible = true;
    std::array<Fragment, 10> fragments{};

    // 02098DD4
    void shatter(Random& random) {
        for (auto& f : fragments) {
            f.frame = uint16_t(random.below(8) + 1);
            f.x = (random.below(224) - 112) * 4096 / 10;
            f.y = (random.below(192) - 96) * 4096 / 10;
            f.speed = (random.below(10) + 10) * 4096 / 100;
        }
    }

    // 0209A380. Returns the number of fragments still visible.
    unsigned moveFragments() {
        unsigned visible = 0;
        for (auto& f : fragments) {
            if (!f.frame) continue;
            if (f.frame >= 80) {
                f.frame = 0;
                continue;
            }
            ++f.frame;
            f.x -= f.speed;
            ++visible;
        }
        return visible;
    }

    // Returns true when a failure must replace the find by a broken one.
    template<class Sounds>
    bool update(const ToolTouch& touch, bool sturdy, Random& random, DamageGauge& damage,
                uint16_t& percent, int16_t& pressure, Sounds& sounds) {
        switch (phase) {
        case Phase::waiting:
            if (!touch.tapped || !touch.onField()) break;
            sounds.play(alarmTrack, 130);
            phase = Phase::spinning;
            break;
        case Phase::spinning:
            angle += 24576;
            if (++ticks < 31) break;
            ticks = 31;
            phase = Phase::whitening;
            brightness &= 31;
            break;
        case Phase::whitening:
            angle += 24576;
            if (brightness == 31) phase = Phase::blast;
            else ++brightness;
            break;
        case Phase::blast:
            success = random.below(100) < 20;
            success |= sturdy;
            damage.set(success ? 13 : 14);
            rockVisible = false;
            phase = Phase::clearing;
            shatter(random);
            return !success;
        case Phase::clearing:
            moveFragments();
            pressure = PressureGauge::limit - 1;
            if (brightness) --brightness;
            else phase = Phase::settling;
            break;
        case Phase::settling:
            if (!moveFragments()) phase = Phase::finished;
            break;
        case Phase::finished:
            if (success) {
                percent = 100;
            } else {
                percent = 0;
                damage.set(brokenDamage);
            }
            break;
        }
        return false;
    }
};

// 020992C4. Debris within four units flies toward the stylus. The pull is
// stronger at a distance.
struct Vacuum {
    uint16_t heldTicks = 0, angle = 0;
    Vector3 center{};

    template<class Sounds>
    bool update(ToolUse& use, const ToolTouch& touch, Vector3 target, Debris& debris,
                AngleTables angles, Sounds& sounds) {
        if (!use.ready(touch)) return false;
        if (!touch.held || !touch.onBrushField()) {
            if (use.sounding) sounds.stop(toolTrack);
            use.sounding = false;
            heldTicks = 0;
            return false;
        }
        if (!heldTicks) {
            sounds.play(toolTrack, 123);
            use.sounding = true;
        }
        heldTicks = uint16_t(std::min(heldTicks + 1, 20));
        angle -= 2048;
        center.x = target.x;
        center.y = target.y;
        for (auto& p : debris)
            if (p.phase != Phase::free) pull(p, target, angles);
        return true;
    }

    static void pull(Particle& p, Vector3 target, AngleTables angles) {
        const int dx = p.position.x - target.x, dy = p.position.y - target.y;
        // The square wraps at 32 bits, so some debris across the field also
        // moves. A negative square gives a root of -1.
        const uint32_t square = uint32_t(dx) * uint32_t(dx) + uint32_t(dy) * uint32_t(dy);
        const int distance = square >> 31 ? -1 : int(std::sqrt(double(square)));
        if (distance >= 16384) return;
        const unsigned index = angles.direction(dy, dx) >> 4;
        const int sine = angles.sinCos[2 * index], cosine = angles.sinCos[2 * index + 1];
        constexpr int strength = 1228;
        const Vector3 force{distance * (cosine * strength >> 12) / 16384,
                            distance * (sine * strength >> 12) / 16384,
                            distance * strength / 16384};
        p.velocity.z = force.z;
        // Keep the faster sideways motion.
        if (std::abs(force.x) > std::abs(p.velocity.x)) p.velocity.x = force.x;
        if (std::abs(force.y) > std::abs(p.velocity.y)) p.velocity.y = force.y;
        p.phase = Phase::airborne;
    }
};

// 020A1B08 and 020A1B64. Four loud ticks in a row must pass first. Tool 7
// listens more closely than the gust that clears debris.
struct BreathDetector {
    static constexpr uint8_t blowerLevel = 136, gustLevel = 208;
    uint32_t loudTicks = 0;

    bool update(const std::array<uint8_t, 64>& samples, uint8_t level) {
        const bool loud = *std::max_element(samples.begin(), samples.end()) > level;
        loudTicks = loud ? loudTicks + 1 : 0;
        return loudTicks > 4;
    }
};

// 02098EB8. Blowing into the microphone sends out rings that loosen single
// cells as they grow.
struct Blower {
    std::array<int32_t, 4> radius{};
    uint16_t active = 0, cooldown = 16, next = 0, loosened = 0;

    template<class Sounds, class Launch>
    bool update(bool blowing, Surface field, Uploads& uploads, Random& random,
                AngleTables angles, Sounds& sounds, Launch launchDebris) {
        for (auto& r : radius) {
            if (r <= 0) continue;
            erode(r, field, uploads, random, angles, launchDebris);
            r += 4;
            if (r > 168) {
                r = 0;
                --active;
            }
        }
        cooldown = uint16_t(std::min(cooldown + 1, 16));
        if (!blowing) return false;
        if (cooldown == 16) {
            sounds.play(toolTrack, 126);
            ++active;
            radius[next] = 1;
            cooldown = 0;
            next = uint16_t((next + 1) % radius.size());
        }
        return true;
    }

    // 02098FFC tries 32 random directions on four neighboring circles.
    template<class Launch>
    void erode(int radius, Surface field, Uploads& uploads, Random& random,
               AngleTables angles, Launch launchDebris) {
        for (int i = 0; i < 4 * 32; ++i) {
            const unsigned index = random.below(65535) >> 4;
            const int r = radius + i / 32;
            const int x = (r * angles.sinCos[2 * index + 1] >> 12) + int(width) / 2;
            const int y = (r * angles.sinCos[2 * index] >> 12) + int(height) / 2;
            if (unsigned(x) >= width || unsigned(y) >= height || uploads.count >= stampLimit) continue;
            auto& depth = field.soil[y * width + x];
            const unsigned floor = maskAt(field.mask, x, y);
            if (depth <= floor) continue;
            --depth;
            const auto offset = textureOffset(x, y);
            uploads.entries[uploads.count++] = depth == floor
                ? clearPixel(field.handle, offset)
                : shadePixel(field.handle, offset, field.texture[offset / 2], depth, field.mode);
            if (++loosened <= 192) continue;
            loosened = 0;
            launchDebris(Point{x, y}, (depth + 1) * 256);
        }
    }
};

// 020991A0. Repairs one point of damage 128 ticks after the tap. `shine`
// counts up while the host draws the effect.
struct RepairKit {
    bool working = false;
    uint16_t shine = 0;

    // Returns true when a use was spent.
    template<class Sounds>
    bool update(const ToolTouch& touch, int16_t& uses, DamageGauge& damage, Sounds& sounds) {
        if (!working) {
            if (!touch.tapped || !touch.onField() || uses <= 0) return false;
            working = true;
            shine = 1;
            sounds.play(toolTrack, 125);
            return false;
        }
        if (shine < 128) return false;
        damage.repaired = true;
        --uses;
        working = false;
        shine = 0;
        return true;
    }
};

// Everything the tools act on during one tick of digging.
struct DigSite {
    Excavation& ground;
    Random& random;
    const Camera& camera;
    const std::array<Tool, 3>& brushes;
    PressureGauge& pressure;
    DamageGauge& damage;
    CleaningGauge& cleaning;
    int16_t& repairKits;
    bool sturdy = false;        // The find never breaks.
    bool knownMineral = false;  // A mineral that was collected before.
    bool blowing = false;       // The microphone picks up a breath.
    int16_t sweepColumn = 0;    // Position of the sweeper's animation.
    bool sweepDone = false;
};

struct ToolResult {
    bool used = false;      // This tool becomes the last one used.
    bool findBroke = false; // Load the broken model.
    bool kitSpent = false;  // Take a repair kit from the inventory.
};

// 02097FD8
struct Toolbox {
    ToolUse use;
    Sweeper sweeper;
    Solvent solvent;
    Bubbles bubbles;
    Charge charge;
    Vacuum vacuum;
    Blower blower;
    RepairKit repair;

    // The shortcut buttons do not respond while a tool is working.
    bool busy(unsigned tool) const {
        switch (tool) {
        case 3: return sweeper.phase != Sweeper::Phase::waiting;
        case 4: return solvent.wet != 0;
        case 5: return charge.phase != Charge::Phase::waiting;
        case 7: return blower.active != 0;
        case 8: return repair.working;
        default: return false;
        }
    }

    // Part of 020A09C8
    void prepare(unsigned tool) {
        use.sounding = false;
        switch (tool) {
        case 3: sweeper = {}; break;
        case 4:
            solvent = {};
            bubbles.cells = 0;
            for (auto& bubble : bubbles.pool) bubble.frame = 0;
            break;
        case 5: charge = {}; break;
        case 6: vacuum.heldTicks = vacuum.angle = 0; break;
        case 7: blower = {}; break;
        case 8: repair = {}; break;
        }
    }

    // 0209F478 and 0209F384 silence the tool before a dialog opens.
    void interrupt() {
        use.sounding = false;
        vacuum.heldTicks = 0;
    }

    template<class Sounds>
    ToolResult update(unsigned tool, const ToolTouch& touch, DigSite& site, Sounds& sounds) {
        auto& ground = site.ground;
        auto& uploads = ground.uploads;
        auto& pressure = site.pressure.value;
        auto& percent = site.cleaning.percent;
        auto origin = [&](Point cell) { return site.camera.unproject(cell).nearPoint; };
        ToolResult result;
        switch (tool) {
        case 0: case 1: case 2:
            result.used = Brush::update(use, touch, tool, site.brushes[tool], ground.field, uploads,
                ground.shadedSinceLaunch, pressure, sounds,
                [&](unsigned x, unsigned y, unsigned depth, int dx, int dy) {
                    scatter(ground.debris, ground.angles, origin({int(x), int(y)}), depth, dx, dy);
                });
            break;
        case 3:
            if (sweeper.phase == Sweeper::Phase::waiting) {
                result.used = sweeper.start(touch, sounds);
            } else if (sweeper.phase == Sweeper::Phase::sweeping) {
                sweeper.column = site.sweepColumn;
                result.findBroke = sweeper.sweep(site.sweepDone, site.sturdy || site.knownMineral,
                                                 percent, ground.field, uploads, site.random);
            } else {
                sweeper.finish(site.damage, percent);
            }
            break;
        case 4:
            result.used = solvent.update(use, touch, ground.field, uploads, site.random, pressure,
                sounds, [&](Point cell) { bubbles.emit(cell, origin); });
            break;
        case 5:
            result.used = charge.phase == Charge::Phase::waiting && touch.tapped && touch.onField();
            result.findBroke = charge.update(touch, site.sturdy, site.random, site.damage, percent,
                                             pressure, sounds);
            break;
        case 6:
            vacuum.update(use, touch, origin(touch.at), ground.debris, ground.angles, sounds);
            break;
        case 7:
            result.used = blower.update(site.blowing, ground.field, uploads, site.random,
                ground.angles, sounds, [&](Point cell, int z) {
                    auto position = origin(cell);
                    position.z = z;
                    launch(ground.debris, position, {0, 0, 512});
                });
            break;
        case 8: {
            const bool working = repair.working;
            result.kitSpent = repair.update(touch, site.repairKits, site.damage, sounds);
            result.used = repair.working && !working;
            break;
        }
        }
        return result;
    }
};

} // namespace spectrobes::excavation
