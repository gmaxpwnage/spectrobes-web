#pragma once

#include "camera.hpp"
#include "player.hpp"
#include <cstring>

namespace spectrobes::map {

// The first font loaded at 02020B24 spans two pages of the main pack.
// 020C6F4C accumulates the advance across line breaks, while 020C6E20
// counts the rows independently.
struct DialogueFont {
    Bytes first, second;
    struct Metrics {
        uint16_t advance = 0, rows = 1;

        // 020C6F00 rounds up only when the remainder exceeds four pixels.
        unsigned tiles() const {
            return std::min(15u, 5u + advance / 8 + (advance % 8 > 4));
        }
    };

    static DialogueFont load(Pack pack) {
        return {pack.entry(0x7A5), pack.entry(0x7A7)};
    }

    std::optional<Metrics> measure(Bytes codes) const {
        if (!codes.data || codes.size % 2) return {};
        Metrics metrics;
        for (size_t pos = 0; pos < codes.size; pos += 2) {
            const auto glyph = codes.half(pos);
            if (glyph == 0xFFFF) break;
            if (glyph == 0xFFFE) ++metrics.rows;
            if (glyph >= 0xFF00) continue;
            const auto page = glyph < 400 ? first : second;
            const auto index = glyph < 400 ? glyph : glyph - 400;
            if (!page.contains(index, 1)) return {};
            metrics.advance += page.data[index] + 1;
        }
        return metrics;
    }
};

// 020C0104. Event numbers are permuted before reading _out_US.pck.
struct EventScripts {
    Bytes overlay;
    Pack localized;
    static constexpr unsigned count = 627;
    static constexpr unsigned base = 0x020957E0;
    unsigned language = 0;

    struct Line {
        uint16_t start;
        Bytes codes;
    };

    // 020C6010. The pack contains 16-bit glyphs and control codes. A
    // separate language table maps each line number to a word offset.
    std::optional<Line> line(unsigned event, unsigned index) const {
        if (event >= count || language >= 6) return {};
        const auto file = 0x020D2F24 - base + 4 * event;
        if (!overlay.contains(file, 4)) return {};
        const auto text = localized.entry(overlay.word(file));
        if (!text.data || text.size % 2 || index >= text.size / 2) return {};

        const auto table = overlay.word(0x020D56D0 - base + 4 * language);
        if (table < base) return {};
        const auto row = overlay.word(size_t(table - base) + 4 * event);
        if (row < base || !overlay.contains(row - base, 2 * (index + 1))) return {};

        // Rows have no length prefix. Reject padding and adjacent rows.
        size_t start = 0;
        for (unsigned i = 0; i <= index; ++i) {
            const auto offset = overlay.half(row - base + 2 * i);
            if (offset != start) return {};
            size_t end = start;
            while (end < text.size / 2 && text.half(2 * end) != 0xFFFF) ++end;
            if (end == text.size / 2) return {};
            if (i == index) return Line{offset, text.slice(2 * start, 2 * (end - start))};
            start = end + 1;
        }
        return {};
    }

    std::optional<std::vector<uint8_t>> load(unsigned event) const {
        const size_t table = 0x020D2558 - 0x020957E0;
        if (event >= count || !overlay.contains(table + 4 * event, 4)) return {};
        auto data = unpackRl(localized.entry(overlay.word(table + 4 * event)));
        if (!data || data->size() % 8) return {};
        return data;
    }
};

// 020C67C8 and 020C65C8 configure the message window. The window's
// scroll offset has the opposite sign to its screen position.
struct WindowLayout {
    unsigned mode = 0, style = 0, width = 0, lines = 0, inset = 0, row = 0;
    unsigned variant = 0, textX = 0;
    bool positioned = false, frame = false;
    int x = 0, y = 0;

    bool set(unsigned control, uint32_t argument, bool fixed) {
        mode = control & 15;
        if (mode > 3) return false;
        width = (argument >> 16) & 255;
        lines = (argument >> 24) & 15;
        positioned = fixed;
        frame = mode != 3;
        inset = row = 0;
        x = y = 0;
        if (fixed) {
            variant = argument >> 28;
            if (mode == 3) {
                x = -8 * int(argument & 255);
                y = -8 * int((argument >> 8) & 255);
            } else {
                x = 4 * int(width) - 120;
                y = 16 * int(lines) + 16 - 78;
            }
        } else {
            style = (control >> 4) & 255;
            inset = argument & 255;
            row = (argument >> 8) & 255;
        }
        textX = 24 + inset * 8 + ((mode == 1 || mode == 2) ? 4 : 0);
        return true;
    }
};

// 020C523C stores the focus in the same coordinates used by a camera pan.
// 020C5020 picks a new horizontal and depth offset every fifth frame.
struct CameraShake {
    Vector3 origin{};
    uint16_t frame = 0;
    bool active = false;

