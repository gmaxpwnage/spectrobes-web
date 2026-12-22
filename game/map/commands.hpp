#pragma once

#include "camera.hpp"
#include "player.hpp"
#include "inventory.hpp"
#include "portraits.hpp"
#include <cstdlib>
#include <cstring>

namespace spectrobes::map {

// The first font loaded at 02020B24 spans two pages of the main pack.
// 020C6F4C accumulates the advance across line breaks, while 020C6E20
// counts the rows independently.
struct DialogueFont {
    Bytes first, second;
    // 0208A84C. The typewriter shifts each glyph right by this many pixels
    // before drawing it. Files 0x7B4 and 0x7B6 pair with the two width pages.
    Bytes firstOffsets, secondOffsets;
    struct Metrics {
        uint16_t advance = 0, rows = 1;

        // 020C6F00 rounds up only when the remainder exceeds four pixels.
        unsigned tiles() const {
            return std::min(15u, 5u + advance / 8 + (advance % 8 > 4));
        }
    };

    static DialogueFont load(Pack pack) {
        return {pack.entry(0x7A5), pack.entry(0x7A7), pack.entry(0x7B4), pack.entry(0x7B6)};
    }

    struct Spacing {
        uint8_t offset = 0, width = 0;
    };

    // 020C5CF4 divides by 400 to choose a page. Codes 800 and above
    // would read past the two loaded pages.
    std::optional<Spacing> spacing(unsigned glyph) const {
        const unsigned page = glyph / 400, index = glyph % 400;
        if (page > 1) return {};
        const auto widths = page ? second : first;
        const auto offsets = page ? secondOffsets : firstOffsets;
        if (!widths.contains(index, 1) || !offsets.contains(index, 1)) return {};
        return Spacing{offsets.data[index], widths.data[index]};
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
        Bytes file;  // every line of the event, from code zero

        // The typewriter reads on through the file, so a prompt's options
        // follow its question. Codes past the file read as FFFF.
        uint16_t code(size_t index) const {
            return index < file.size / 2 ? file.half(2 * index) : 0xFFFF;
        }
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
            if (i == index) return Line{offset, text.slice(2 * start, 2 * (end - start)), text};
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

// Typewriter state at context +0xEF8 to +0xF20 and +0xE04/+0xE0C.
struct DialogueText {
    unsigned cursor = 0;  // code index within the event's text file
    int x = 0, y = 0, delay = 0;
    int blip = 0;         // glyphs until the next voice click, or -1
    bool fast = false;    // the player pressed A to finish the line
    bool ended = false;   // FFFF reached, waiting for A
};

// Two-option prompt state. The arrow sits 8 pixels left of each option
// (+0xF30/+0xF34). Positioned windows also accept touches between the
// halfword bounds at +0xDD2..+0xDDE, relative to the window.
struct ChoiceLayout {
    std::array<int, 2> arrow{};
    std::array<int, 2> left{}, right{};
};

// 020C12C4 dispatches through 020D5AD0. Each command has its own
// phase table. An immediate return continues dispatch in this tick.
struct FieldCommands {
    enum class Result { advance, waiting, external, invalid, exit, finished };
    EventScripts scripts;
    std::vector<uint8_t> data;
    unsigned word = 0, phase = 0, remaining = 0;
    unsigned step = 0;  // +0xDF4, command 34's position in its own table
    uint16_t parameter = 0, event = 0;
    // +0xDFC, where some commands count. The conversation's closing wipe then takes its pattern from it.
    std::optional<uint16_t> pattern;
    bool cameraMoved = false, preview = false, finished = false, ducked = false;
    bool writesLight = false;
    uint16_t alpha = 0, targetAlpha = 0, shade = 0;
    WindowLayout window;
    std::optional<EventScripts::Line> dialogue;
    DialogueFont font;
    DialogueText text;
    uint16_t introduced = 0;  // context +80, one bit per portrait name shown
    ChoiceLayout choice;
    Portraits portraits;
    CameraShake shake;
    unsigned textDelay = 2;
    int light = 0, lightStart = 0, lightEnd = 0, duration = 0;

    bool load(unsigned id) {
        auto next = scripts.load(id);
        if (!next) return false;
        data = std::move(*next);
        event = uint16_t(id);
        word = 0;
        resetCommand();
        finished = false;
        return true;
    }

    // 020C6B30 runs after a load or a two-word skip. The typewriter keeps
    // its position until a window command, but not its delay or skip state.
    void resetCommand() {
        phase = remaining = 0;
        text.delay = 0;
        text.fast = false;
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
        portraits.update(host);
        shake.update(camera, host);
        // 020C13D4 restores the main channel when the secondary clip stops.
        if (ducked && host.playing(1) == -1) {
            ducked = false;
            host.volume(0, 126);
        }
        return result;
    }

    // 020C10F8 reads an event ahead of time through a table of its own (020D5BAC): whether it shows anything, and
    // whether the room gets darker around its windows. Only commands that lead to other events act here.
    struct Outlook {
        bool visible = false, shade = true, keepShade = false;
    };
    template <class Host>
    std::optional<Outlook> inspect(unsigned id, Save& save, Host& host) {
        if (!load(id)) return {};
        Outlook seen;
        preview = true;
        for (bool told = false; size_t(word) * 4 + 8 <= data.size();) {
            const Bytes script{data.data(), data.size()};
            const auto opcode = script.half(size_t(word) * 4);
            const auto operand = script.word(size_t(word) * 4 + 4);
            bool taken = false;
            switch (opcode) {
                case 2: case 4: case 5: case 6: case 9: case 44: break;
                case 19: return seen;
                case 1: case 36: case 42:
                    if (!told) seen.shade = false;
                    seen.keepShade = seen.visible = true;
                    return seen;
                case 0: case 3: case 20: case 24: case 25: case 26: case 32: case 33: case 34: case 40: case 41: case 47: case 48: case 54:
                    seen.keepShade = false, seen.visible = true;
                    return seen;
                case 15: case 16: case 21: case 43: {
                    if (branch(opcode, uint16_t(operand), uint16_t(operand >> 16), save, host) == Result::invalid) return {};
                    taken = !phase;
                    break;
                }
                case 22: case 23: {
                    const auto held = holds(save, operand >> 16);
                    if (!held) return {};
                    taken = *held && (opcode == 22 || !save.flag(operand & 0xFFFF));
                    if (taken && !jump(operand & 0xFFFF, save, host)) return {};
                    break;
                }
                case 27: {
                    const auto met = condition(save, (operand >> 16) & 255);
                    if (!met) return {};
                    taken = *met;
                    if (taken && !jump(operand & 0xFFFF, save, host)) return {};
                    break;
                }
                case 29:
                    taken = vacantFossils(save) < (operand >> 16);
                    if (taken && !jump(operand & 0xFFFF, save, host)) return {};
                    break;
                case 51:
                    if (!told) seen.shade = operand & 255;
                    told = true;
                    break;
                default: seen.visible = true;
            }
            if (!taken) word += 2, resetCommand();
        }
        return {};
    }

private:
    template <class Host>
    Result dispatch(Save& save, Field& field, Player& player, CameraRig& camera, Host& host) {
        if (finished) return Result::finished;
        while (word < data.size() / 4) {
            const Bytes script{data.data(), data.size()};  // a jump replaces it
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
                result = showDialogue(control, argument, host);
                break;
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
            case 2:  // 020C56F0 changes the expression of a portrait on screen
                if (!phase) {
                    const int slot = portraits.find(operand & 255);
                    if (slot < 0) return Result::invalid;
                    portraits.slots[slot].expression = uint8_t(operand >> 24);
                    portraits.animate(unsigned(slot), host);
                    ++phase;
                    return Result::waiting;
                }
                break;
            case 35:
                result = setTalk(operand, host);
                break;
            case 11:  // 020C5448
                if (!phase) {
                    const int slot = portraits.find(operand & 255);
                    if (slot < 0) return Result::invalid;
                    auto& portrait = portraits.slots[slot];
                    portrait.expression = uint8_t(operand >> 24);
                    portraits.animate(unsigned(slot), host);
                    portrait.shakeKind = 1;
                    // Length 0 shakes for ever and 255 stops.
                    const unsigned length = (operand >> 8) & 255;
                    portrait.shaking = length == 0 ? 0xFFFF : length == 255 ? 0 : operand >> 16;
                    portrait.shakeRate = 0x2AA;
                    portrait.shakeClock = uint32_t(host.random(5 << 12));
                    phase = 1;
                    return Result::waiting;
                }
                break;
            case 30:
            case 40:
                if (!phase) {
                    const unsigned code = operand & 0xFFFF;
                    if (!(opcode == 30 ? giveItem(save, code, operand >> 16)
                                       : takeItem(save, code)))
                        return Result::invalid;
                    phase = 1;
                }
                break;
            case 22:  // 020C2F24
            case 23:  // 020C2DCC skips events already completed
                if (!phase) {
                    const auto held = holds(save, operand >> 16);
                    if (!held) return Result::invalid;
                    const unsigned target = operand & 0xFFFF;
                    if (*held && (opcode == 22 || !save.flag(target))) {
                        if (!jump(target, save, host)) return Result::invalid;
                    } else
                        phase = 1;
                    return Result::waiting;
                }
                break;
            case 27:  // 020C2C7C
            case 29: {  // 020C2AEC
                // Both continue at once, in the next event if they jump.
                bool taken = false;
                if (opcode == 27) {
                    const auto met = condition(save, (operand >> 16) & 255);
                    if (!met) return Result::invalid;
                    taken = *met;
                } else
                    taken = vacantFossils(save) < (operand >> 16);
                if (taken) {
                    if (!jump(operand & 0xFFFF, save, host)) return Result::invalid;
                    continue;
                }
                break;
            }
            case 24:
            case 36:
                result = choose(control, operand, save, host);
                break;
            case 25:
            case 47:
                result = showPortrait(opcode, operand, host);
                break;
            case 26:
            case 48:
                result = hidePortrait(opcode, operand & 255, host);
                break;
            case 3:
                result = slidePortraitIn(operand, host);
                break;
            case 5:
                result = turnPortrait(operand, host);
                break;
            case 6:
                result = movePortrait(operand, host);
                break;
            case 4:
                result = slidePortraitOut(operand & 255, host);
                break;
            case 19:
                return finish(save, camera, host);
            case 20:
            case 42:
                if (!window.set(control, operand, opcode == 42)) return Result::invalid;
                text.x = int(window.textX);
                text.y = 0;
                host.setWindow(window);
                break;
            case 32:
            case 33:
                return leaveField(opcode, argument, save, field, host);
            case 46:
                return warp(control, operand, save, field, host);
            case 34:
                if (!phase) {  // 020C1474
                    step = 0;
                    phase = 1;
                }
                result = special(argument, save, field, host);
                break;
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
            resetCommand();
        }
        return Result::invalid;
    }

    // Commands 0 and 1 share the 20 phases at 020D59BC. Window mode 3 and
    // positioned windows skip every portrait step. The handlers that return
    // -1 continue dispatch in the same frame.
    template <class Host>
    Result showDialogue(unsigned control, unsigned index, Host& host) {
        const unsigned portrait = control;
        const bool plain = window.mode == 3 || window.positioned;
        for (;;) {
            const int slot = portraits.find(portrait);
            switch (phase) {
            case 0:  // 020C6A08 and 020C6954
                host.closeWindows();
                phase = 2;
                return Result::waiting;
            case 2:  // 020C62F0
                host.layout(window);
                phase = 3;
                return Result::waiting;
            case 3:  // 020C6010
                dialogue = scripts.line(event, index);
                if (!dialogue) return Result::invalid;
                if (!plain) {
                    if (slot < 0) return Result::invalid;
                    portraits.setTalking(unsigned(slot), true);
                }
                text.cursor = dialogue->start;
                text.blip = 0;
                phase = 4;
                break;
            case 4:  // 020C55A8 restarts the animation, talking or idle
            case 16: {
                ++phase;
                if (plain) break;
                if (slot < 0) return Result::invalid;
                portraits.animate(unsigned(slot), host);
                return Result::waiting;
            }
            case 5:  // 020C4C20
                host.clearName();
                phase = 6;
                break;
            case 6:  // 020C4C6C names each portrait once per scene
                if (!plain && !(introduced & (1u << portrait))) {
                    if (slot < 0) return Result::invalid;
                    introduced |= uint16_t(1u << portrait);
                    host.showName(unsigned(slot), portraits.slots[slot].id);
                }
                phase = 7;
                break;
            case 7: {  // 020C3928 measures the event's first line, not this one
                const auto metrics = font.measure(dialogue->file);
                if (!metrics) return Result::invalid;
                host.placeArrow(metrics->advance + 8, metrics->rows * 12, true);
                phase = 8;
                break;
            }
            case 8:  // 020C399C
            case 17:  // 020C3974
                host.showArrow(phase == 8);
                ++phase;
                break;
            case 9:  // 020C288C chooses the typing voice
                if (!window.positioned) {
                    constexpr uint8_t voices[] = {0, 1, 2, 1, 1, 1, 1, 1, 2};
                    if (window.mode == 3) window.variant = 0;
                    else if (portrait < std::size(voices)) window.variant = voices[portrait];
                    else return Result::invalid;
                }
                phase = 10;
                break;
            case 10: {
                const auto result = type(host);
                if (result != Result::advance) return result;
                break;
            }
            case 11:  // 020C5F88
                dialogue.reset();
                if (!plain) {
                    if (slot < 0) return Result::invalid;
                    portraits.setTalking(unsigned(slot), false);
                }
                phase = 12;
                break;
            case 12:  // 020C1A70
                remaining = 25;
                phase = 13;
                break;
            case 13:  // 020C1A4C
                if (remaining) --remaining;
                else phase = 14;
                return Result::waiting;
            case 14:  // 020C1A38
                phase = 15;
                break;
            case 15:  // 020C19F0
                if (text.ended && (host.confirm() || host.autoplay())) {
                    text.ended = false;
                    phase = 16;
                }
                return Result::waiting;
            case 18:  // 020C6954
                host.closeWindows();
                phase = 19;
                return Result::waiting;
            case 19:  // 020C19CC
                return Result::advance;
            default:
                return Result::invalid;
            }
        }
    }

    // 020C5CF4. One code per call unless the player is skipping, which
    // types the remainder within the frame. Returns advance to continue
    // dispatch, as the original does with -1.
    template <class Host>
    Result type(Host& host) {
        if (window.frame && host.confirm()) text.fast = true;
        if (text.delay > 0) {
            --text.delay;
            return Result::waiting;
        }
        const auto code = dialogue->code(text.cursor++);
        Result result = Result::waiting;
        if ((code & 0xFF00) == 0xFF00) {
            if ((code & 0xF0) == 0xD0) {
                host.drawGlyph(code, text.x, text.y);
                result = Result::advance;
            } else if ((code & 0xFF) == 0xFB) {
                host.drawGlyph(0xFFD2, text.x, text.y);
                result = Result::advance;
            } else {
                result = control(code, host);
            }
        } else {
            if (code) blip(host);
            remaining += 2;
            const auto spacing = font.spacing(code);
            if (!spacing) return Result::invalid;
            text.x += spacing->offset;
            host.drawGlyph(code, text.x, text.y);
            host.flushText();
            text.x += spacing->width;
            text.delay = int(textDelay);
            ++text.x;
            placeTextArrow(text.fast, host);
        }
        text.x = std::min(text.x, 240);
        if (text.fast || host.autoplay()) {
            text.delay = 0;
            return Result::advance;
        }
        if (result == Result::finished) finished = true;
        return result;
    }

    // 020C61E8. A break followed by two code-255 glyphs is ignored. Any
    // other control code below FFFE ends the script unless the player is
    // skipping, in which case the typewriter moves past it.
    template <class Host>
    Result control(uint16_t code, Host& host) {
        remaining += 2;
        const auto offset = text.cursor - 1;
        switch (code & 255) {
        case 0xFE:
            if (dialogue->code(offset + 1) == 255 && dialogue->code(offset + 2) == 255)
                return Result::advance;
            text.delay = int(textDelay) + 6;
            text.x = int(window.textX);
            text.y += 16;
            placeTextArrow(false, host);
            return Result::advance;
        case 0xFF:
            ++phase;
            text.ended = true;
            return Result::waiting;
        default:
            return Result::finished;
        }
    }

    // Commands 24 and 36 share the 16 phases at 020D592C. The line holds a
    // question and, after its terminator, two options that are centred on
    // one row below it. Left or right switches the arrow, and A or a touch
    // on the chosen option jumps to the event in the low (first option) or
    // high (second) half of the argument. Its low byte also names the
    // portrait, and its top byte the expression.
    template <class Host>
    Result choose(unsigned line, uint32_t operand, Save& save, Host& host) {
        const bool plain = window.mode == 3 || window.positioned;
        for (;;) {
            const int slot = portraits.find(operand & 255);
            if (!plain && slot < 0 && phase != 1 && phase != 3) return Result::invalid;
            switch (phase) {
            case 0:  // 020C3710
                if (!plain) portraits.setTalking(unsigned(slot), true);
                remaining = 0;
                dialogue = scripts.line(event, line);
                if (!dialogue) return Result::invalid;
                text.cursor = dialogue->start;
                text.blip = 0;
                phase = 1;
                break;
            case 1:  // 020C6A08 and 020C6954
                host.closeWindows();
                phase = 3;
                return Result::waiting;
            case 3:  // 020C62F0
                host.layout(window);
                phase = 4;
                return Result::waiting;
            case 4:  // 020C56A8 runs command 2 on the same argument
            case 8:
                ++phase;
                if (plain) break;
                portraits.slots[slot].expression = uint8_t(operand >> 24);
                portraits.animate(unsigned(slot), host);
                return Result::waiting;
            case 5:  // 020C399C
                host.showArrow(true);
                phase = 6;
                break;
            case 6: {  // 020C36E4 types the question
                const auto result = type(host);
                if (result != Result::advance) return result;
                break;
            }
            case 7: {  // 020C3594
                const auto file = dialogue->file;
                const auto rest = [&](size_t code) {
                    return file.slice(2 * code, code * 2 < file.size ? file.size - 2 * code : 0);
                };
                size_t second = text.cursor;
                if (dialogue->file.half(2 * second) != 0xFFFF)
                    do ++second; while (second * 2 < file.size && file.half(2 * second) != 0xFFFF);
                const auto first = font.measure(rest(text.cursor));
                const auto other = font.measure(rest(second + 1));
                if (!first || !other) return Result::invalid;
                const int width = uint16_t(uint16_t(first->advance + 8) + 24 + other->advance);
                const int room = (int(window.width) - 6) * 8;
                const int left = int(window.inset) * 8 + 32;
                text.x = width >= room ? left : left + (room - width) / 2;
                text.y += 16;
                choice.arrow[0] = text.x - 8;
                choice.left[0] = int16_t(choice.arrow[0] - window.x);
                if (!plain) portraits.setTalking(unsigned(slot), true);
                phase = 8;
                break;
            }
            case 9:  // 020C34C8 and 020C343C type an option
            case 11: {
                const unsigned option = phase == 11;
                const auto result = type(host);
                placeChoiceArrow(choice.arrow[0], host);
                choice.right[option] = int16_t(text.x - window.x + 3);
                if (result != Result::advance) return result;
                break;
            }
            case 10:  // 020C3554
                text.x += 20;
                choice.arrow[1] = text.x - 8;
                choice.left[1] = int16_t(choice.arrow[1] - window.x);
                phase = 11;
                break;
            case 12:  // 020C1A70
                remaining = 25;
                phase = 13;
                break;
            case 13:  // 020C1A4C
                if (remaining) --remaining;
                else phase = 14;
                return Result::waiting;
            case 14:  // 020C36F0. The choice starts on the first option.
                remaining = 0;
                window.frame = false;
                phase = 15;
                break;
            case 15:
                return select(operand, plain, slot, save, host);
            default:
                return Result::invalid;
            }
        }
    }

    // 020C3184
    template <class Host>
    Result select(uint32_t operand, bool plain, int slot, Save& save, Host& host) {
        bool chosen = false;
        if (host.toggle()) {
            host.effect(1);
            remaining ^= 1;
        }
        int x = 0, y = 0;
        if (host.touch(x, y) && window.positioned) {
            const int top = text.y - window.y;
            for (unsigned option = 0; option < 2; ++option) {
                if (x < choice.left[option] || x > choice.right[option] || y < top + 4 ||
                    y > top + 24)
                    continue;
                if (remaining == option)
                    chosen = true;
                else {
                    host.effect(1);
                    remaining = option;
                }
                break;
            }
        }
        placeChoiceArrow(choice.arrow[remaining ? 1 : 0], host);
        if (host.confirm()) chosen = true;
        if (!chosen) return Result::waiting;
        host.effect(2);
        const unsigned target = remaining ? operand >> 16 : operand & 0xFFFF;
        dialogue.reset();
        if (!plain) portraits.setTalking(unsigned(slot), false);
        host.closeWindows();
        host.showArrow(false);
        return jump(target, save, host) ? Result::waiting : Result::invalid;
    }

    // 020C380C completes the current event, then loads the next.
    template <class Host>
    bool jump(unsigned target, Save& save, Host& host) {
        complete(save, host);
        return load(target);
    }

    template <class Host>
    void placeChoiceArrow(int x, Host& host) {
        if (window.positioned) host.placeArrow(x - window.x, text.y - window.y + 14, false);
        else host.placeArrow(x, text.y + int(window.row) * 8 + 14, false);
    }

    // Positioned windows track their screen offset. The others add the
    // window row in 8-pixel tiles.
    template <class Host>
    void placeTextArrow(bool fast, Host& host) {
        if (window.positioned) host.placeArrow(text.x + 8 - window.x, text.y - window.y + 16, fast);
        else host.placeArrow(text.x + 8, text.y + int(window.row) * 8 + 16, fast);
    }

    // 020C6114. Voice 0 is silent. Voices 1 and 2 click every other glyph.
    // Skipping stops the voice once and plays sound 2 instead.
    template <class Host>
    void blip(Host& host) {
        constexpr uint16_t sounds[] = {0xFFFF, 9, 10};
        const unsigned voice = window.variant & 0xFFFF;
        const uint16_t sound = voice < std::size(sounds) ? sounds[voice] : 0xFFFF;
        if (text.fast) {
            if (text.blip == -1) return;
            host.stopEffect(sound, 0);
            host.effect(2);
            text.blip = -1;
            return;
        }
        if (sound == 0xFFFF) return;
        if (text.blip <= 0) {
            host.effect(sound);
            text.blip = 2;
        }
        --text.blip;
    }

    // Commands 25 and 47 bring a portrait on screen. Both start with the
    // silhouette at 020C4A88 and end with the palette fade at 020C4888.
    // Command 25 slides the silhouette in, then fades the portrait in
    // from white. Command 47 pops the portrait in by stretching it.
    enum class PortraitStep {
        silhouette, slide, hideSilhouette, enter, restart, widen, heighten,
        loadFade, fadeIn, settle, done
    };

    template <class Host>
    Result showPortrait(unsigned opcode, uint32_t operand, Host& host) {
        using Step = PortraitStep;
        static constexpr Step slideIn[] = {Step::silhouette, Step::slide, Step::hideSilhouette,
                                           Step::enter, Step::loadFade, Step::fadeIn,
                                           Step::settle, Step::done};
        static constexpr Step popIn[] = {Step::silhouette, Step::enter, Step::restart,
                                         Step::widen, Step::restart, Step::heighten,
                                         Step::loadFade, Step::fadeIn, Step::settle, Step::done};
        // 020CB85C and 020CF27C. The slide runs 15 frames, but the
        // original reads its last three offsets from past the end of this
        // 12-entry table. The silhouette stays at the last offset here.
        static constexpr int8_t slide[12][2] = {{0, 0},  {10, 0}, {15, 0}, {20, 0},
                                                {25, 0}, {30, 0}, {40, 0}, {50, 0},
                                                {60, 0}, {70, 1}, {75, 1}, {80, 1}};
        static constexpr uint8_t widths[] = {0, 5, 20, 40, 70, 100};  // 020CCDA4
        static constexpr uint8_t heights[] = {5, 10, 50, 70, 100};    // 020CCA08
        constexpr int narrow = 409;  // 10% of 4096

        const unsigned id = operand & 255, side = (operand >> 16) & 255;
        const unsigned expression = operand >> 24;
        if (!Portraits::valid(id)) return Result::invalid;
        for (;;) {
            const auto count = opcode == 25 ? std::size(slideIn) : std::size(popIn);
            if (phase >= count) return Result::invalid;
            const auto step = opcode == 25 ? slideIn[phase] : popIn[phase];
            const int slot = portraits.find(id);
            switch (step) {
            case Step::silhouette: {
                remaining = 0;
                if (slot >= 0) return Result::advance;  // already on screen
                const int vacant = portraits.vacant();
                if (vacant < 0) return Result::invalid;
                const unsigned palette = 8 + 4 * unsigned(vacant);
                host.loadPalette(flashPalette, palette);
                host.showSilhouette(palette, !portraits.flash);
                portraits.flash = true;
                portraits.flashX = portraits.flashY = -100;
                ++phase;
                break;
            }
            case Step::slide: {  // 020C493C
                if (side != 1 && side != 2) return Result::invalid;
                if (remaining < std::size(slide)) {
                    const int dx = slide[remaining][0], dy = slide[remaining][1];
                    portraits.flashX = side == 1 ? 128 - dx : 128 + dx;
                    portraits.flashY = 110 + dy;
                }
                if (++remaining == 15) ++phase;
                return Result::waiting;
            }
            case Step::hideSilhouette:  // 020C4910
                host.hideSilhouette();
                portraits.flash = false;
                ++phase;
                break;
            case Step::enter: {  // 020C42A0 and 020C41EC
                portraits.assign(id, expression, side == 1, opcode == 25, host);
                const unsigned index = unsigned(portraits.find(id));
                auto& portrait = portraits.slots[index];
                if (side == 1) portrait.x = 64 << 12;
                else if (side == 2) portrait.x = 192 << 12;
                portraits.place(index, host);
                if (opcode == 47) host.scalePortrait(index, portrait.flipped, narrow, narrow);
                ++phase;
                return Result::waiting;
            }
            case Step::restart:  // 020C41D0
                remaining = 0;
                ++phase;
                break;
            case Step::widen:  // 020C4100
            case Step::heighten: {  // 020C403C
                const bool wide = step == Step::widen;
                const int percent = wide ? widths[remaining] : heights[remaining];
                const int scale = percent * 4096 / 100;
                host.scalePortrait(unsigned(slot), portraits.slots[slot].flipped,
                                   wide ? scale : 4096, wide ? narrow : scale);
                if (++remaining == (wide ? std::size(widths) : std::size(heights))) ++phase;
                return Result::waiting;
            }
            case Step::loadFade:
                remaining = 0;
                if (!portraits.loadSource(id)) return Result::invalid;
                ++phase;
                break;
            case Step::fadeIn:  // 020C46FC
                host.copyPalette(8 + 4 * unsigned(slot), fadePalette(portraits.source, 17 * remaining));
                if (++remaining > 15) ++phase;
                return Result::waiting;
            case Step::settle:  // 020C4658 loads the stored palette directly
                host.loadPalette(portraitPalettes[id], 8 + 4 * unsigned(slot));
                ++phase;
                return Result::waiting;
            case Step::done:
                return Result::advance;
            }
        }
    }

    // Command 35 sets a portrait's talk override: 1 keeps it talking and
    // 2 keeps it quiet, whatever the dialogue says. Framed windows show
    // the change at once.
    template <class Host>
    Result setTalk(uint32_t operand, Host& host) {
        const int slot = portraits.find(operand & 255);
        switch (phase) {
        case 0: {  // 020C58D8
            if (slot < 0) return Result::invalid;
            auto& portrait = portraits.slots[slot];
            portrait.talk = (operand >> 8) & 255;
            if (portrait.talk == 1 || portrait.talk == 2) portrait.talking = portrait.talk == 1;
            phase = 1;
            [[fallthrough]];
        }
        case 1:  // 020C57D4
            phase = 2;
            if (window.mode == 3 || window.positioned) return Result::advance;
            portraits.animate(unsigned(slot), host);
            return Result::waiting;
        default:
            return Result::advance;
        }
    }

    // Command 3 slides a portrait in from its own edge of the screen, to
    // x = 64 from the left (flipped) or 192 from the right. A portrait
    // already on screen keeps its slot but restarts from the edge.
    template <class Host>
    Result slidePortraitIn(uint32_t operand, Host& host) {
        const unsigned id = operand & 255, side = (operand >> 16) & 255;
        if (!Portraits::valid(id)) return Result::invalid;
        for (;;) {
            const int slot = portraits.find(id);
            switch (phase) {
            case 0:  // 020C594C
                portraits.assign(id, operand >> 24, false, false, host);
                phase = 1;
                break;
            case 1: {  // 020C4E1C
                if (slot < 0) return Result::invalid;
                auto& portrait = portraits.slots[slot];
                portrait.expression = uint8_t(operand >> 24);
                portrait.flipped = side == 1;
                portraits.animate(unsigned(slot), host);
                phase = 2;
                break;
            }
            case 2:  // 020C3E10
                if (side == 1) portraits.slots[slot].x = -64 * 4096;
                else if (side == 2) portraits.slots[slot].x = 320 * 4096;
                portraits.place(unsigned(slot), host);
                phase = 3;
                break;
            case 3: {  // 020C3D30. Other sides never arrive.
                auto& x = portraits.slots[slot].x;
                if (side == 1) {
                    x += portraits.speed;
                    if (x >= 64 << 12) {
                        x = 64 << 12;
                        phase = 4;
                    }
                } else if (side == 2) {
                    x -= portraits.speed;
                    if (x <= 192 << 12) {
                        x = 192 << 12;
                        phase = 4;
                    }
                }
                portraits.place(unsigned(slot), host);
                return Result::waiting;
            }
            case 4:
                return Result::advance;
            default:
                return Result::invalid;
            }
        }
    }

    // Command 5 turns a portrait round: it narrows over 9 frames, takes the
    // new expression and faces the other way at zero width, then widens
    // over 10 frames.
    template <class Host>
    Result turnPortrait(uint32_t operand, Host& host) {
        const int slot = portraits.find(operand & 255);
        if (phase < 3 && slot < 0) return Result::invalid;
        const auto width = [&] { return (10 - int(remaining)) * 4096 / 10; };
        switch (phase) {
        case 0:  // 020C3BD0
            remaining = 1;
            phase = 1;
            [[fallthrough]];
        case 1: {  // 020C3A48
            auto& portrait = portraits.slots[slot];
            host.scalePortrait(unsigned(slot), portrait.flipped, width(), 4096);
            if (++remaining < 10) return Result::waiting;
            portrait.expression = uint8_t(operand >> 24);
            host.animatePortrait(unsigned(slot), portrait.id, portrait.expression, portrait.talking,
                                 portrait.x >> 12, portrait.y >> 12);
            portrait.flipped = !portrait.flipped;
            host.scalePortrait(unsigned(slot), portrait.flipped, width(), 4096);
            phase = 2;
            return Result::waiting;
        }
        case 2:  // 020C39C4
            --remaining;
            host.scalePortrait(unsigned(slot), portraits.slots[slot].flipped, width(), 4096);
            if (!remaining) phase = 3;
            return Result::waiting;
        default:
            return Result::advance;
        }
    }

    // Command 6 clears the name plate and walks a portrait to x = 64
    // (side 1) or 192 (side 2), arriving once within one step.
    template <class Host>
    Result movePortrait(uint32_t operand, Host& host) {
        const unsigned side = (operand >> 16) & 255;
        const int slot = portraits.find(operand & 255);
        switch (phase) {
        case 0:  // 020C4C20
            host.clearName();
            phase = 1;
            [[fallthrough]];
        case 1: {  // 020C4D60 reads an uninitialised target for other sides
            if (slot < 0 || (side != 1 && side != 2)) return Result::invalid;
            const int32_t target = (side == 1 ? 64 : 192) << 12;
            auto& x = portraits.slots[slot].x;
            const int32_t distance = target - x;
            if (std::abs(distance) <= portraits.speed) {
                x = target;
                phase = 2;
            } else
                x += distance > 0 ? portraits.speed : -portraits.speed;
            portraits.place(unsigned(slot), host);
            return Result::waiting;
        }
        default:
            return Result::advance;
        }
    }

    // Command 4 stops a portrait shaking and slides it off its own side of
    // the screen, then frees it. A portrait anywhere but x = 64 leaves right.
    template <class Host>
    Result slidePortraitOut(unsigned id, Host& host) {
        constexpr int32_t left = -64 * 4096, right = 320 * 4096;
        for (;;) {
            const int slot = portraits.find(id);
            switch (phase) {
            case 0:  // 020C4C20
                host.clearName();
                phase = 1;
                break;
            case 1:  // 020C52E8. For an absent portrait it clears +0xEC4 instead.
                if (slot >= 0) portraits.slots[slot].shaking = 0;
                phase = 2;
                break;
            case 2:  // 020C3CB8
                if (slot < 0) return Result::advance;
                remaining = portraits.slots[slot].x == 64 << 12 ? 1 : 2;
                phase = 3;
                break;
            case 3: {  // 020C3BEC
                auto& x = portraits.slots[slot].x;
                if (remaining == 1) {
                    x -= portraits.speed;
                    if (x <= left) {
                        x = left;
                        phase = 4;
                    }
                } else if (remaining == 2) {
                    x += portraits.speed;
                    if (x >= right) {
                        x = right;
                        phase = 4;
                    }
                }
                portraits.place(unsigned(slot), host);
                return Result::waiting;
            }
            case 4:  // 020C5BF0
                portraits.release(unsigned(slot), host);
                phase = 5;
                break;
            case 5:
                return Result::advance;
            default:
                return Result::invalid;
            }
        }
    }

    // Command 26 fades a portrait to white over 16 frames and frees it.
    // Command 48 fades it the same way, restores its colours, then squashes
    // it flat and narrow before freeing it.
    enum class ExitStep { unname, loadFade, fadeOut, release, restore, restart, flatten,
                          narrow, free, done };

    template <class Host>
    Result hidePortrait(unsigned opcode, unsigned id, Host& host) {
        using Step = ExitStep;
        static constexpr Step fade[] = {Step::unname, Step::loadFade, Step::fadeOut,
                                        Step::release, Step::free, Step::done};
        static constexpr Step popOut[] = {Step::unname,  Step::loadFade, Step::fadeOut,
                                          Step::release, Step::restore,  Step::restart,
                                          Step::flatten, Step::restart,  Step::narrow,
                                          Step::free,    Step::done};
        static constexpr uint8_t heights[] = {100, 85, 40, 5};     // 020CC6C8
        static constexpr uint8_t widths[] = {100, 85, 45, 20, 5};  // 020CCA2C
        constexpr int narrow = 409;
        for (;;) {
            const auto count = opcode == 26 ? std::size(fade) : std::size(popOut);
            if (phase >= count) return Result::invalid;
            const auto step = opcode == 26 ? fade[phase] : popOut[phase];
            const int slot = portraits.find(id);
            switch (step) {
            case Step::unname:  // 020C4C20
                host.clearName();
                ++phase;
                break;
            case Step::loadFade:  // 020C45A4
                if (slot < 0) return Result::advance;
                remaining = 0;
                if (!portraits.loadSource(id)) return Result::invalid;
                ++phase;
                break;
            case Step::fadeOut:  // 020C4414
                host.copyPalette(8 + 4 * unsigned(slot),
                                 fadePalette(portraits.source, 255 - 17 * remaining));
                if (++remaining > 15) ++phase;
                return Result::waiting;
            case Step::release:  // 020C43D4 frees the faded copy
                ++phase;
                return Result::waiting;
            case Step::restore:  // 020C4330, which frees the copy a second time
                host.loadPalette(portraitPalettes[id], 8 + 4 * unsigned(slot));
                ++phase;
                return Result::waiting;
            case Step::restart:  // 020C4020
                remaining = 0;
                ++phase;
                break;
            case Step::flatten:  // 020C3F64
            case Step::narrow: {  // 020C3E9C
                const bool flat = step == Step::flatten;
                const int scale = (flat ? heights[remaining] : widths[remaining]) * 4096 / 100;
                host.scalePortrait(unsigned(slot), portraits.slots[slot].flipped,
                                   flat ? 4096 : scale, flat ? scale : narrow);
                if (++remaining == (flat ? std::size(heights) : std::size(widths))) ++phase;
                return Result::waiting;
            }
            case Step::free:  // 020C4BE0
                portraits.release(unsigned(slot), host);
                ++phase;
                return Result::waiting;
            case Step::done:
                return Result::advance;
            }
        }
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
            // 020C1890 frees the portraits, then restores the field music
            // and always resets its volume.
            for (unsigned slot = 0; slot < 2; ++slot)
                if (portraits.slots[slot].image) portraits.release(slot, host);
            if (event == 184 || event == 229) {
                host.stop(0);
                host.play(0, 3);
            } else if (host.playing(0) != save.fieldMusic) {
                host.play(0, save.fieldMusic);
            }
            host.volume(0, 126);
            complete(save, host);
            word = 0;
            ++phase;
            finished = true;
        }
        return Result::finished;
    }

    // Command 34 (020C1434) runs one of 15 short tables at 020D58B0. Most
    // fade out like command 32, then request a scene (repeating every frame
    // for the lab), and wait for it.
    template <class Host>
    Result special(unsigned variant, Save& save, Field& field, Host& host) {
        struct Departure {
            Exit request;
            int map;  // -1 keeps it, -2 is the next event
            bool complete, repeat;
        };
        static constexpr Departure departures[15] = {
            {},
            {Exit::planetSelect, -1, true, false},
            {Exit::backup, -2, true, false},
            {Exit::lab, -1, true, true},
            {Exit::cubeList, -1, true, false},
            {Exit::eventP6, -2, true, false},
            {Exit::card, -1, true, false},
            {Exit::wireless, -1, true, false},
            {Exit::planetSelect, 618, true, false},
            {Exit::movie, 228, true, false},
            {Exit::wifi, -1, true, false},
            {},
            {Exit::staff, -1, true, false},
            {},
            {Exit::fossilExp, -1, false, false},
        };
        for (;;) {
            switch (variant) {
            case 0:  // 020C17F8 restores every hit point
                if (step) return Result::advance;
                save.party.hp = save.maxHp;
                field.statusChanged = true;
                for (auto& vitals : save.vitals) vitals.hp = vitals.maxHp;
                ++step;
                continue;
            case 11:  // 020C1418 then 020C1410 waits for ever
                if (step) return Result::waiting;
                remaining = 1;
                ++step;
                continue;
            case 13:  // 020C14B4
                if (step) return Result::advance;
                save.ultimate = 55;
                ++step;
                continue;
            default:
                break;
            }
            if (variant >= std::size(departures)) return Result::invalid;
            const auto& departure = departures[variant];
            switch (step) {
            case 0:  // 020C1D90
                host.fade(1, 30);
                host.fade(2, 30);
                complete(save, host);
                ++step;
                continue;
            case 1:
                field.request = departure.request;
                if (departure.complete) complete(save, host);
                if (departure.map != -1)
                    save.mapId = uint16_t(departure.map == -2 ? event + 1 : departure.map);
                if (departure.repeat) return Result::waiting;
                ++step;
                continue;
            default:  // 020C1D88
                return Result::waiting;
            }
        }
    }

    // Command 46 fades out like command 32, then reloads the field at one of
    // 16 fixed arrivals (020C2240). The control half of the command word
    // sets the transfer delay at save+0x888, and the high half of the
    // operand the map unless it is 0xFFFF.
    template <class Host>
    Result warp(unsigned control, uint32_t operand, Save& save, Field& field, Host& host) {
        struct Arrival {
            uint16_t flags;
            uint8_t direction;  // keypad; 255 keeps the player's heading
            double x, y, z;     // in tiles; all zero keeps the player's position
        };
        static constexpr Arrival arrivals[16] = {  // 020CE96C, 020CE9AC, 020D1EDC
            {256, 2, 18.1, 3.0, -55.2},    {264, 3, 6.3, 1.3, -38.6},
            {256, 8, 15.2, 3.0, -62.0},    {4632, 8, 69.8, 1.4, -62.0},
            {12544, 8, 88.2, 5.2, -53.6},  {4632, 2, 0, 0, 0},
            {17416, 8, 54.0, 11.0, -74.5}, {17416, 2, 54.0, 11.0, -68.5},
            {13056, 255, 0, 0, 0},         {13064, 255, 0, 0, 0},
            {13312, 255, 0, 0, 0},         {17416, 255, 0, 0, 0},
            {264, 7, 19.6, 1.0, -31.5},    {4632, 4, 27.5, 3.3, -25.1},
            {20744, 255, 0, 0, 0},         {29704, 255, 0, 0, 0},
        };
        const unsigned index = operand & 0xFFFF, map = operand >> 16;
        if (index >= std::size(arrivals)) return Result::invalid;
        if (!phase) {  // 020C1D90
            host.fade(1, 30);
            host.fade(2, 30);
            complete(save, host);
            ++phase;
        }
        if (phase == 1) {
            const auto& arrival = arrivals[index];
            if (map != 0xFFFF) save.mapId = uint16_t(map);
            save.location.flags = arrival.flags;
            save.transferDelay = uint16_t(control);
            if (arrival.x == 0 && arrival.y == 0 && arrival.z == 0)
                save.location.position = field.position;  // 020A1444
            else  // truncated toward zero, as 0205CE4C converts
                save.location.position = {int32_t(arrival.x * 4096), int32_t(arrival.y * 4096),
                                          int32_t(arrival.z * 4096)};
            save.location.heading = arrival.direction == 255 ? field.heading
                                                             : keypadHeading(arrival.direction);
            field.request = Exit::reload;
            complete(save, host);
            ++phase;
        }
        return Result::exit;  // 020C1D88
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
            pattern = parameter = (argument & 255) ? 17 : 0;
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
            pattern = parameter = uint16_t(argument);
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
                pattern = parameter = record.half(0);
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
