#pragma once

#include <array>
#include <cstdint>

namespace spectrobes::battle {

// 0209E738, 0209E7D4. The 30-byte table at 020C0F9C repeats 3,3,4.
// Count-up discards excess hundredths on carry. Countdown borrows instead.
struct Clock {
    uint8_t frame = 0, hundredths = 0, seconds = 0, minutes = 0;

    bool expired() const { return !hundredths && !seconds && !minutes; }
    void tick(bool countdown) {
        const int delta = frame % 3 == 2 ? 4 : 3;
        frame = (frame + 1) % 30;
        if (countdown) {
            if (expired()) return;
            int next = hundredths - delta;
            if (next < 0) {
                if (!seconds && !minutes) {
                    hundredths = 0;
                    return;
                }
                next += 100;
                if (!seconds) {
                    --minutes;
                    seconds = 60;
                }
                --seconds;
            }
            hundredths = uint8_t(next);
        } else {
            hundredths += delta;
            if (hundredths < 100) return;
            hundredths = 0;
            if (++seconds != 60) return;
            seconds = 0;
            if (++minutes == 100) {
                minutes = hundredths = 99;
                seconds = 59;
            }
        }
    }
};

enum class Mode : uint16_t { normal, variant, linked, fourth };
enum class Phase { active, win, loss, timeout, result, combo, fade };
struct Team {
    std::array<int16_t, 3> hp{};
    uint16_t status = 0, variant = 0, effects = 0;
};

struct Combat {
    Phase phase = Phase::active;
    Clock timer, elapsed;
    Mode mode = Mode::normal;
    std::array<Team, 2> teams{};
    unsigned local = 0;
    bool linked = false;
    uint16_t combo = 0, comboSide = 0;
    uint16_t won = 0, winner = 0;
    uint32_t flags = 0, result = 0;
    int frames = 0, cue = 0;

    template<class Host>
    void tick(Host& host) {
        switch (phase) {
            case Phase::active: fight(host); break;
            case Phase::win: case Phase::loss: case Phase::timeout:
                if (++frames >= 30) announce(host);
                break;
            case Phase::result: showResult(host); break;
            case Phase::combo:
                if (++frames >= 20) {
                    frames = 0;
                    fade(host);
                }
                break;
            case Phase::fade: break; // The scene owns both brightness registers.
        }
    }

private:
    template<class Host>
    void fade(Host& host) {
        host.fadeSound(20);
        phase = Phase::fade;
    }

    void decide(Phase outcome) {
        flags = frames = 0;
        phase = outcome;
        if (outcome == Phase::timeout) won = winner = 0xffff;
        else {
            won = outcome == Phase::win;
            winner = won ? local : 1 - local;
        }
    }

    // 02096160. Solo checks all three opposing slots before testing the
    // local leader. Linked play compares just the two leaders.
    template<class Host>
    void fight(Host& host) {
        if (mode == Mode::variant || mode == Mode::linked) timer.tick(mode == Mode::linked);
        elapsed.tick(false);
        auto& own = teams[local].hp[0];
        auto& other = teams[1-local].hp;
        if (!linked) {
            if (other[0] + other[1] + other[2] == 0) {
                if (!own) own = 1;
                return decide(Phase::win);
            }
            if (!own) return decide(Phase::loss);
            if (teams[0].status || teams[1].status) {
                flags = 0;
                return fade(host);
            }
        } else {
            // A simultaneous knockout restores one point to team one.
            if (!own && !other[0]) teams[1].hp[0] = 1;
            if (!own) return decide(Phase::loss);
            if (!other[0]) return decide(Phase::win);
            if (timer.expired() && host.timeLimit() != 99) decide(Phase::timeout);
        }
        if (combo) {
            flags = 0;
            result = 6;
            phase = Phase::combo;
        }
    }

    // 02096480, 0209654C, 02096618. The timeout shares the victory
    // sequence after its own banner has been submitted.
    template<class Host>
    void announce(Host& host) {
        const bool lost = phase == Phase::loss;
        host.loadBanner(lost ? 0x62a : phase == Phase::win ? 0x629 : 0x62b);
        host.banner(phase, 128, lost ? 80 : 88);
        if (phase == Phase::win) host.highlight(128, 88);
        result = lost ? 4 : 3;
        cue = lost ? 2 : 1;
        frames = 0;
        phase = Phase::result;
    }

    // 02096024
    template<class Host>
    void showResult(Host& host) {
        ++frames;
        if (frames == 15) {
            host.fadeSound(0);
            host.play(cue);
        }
        if (frames == 30 && result == 3) {
            auto& team = teams[local];
            team.effects |= 2;
            constexpr int variants[] = {536, 537, 538, 540};
            if (team.variant < 4) host.effect(variants[team.variant]);
        }
        if (frames == 120) {
            frames = 0;
            fade(host);
        }
    }
};

} // namespace spectrobes::battle