    void start(const Field& field, const CameraRig& camera) {
        active = true;
        frame = 0;
        origin = field.focus;
        origin.z += ((camera.distance + 4) / 4) * 4096;
    }

    void stop(CameraRig& camera) {
        active = false;
        camera.destination = origin;
        camera.pan = false;
    }

    template <class Host>
    void update(CameraRig& camera, Host& host) {
        if (!active) return;
        if (frame++ % 5 != 0) return;
        auto offset = [&] { return int(host.random(255)) * 4096 / 255 - 2048; };
        camera.destination = {origin.x + offset(), origin.y, origin.z + offset()};
        camera.pan = true;
        camera.remaining = 5;
    }
};

// 020C12C4 dispatches through 020D5AD0. Each command has its own
// phase table. An immediate return continues dispatch in this tick.
struct FieldCommands {
    enum class Result { advance, waiting, external, invalid, exit, finished };
    EventScripts scripts;
    std::vector<uint8_t> data;
    unsigned word = 0, phase = 0, remaining = 0;
    uint16_t parameter = 0, event = 0;
    bool cameraMoved = false, preview = false, finished = false, ducked = false;
    bool writesLight = false;
    uint16_t alpha = 0, targetAlpha = 0, shade = 0;
    WindowLayout window;
    std::optional<EventScripts::Line> dialogue;
    CameraShake shake;
    unsigned textDelay = 2;
    int light = 0, lightStart = 0, lightEnd = 0, duration = 0;

    bool load(unsigned id) {
        auto next = scripts.load(id);
        if (!next) return false;
        data = std::move(*next);
        event = uint16_t(id);
        word = phase = remaining = 0;
        finished = false;
        return true;
    }

    template <class Host>
    void complete(Save& save, Host& host) {
        if (!preview) {
            save.complete(event);
            host.complete(event);
        }
    }

    template <class Host>
    Result tick(Save& save, Field& field, Player& player, CameraRig& camera, Host& host) {
        writesLight = false;
        auto result = dispatch(save, field, player, camera, host);
        shake.update(camera, host);
        // 020C13D4 restores the main channel when the secondary clip stops.
        if (ducked && host.playing(1) == -1) {
            ducked = false;
            host.volume(0, 126);
        }
        return result;
    }

private:
    template <class Host>
    Result dispatch(Save& save, Field& field, Player& player, CameraRig& camera, Host& host) {
        if (finished) return Result::finished;
        const Bytes script{data.data(), data.size()};
        while (word < script.size / 4) {
            const auto offset = size_t(word) * 4;
            const auto opcode = script.half(offset);
            if (!script.contains(offset, 8)) return Result::invalid;
            const auto argument = script.half(offset + 4);
            const auto control = script.half(offset + 2);
            const auto operand = script.word(offset + 4);
            Result result = Result::advance;
            switch (opcode) {
            case 0:
            case 1:
                return openDialogue(argument, host);
            case 7:
            case 8:
            case 45:
                audio(opcode, control, argument, host);
                break;
            case 10:
                result = wait(argument);
                break;
            case 12: {
                const unsigned speed = argument & 255;
                textDelay = speed == 255 ? 2 : speed / 2;
                break;
            }
            case 13:
            case 14:
                if (!preview) save.setFlag(argument, opcode == 13);
                break;
            case 15:
            case 16:
            case 21:
            case 43:
                result = branch(opcode, argument, operand >> 16, save, host);
                break;
            case 17:
            case 18:
                result = brightness(opcode, argument);
                break;
            case 19:
                return finish(save, camera, host);
            case 20:
            case 42:
                if (!window.set(control, operand, opcode == 42)) return Result::invalid;
                host.layout(window);
                break;
            case 32:
            case 33:
                return leaveField(opcode, argument, save, field, host);
            case 49:
            case 50:
            case 54:
                result = movement(opcode, argument, save, field, player, camera);
                break;
            case 51:
                result = changeShade(argument);
                break;
            case 52:
                result = shakeCamera(operand >> 24, argument, field, camera);
                break;
            case 53:
                if (!phase) {
                    if (auto* actor = player.findActor(argument)) actor->hidden = !(operand >> 16);
                    ++phase;
                    return Result::waiting;
                }
                break;
            case 9:
            case 37:
            case 38:
            case 39:
            case 41:
            case 44:
                break; // These entries point directly to the two-word skip handler.
            default:
                return Result::external;
            }
            if (result != Result::advance) return result;
            // 020C19CC skips two words and resets command-local state.
            word += 2;
            phase = remaining = 0;
        }
        return Result::invalid;
    }

