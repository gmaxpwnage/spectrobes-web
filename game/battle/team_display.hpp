#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>

#include "../core/resources.hpp"

// The Spectrobe that Seq_TeamSelMB (ARM9 overlay 7) shows on the upper screen
// while the player picks a team for a course or a linked battle. The list sets
// the record under the cursor at work+0x11BA4+0x58. Every frame the display
// reloads the model when that record's number changes, and turns the model
// while the list is open. Seq_TeamSel (overlay 8) has the same functions from
// 02095CDC, with the record at +0x64 and the shown number at +58.
namespace spectrobes::battle {

struct TeamDisplay {
    // One of five models: the Spectrobe, then up to four models of its custom part.
    struct Model {
        uint16_t model = 0, texture = 0;
        std::array<uint16_t, 4> clips{};      // Files at +16 of the record, one for each track.
        std::array<int16_t, 4> poses{};       // The clips of the motion, chosen on the tracks that have a file.
        std::array<uint16_t, 4> extraClips{}; // Files at +8. Only the models of the part choose a clip there, clip 0.
        bool extraPosed = false;
    };
    enum Animation : uint16_t { turning = 0, standing = 4 };

    static constexpr unsigned modelCount = 5, colors = 3, parts = 3;
    // An empty place shows species 101. The screen opens with species 104.
    static constexpr uint16_t emptySpecies = 101, firstSpecies = 104;
    static constexpr uint16_t turnStep = 100; // Each frame, out of 65536 for a full turn.
    static constexpr int32_t clipRate = 2048; // Half a frame per tick on every track that has a file.
    // The bits of the screen's flags (work+0x11BA4) that turn the model.
    static constexpr uint16_t listOpen = 1 | 8;

    struct Host {
        std::function<Bytes(uint16_t species)> record; // 02022EAC: the 200-byte model record.
        std::function<Bytes(uint32_t address)> part;   // The records of the custom parts.
        std::function<int32_t(uint16_t species)> size; // 02022E44
    };

    // The Spectrobe on show, as its stored record has it.
    struct Shown {
        uint16_t species = 0, number = 0;
        uint8_t color = 0, part = 0;
    };

    std::array<std::optional<Model>, modelCount> models{};
    uint16_t shown = 0;            // work+0x11BA4+50: the number of the Spectrobe last loaded.
    uint16_t animation = standing; // +0x3C of each model.
    uint16_t turn = 0;             // +72, the angle about the vertical axis.
    int32_t scale = 0;             // +0x4C to +0x54.

    // 020CECD4. A colour or part above 2 falls back to 0. The record holds, from
    // +0x98, four addresses of part records for each part; zero leaves the model out.
    // From +24 each record has a row of four clips for each motion. The team
    // shows motion 3, standing. The model viewer of overlay 8 (020AA518, with
    // 02022E78 for Krawl) loads the same way with the motion it is given.
    static constexpr unsigned standingMotion = 3;
    static std::array<std::optional<Model>, modelCount> load(const Host& host, uint16_t species, unsigned color,
                                                              unsigned part, unsigned motion = standingMotion) {
        if (color >= colors) color = 0;
        if (part >= parts) part = 0;
        std::array<std::optional<Model>, modelCount> loaded{};
        const Bytes record = host.record(species);
        loaded[0] = read(record, color, motion, false);
        for (unsigned i = 0; i < 4; ++i)
            if (const uint32_t address = record.word(0x98 + 16 * part + 4 * i))
                loaded[i + 1] = read(host.part(address), color, motion, true);
        return loaded;
    }

    // 020CE908, before the list opens: no models to unload yet.
    void open(const Host& host) { show(host, firstSpecies, 0, 0); }

    // 020CE874, every frame of the list and of the wait for the pen to rise.
    void update(const Host& host, const Shown& spectrobe, uint16_t flags) {
        if (spectrobe.number != shown) {
            // 020CE97C: 020CEAE8 and 020CE9F8 unload the old models first.
            if (spectrobe.species) show(host, spectrobe.species, spectrobe.color, spectrobe.part);
            else show(host, emptySpecies, 0, 0);
        }
        shown = spectrobe.number;
        if (flags & listOpen) {
            if (spectrobe.number) {
                animation = turning;                // 020CF2FC
                turn = uint16_t(turn + turnStep);   // 020CF324
            }
        } else {
            animation = standing;
        }
    }

private:
    static Model read(Bytes record, unsigned color, unsigned motion, bool part) {
        Model model;
        model.model = record.half(0);
        model.texture = record.half(2 + 2 * color);
        for (unsigned track = 0; track < 4; ++track) {
            model.clips[track] = record.half(16 + 2 * track);
            if (model.clips[track]) model.poses[track] = int16_t(record.half(24 + 8 * motion + 2 * track));
            model.extraClips[track] = record.half(8 + 2 * track);
        }
        model.extraPosed = part;
        return model;
    }

    // 020CECD4, then 020CEC14: the new models stand still at the size of the species.
    void show(const Host& host, uint16_t species, unsigned color, unsigned part) {
        models = load(host, species, color, part);
        scale = host.size(species);
        turn = 0;
        animation = standing;
    }
};

} // namespace spectrobes::battle
