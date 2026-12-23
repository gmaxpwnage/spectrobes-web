#pragma once

#include "../game/map/scene.hpp"
#include "message_probe.hpp"

#ifdef REFERENCE_TEST
namespace map_command_test {
using namespace spectrobes::map;
struct Host : message_test::Host {
    int log = 0;
    void closeWindows() {}
    void endScript(unsigned) {}
    void fade(int channel, int duration) { log = log * 100 + channel * 31 + duration; }
    void complete(unsigned event) { log = log * 100 + int(event % 100); }
};

extern "C" int fieldLine(const uint8_t* overlay, unsigned size, const uint8_t* offsets,
                         unsigned indexSize, const uint8_t* pack, unsigned packSize, unsigned event,
                         unsigned index, unsigned* start) {
    EventScripts scripts{{overlay, size}, {{offsets, indexSize}, {pack, packSize}}};
    auto line = scripts.line(event, index);
    if (!line) return -1;
    *start = line->start;
    return int(line->codes.size / 2);
}

extern "C" bool measureDialogue(const uint8_t* offsets, unsigned size, const uint8_t* pack,
                                unsigned length, const uint8_t* text, unsigned bytes, unsigned* out) {
    auto font = DialogueFont::load({{offsets, size}, {pack, length}});
    auto metrics = font.measure({text, bytes});
    if (!metrics) return false;
    out[0] = metrics->advance;
    out[1] = metrics->rows;
    out[2] = metrics->tiles();
    return true;
}

struct EventHost : message_test::Host {
    bool external = false, invalid = false;
    unsigned audio = 0;
    void markAudio(unsigned id, unsigned a, unsigned b) {
        audio = audio * 31 + id * 65537 + a * 257 + b;
    }
    void effect(unsigned id) { markAudio(1, id, 0); }
    void voice(unsigned id) { effect(id); }
    void quiet(unsigned id) { stopEffect(id, 0); }
    void stopEffect(unsigned id, unsigned duration) { markAudio(2, id, duration); }
    void fade(int channel, int duration) { markAudio(3, channel, duration); }
    void stop(int channel) { markAudio(4, channel, 0); }
    void play(int channel, unsigned id) { markAudio(5, channel, id); }
    void volume(int channel, int amount) { markAudio(6, channel, amount); }
    // The replay presses A on every fifth frame and hashes text output.
    unsigned frame = 0, text = 0;
    void markText(unsigned id, int a = 0, int b = 0, int c = 0) {
        text = ((text * 31 + id) * 31 + unsigned(a)) * 31 + unsigned(b);
        text = text * 31 + unsigned(c);
    }
    bool confirm() { return frame % 5 == 2; }
    bool toggle() { return frame % 7 == 3; }  // right on the pad
    void drawGlyph(unsigned code, int x, int y) { markText(1, int(code), x, y); }
    void flushText() { markText(2); }
    void placeArrow(int x, int y, bool fast) { markText(3, x, y, fast); }
    void showArrow(bool on) { markText(4, on); }
    void clearName() { markText(5); }
    void loadPalette(unsigned resource, unsigned row) { markText(6, int(resource), int(row)); }
    void showSilhouette(unsigned row, bool create) { markText(7, int(row), create); }
    void hideSilhouette() { markText(8); }
    void loadPortraitImage(unsigned slot, unsigned resource) { markText(9, int(slot), int(resource)); }
    void releasePortraitImage(unsigned slot) { markText(10, int(slot)); }
    void createPortraitSprite(unsigned slot, unsigned, unsigned, int x, int y) {
        markText(11, int(slot), x, y);
    }
    void releasePortraitSprite(unsigned slot) { markText(15, int(slot)); }
    void scalePortrait(unsigned slot, bool flipped, int x, int y) {
        markText(12, int(slot), flipped, x);
        markText(12, y);
    }
    void showName(unsigned slot, unsigned) { markText(16, int(slot)); }
    void animatePortrait(unsigned slot, unsigned, unsigned, bool talking, int x, int y) {
        markText(17, int(slot), x, y);
        markText(17, talking);
    }
    void copyPalette(unsigned row, const PortraitPalette& palette) {
        unsigned hash = 0;
        for (auto color : palette) hash = hash * 31 + color;
        markText(14, int(row), int(hash));
    }
    bool executeCommand(Message&, FieldCommands&, FieldCommands::Result result) {
        external = true;
        invalid = result == FieldCommands::Result::invalid;
        return true;
    }
};

extern "C" int replayFieldEvent(const uint8_t* overlay, unsigned size, const uint8_t* offsets,
                                unsigned indexSize, const uint8_t* pack, unsigned packSize,
                                const uint8_t* mainIndex, unsigned mainIndexSize,
                                const uint8_t* mainPack, unsigned mainPackSize,
                                unsigned event, unsigned flags, unsigned* output) {
    Scene scene;
    Save save;
    EventHost host;
    save.progress.fill(flags);
    save.itemCounts.fill(2);
    save.milestones.fill(flags ? 1 : 0);
    save.maxHp = 7;
    save.party.hp = 3;
    save.vitals.fill({1, 9});
    save.location.flags = 5;
    save.location.position = {11, 12, 13};
    save.location.heading = 14;
    save.transferDelay = 15;
    scene.field.position = {0x12345, -0x2345, 0x3456};
    scene.field.heading = 0x4567;
    save.party.inventory.fill(2);
    // Runs with the progress bits set start with a full fossil list.
    for (unsigned i = 0; i < (flags ? 99u : 5u); ++i)
        save.fossils[i] = {uint16_t(i + 1), uint8_t(i), uint8_t(i & 1)};
    scene.scripts = EventScripts{{overlay, size}, {{offsets, indexSize}, {pack, packSize}}};
    scene.font = DialogueFont::load({{mainIndex, mainIndexSize}, {mainPack, mainPackSize}});
    scene.pack = {{mainIndex, mainIndexSize}, {mainPack, mainPackSize}};
    scene.message.event = event;
    scene.message.step = 8;
    scene.updateMessage(save, host);
    if (!scene.commands) return -1;
    scene.message.step = 15;
    scene.tasks.top = scene.tasks.bottom = 0;
    scene.updateMessage(save, host);
    for (int i = 1; i <= 4096; ++i) {
        host.audio = 0;
        host.frame = unsigned(i - 1);
        scene.updateMessage(save, host);
        const auto& vm = *scene.commands;
        unsigned values[] = {vm.event,     vm.word,      vm.phase,
                             vm.remaining, vm.parameter, unsigned(scene.field.request),
                             save.mapId,   vm.finished,  host.external,
                             host.audio,   vm.shade,     vm.targetAlpha};
        output = std::copy_n(values, std::size(values), output);
        output = std::copy(save.progress.begin(), save.progress.end(), output);
        auto& w = vm.window;
        unsigned layout[] = {w.mode,
                             w.style,
                             w.width,
                             w.lines,
                             w.inset,
                             w.row,
                             w.variant,
                             w.textX,
                             w.positioned,
                             w.frame,
                             unsigned(w.x),
                             unsigned(w.y),
                             unsigned(vm.light),
                             unsigned(vm.lightStart),
                             unsigned(vm.lightEnd),
                             unsigned(vm.duration),
                             unsigned(scene.tasks.top),
                             unsigned(scene.tasks.bottom),
                             vm.textDelay};
        output = std::copy_n(layout, std::size(layout), output);
        *output++ = vm.dialogue ? vm.text.cursor + 1 : 0;
        const auto& t = vm.text;
        unsigned typing[] = {unsigned(t.x), unsigned(t.y), unsigned(t.delay), t.fast, t.ended,
                             unsigned(t.blip), host.text};
        output = std::copy_n(typing, std::size(typing), output);
        for (const auto& p : vm.portraits.slots) {
            unsigned portrait[] = {p.id, p.expression, p.flipped, unsigned(p.x), unsigned(p.y),
                                   p.image, p.sprite, p.shaking, p.sprite ? unsigned(p.screenX) : 0,
                                   p.sprite ? unsigned(p.screenY) : 0};
            output = std::copy_n(portrait, std::size(portrait), output);
        }
        const auto& c = vm.choice;
        unsigned prompt[] = {unsigned(c.arrow[0]), unsigned(c.arrow[1]), unsigned(c.left[0]) & 0xFFFF,
                             unsigned(c.right[0]) & 0xFFFF, unsigned(c.left[1]) & 0xFFFF,
                             unsigned(c.right[1]) & 0xFFFF};
        output = std::copy_n(prompt, std::size(prompt), output);
        unsigned stock = 0;
        for (auto count : save.itemCounts) stock = stock * 31 + count;
        for (auto count : save.party.inventory) stock = stock * 31 + count;
        for (auto f : save.fossils) stock = ((stock * 31 + f.id) * 31 + f.value) * 31 + f.flags;
        for (auto bits : save.unlocked) stock = stock * 31 + bits;
        for (auto v : save.vitals) stock = (stock * 31 + v.hp) * 31 + v.maxHp;
        stock = ((stock * 31 + save.party.hp) * 31 + save.maxHp) * 31 + save.ultimate;
        stock = stock * 31 + scene.field.statusChanged;
        const auto& l = save.location;
        for (unsigned v : {unsigned(l.flags), unsigned(l.position.x), unsigned(l.position.y),
                           unsigned(l.position.z), unsigned(l.heading), unsigned(save.transferDelay)})
            stock = stock * 31 + v;
        *output++ = stock;
        const auto& f = vm.portraits;
        *output++ = f.flash;
        *output++ = f.flash ? unsigned(f.flashX) : 0;
        *output++ = f.flash ? unsigned(f.flashY) : 0;
        scene.message.advanceShade();
        if (host.invalid) return -2;
        if (vm.finished) {
            scene.updateMessage(save, host);
            return scene.message.step == 16 && !scene.commands ? i : -3;
        }
        if (host.external || scene.field.request != Exit::idle) return i;
    }
    // Some scripts wait for ever, such as command 34's variant 11. The
    // reference compares every frame up to the limit.
    return 4096;
}

extern "C" int loadFieldScript(const uint8_t* overlay, unsigned size, const uint8_t* offsets,
                               unsigned indexSize, const uint8_t* pack, unsigned packSize,
                               unsigned event, uint8_t* output, unsigned capacity) {
    EventScripts scripts{{overlay, size}, {{offsets, indexSize}, {pack, packSize}}};
    auto bytes = scripts.load(event);
    if (!bytes || bytes->size() > capacity) return 0;
    std::copy(bytes->begin(), bytes->end(), output);
    return int(bytes->size());
}

extern "C" int fieldCommands(const uint8_t* script, unsigned length, const uint8_t* overlay,
                             unsigned size, unsigned id, int frames, int* output) {
    FieldCommands commands;
    commands.data.assign(script, script + length);
    commands.scripts.overlay = {overlay, size};
    commands.event = 156;
    Save save;
    Field field;
    Player player;
    CameraRig camera;
    field.focus = {1234, -4567, 8901};
    camera.distance = 19;
    auto& a = player.actors.emplace().emplace_back();
    a.id = id;
    a.hidden = true;
    for (int i = 0; i < frames; ++i) {
        Host host;
        auto result = commands.tick(save, field, player, camera, host);
        if (result == FieldCommands::Result::invalid || result == FieldCommands::Result::external)
            return -1;
        const auto& w = player.walk;
        const auto p = camera.destination;
        int values[] = {int(commands.word),
                        int(commands.phase),
                        int(commands.remaining),
                        commands.parameter,
                        commands.cameraMoved,
                        int(field.request),
                        save.mapId,
                        host.log,
                        a.hidden,
                        a.scripted,
                        a.destination.x,
                        a.destination.y,
                        a.destination.z,
                        a.heading,
                        a.remaining,
                        a.finalFacing,
                        camera.pan,
                        p.x,
                        p.y,
                        p.z,
                        camera.remaining,
                        w.active,
                        w.run,
                        w.target.x,
                        w.target.y,
                        w.target.z,
                        w.remaining,
                        w.facing,
                        save.location.heading,
                        commands.shade,
                        commands.targetAlpha,
                        int(result == FieldCommands::Result::finished),
                        int(commands.textDelay),
                        commands.shake.active,
                        commands.shake.frame};
        output = std::copy_n(values, std::size(values), output);
        if (result == FieldCommands::Result::exit || result == FieldCommands::Result::finished)
            return i + 1;
    }
    return 0;
}
} // namespace map_command_test
#endif