    // The first four phases at 020D59BC release the previous window,
    // stage the new one and bind its text. Portraits and glyph drawing
    // resume at phase four through the host's executeCommand callback.
    template <class Host>
    Result openDialogue(unsigned index, Host& host) {
        if (phase == 0) {
            host.closeWindows();
            phase = 2;
            return Result::waiting;
        }
        if (phase == 2) {
            host.layout(window);
            phase = 3;
            return Result::waiting;
        }
        if (phase == 3) {
            dialogue = scripts.line(event, index);
            if (!dialogue) return Result::invalid;
            phase = 4;
        }
        return Result::external;
    }

    template <class Host>
    void audio(unsigned opcode, unsigned control, unsigned argument, Host& host) {
        const bool stop = control >> 8;
        const unsigned duration = control & 255;
        if (opcode == 7) {
            if (stop)
                host.stopEffect(argument, duration);
            else
                host.effect(argument);
        } else if (opcode == 8) {
            const bool same = host.playing(0) == int(argument);
            if (stop && same) host.fade(0, duration);
            if (!stop && !same) {
                host.stop(0);
                host.play(0, argument);
            }
        } else {
            ducked = !stop;
            if (stop)
                host.fade(1, duration);
            else
                host.play(1, argument);
            host.volume(0, stop ? 126 : 64);
        }
    }

    Result wait(unsigned argument) {
        // 020C38F4 tests before subtracting. Zero still costs one tick.
        if (!phase) {
            remaining = argument;
            ++phase;
        }
        if (phase == 1) {
            if (!remaining--) ++phase;
            return Result::waiting;
        }
        return Result::advance;
    }

    Result brightness(unsigned opcode, unsigned argument) {
        // Both interpolations round each contribution toward zero
        // independently and draw both endpoints.
        const unsigned sweep = opcode == 18 ? 2 : 1;
        if (!phase) {
            duration = argument & 255;
            lightStart = opcode == 18 ? 0 : light;
            lightEnd = opcode == 17 ? 0 : (argument >> 8) ? 16 : -16;
            phase = sweep;
            remaining = 0;
        }
        if (phase == sweep) {
            const int t = int(remaining++);
            writesLight = true;
            light = duration ? lightEnd * t / duration + lightStart * (duration - t) / duration : 0;
            if (t == duration) ++phase;
            return Result::waiting;
        }
        return Result::advance;
    }

    template <class Host>
    Result branch(unsigned opcode, uint16_t argument, uint16_t condition, Save& save, Host& host) {
        // 020C380C replaces the current stream and yields even when
        // the next event begins with an immediate command.
        if (!phase) {
            bool jump = false;
            switch (opcode) {
            case 15:
                jump = save.flag(condition);
                break;
            case 16:
                jump = true;
                break;
            case 21:
                jump = save.flag(condition) && !save.flag(argument);
                break;
            case 43:
                jump = !save.flag(argument);
                break;
            }
            if (jump) {
                const auto previous = event;
                if (!load(argument)) return Result::invalid;
                if (!preview) {
                    save.complete(previous);
                    host.complete(previous);
                }
            } else
                ++phase;
            return Result::waiting;
        }
        return Result::advance;
    }

    template <class Host>
    Result finish(Save& save, CameraRig& camera, Host& host) {
        if (!phase) {
            host.closeWindows();
            ++phase;
            return Result::waiting;
        }
        if (phase == 1) {
            camera.pan = false;
            ++phase;
            host.endScript(event);
            if (event == 184 || event == 229) {
                host.stop(0);
                host.play(0, 3);
            } else if (host.playing(0) != save.fieldMusic) {
                host.play(0, save.fieldMusic);
                host.volume(0, 126);
            }
            complete(save, host);
            word = 0;
            ++phase;
            finished = true;
        }
        return Result::finished;
    }

    template <class Host>
    Result leaveField(unsigned opcode, unsigned argument, Save& save, Field& field, Host& host) {
        if (opcode == 32 && argument >= 4) return Result::invalid;
        if (!phase) {
            // 020C1D90. Commit the current event before leaving.
            host.fade(1, 30);
            host.fade(2, 30);
            complete(save, host);
            ++phase;
        }
        if (phase == 1) {
            if (opcode == 33) {
                host.fade(0, 30);
                field.request = Exit::battle;
            } else
                field.request = Exit(unsigned(Exit::items) + argument);
            save.mapId = uint16_t(event + 1);
            ++phase;
        }
        return Result::exit;
    }

    Result changeShade(unsigned argument) {
        // 020C1AE8 checks actual opacity, then sweeps the full range.
        if (!phase) {
            parameter = (argument & 255) ? 17 : 0;
            if (alpha == parameter) return Result::advance;
            remaining = 17 - parameter;
            ++phase;
        }
        if (phase == 1) {
            remaining = parameter ? remaining + 1 : remaining - 1;
            shade = 1;
            targetAlpha = uint16_t(remaining);
            if (remaining == parameter) ++phase;
            return Result::waiting;
        }
        return Result::advance;
    }

    Result shakeCamera(unsigned mode, unsigned argument, const Field& field, CameraRig& camera) {
        // The high byte selects a timed shake or an immediate toggle.
        if (mode > 2) return Result::invalid;
        if (mode != 0) {
            if (mode == 1)
                shake.start(field, camera);
            else
                shake.stop(camera);
            return Result::advance;
        }
        if (!phase) {
            parameter = argument;
            remaining = 0;
            shake.start(field, camera);
            ++phase;
        }
        if (phase == 1) {
            if (++remaining == parameter) {
                shake.stop(camera);
                ++phase;
            }
            return Result::waiting;
        }
        return Result::advance;
    }

    Result movement(unsigned opcode, unsigned argument, Save& save, Field& field, Player& player,
                    CameraRig& camera) {
        if (!phase) {
            const bool npc = opcode == 54;
            struct Table {
                unsigned address, stride, count;
            };
            constexpr Table actorWalk{0x020D1D7C, 32, 11};
            constexpr Table playerWalk{0x020D205C, 36, 16};
            constexpr Table pan{0x020D229C, 28, 25};
            const auto table = npc ? actorWalk : opcode == 49 ? playerWalk : pan;
            if (argument >= table.count) return Result::invalid;
            const auto offset = table.address - 0x020957E0 + table.stride * argument;
            const auto record = scripts.overlay.slice(offset, table.stride);
            if (!record.data) return Result::invalid;
            auto target = destination(record, npc ? 4 : 0);
            if (!target) return Result::invalid;
            remaining = record.half(npc ? 2 : 24);
            if (npc) {
                parameter = record.half(0);
                if (record.half(30))
                    if (auto* a = player.findActor(parameter)) a->hidden = false;
                player.walkActor(parameter, *target, remaining, record.half(28));
            } else {
                if (opcode == 49)
                    player.walk.start(save, field, *target, remaining, record.word(28) != 0,
                                      record.half(32));
                if (opcode == 50 || record.half(34)) {
                    camera.pan = true;
                    camera.destination = *target;
                    camera.remaining = remaining;
                }
                if (opcode == 50) cameraMoved = true;
            }
            ++phase;
            if (npc) return Result::waiting;
        }
        if (phase == 1) {
            if (opcode == 54) {
                if (remaining)
                    --remaining;
                else {
                    if (auto* a = player.findActor(parameter & 255)) a->scripted = false;
                    ++phase;
                }
            } else if (!--remaining)
                ++phase;
            return Result::waiting;
        }
        return Result::advance;
    }

    static std::optional<Vector3> destination(Bytes record, unsigned start) {
        Vector3 point{};
        for (auto* axis : {&point.x, &point.y, &point.z}) {
            const uint64_t bits = record.word(start) | (uint64_t(record.word(start + 4)) << 32);
            double value;
            static_assert(sizeof(value) == sizeof(bits));
            std::memcpy(&value, &bits, sizeof(value));
            value *= 4096;
            if (!(value >= INT32_MIN && value <= INT32_MAX)) return {};
            *axis = int32_t(value);
            start += 8;
        }
        return point;
    }
};

} // namespace spectrobes::map
